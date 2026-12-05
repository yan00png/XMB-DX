#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "ps2g.h"
#include "storage.h"
#include "boot.h"
#include "kv.h"
#include "procgen.h"

typedef struct { char file[96]; unsigned char cd; } Game;
static Game sG[PS2G_MAX];
static int sN, sFound, sMods, sDev, sGDev;               /* sDev: onde esta o neutrino.elf (USB/MX4/HDD/MC1); sGDev: onde estao os jogos (USB/MX4/HDD) */
static const char *Bsd(void) { return sGDev == DEV_MX4 ? "mx4sio" : sGDev == DEV_ATA ? "ata" : "usb"; }   /* nome do BSD do Neutrino */
static char sDir[24], sWhere[56], sInfo[96];
static DirEnt sList[PS2G_MAX];
static DirEnt sVmc[16];
static int sNVmc;
static char sTxt[16384];
static Kv sKv = { sTxt, sizeof sTxt, 0 };

int Ps2Found(void) { return sFound; }
const char *Ps2Where(void) { return sWhere; }
const char *Ps2Info(void) { return sInfo; }
int Ps2GameCount(void) { return sN; }

static int EndsWith(const char *s, const char *ext)
{
    size_t l = strlen(s), e = strlen(ext);
    return l >= e && !strcasecmp(s + l - e, ext);
}

static void GameRel(int g, char *out, int n) { snprintf(out, n, "%s/%s", sG[g].cd ? "CD" : "DVD", sG[g].file); }

const char *Ps2GameName(int i)
{
    static char b[4][96]; static int k;
    char *o = b[k++ & 3];
    const char *f = sG[i].file;
    /* prefixo de ID do OPL: "SLUS_201.23.Nome do Jogo.iso" */
    if (strlen(f) > 12 && isupper((unsigned char)f[0]) && isupper((unsigned char)f[1]) && isupper((unsigned char)f[2]) && isupper((unsigned char)f[3]) &&
        f[4] == '_' && isdigit((unsigned char)f[5]) && isdigit((unsigned char)f[6]) && isdigit((unsigned char)f[7]) && f[8] == '.' &&
        isdigit((unsigned char)f[9]) && isdigit((unsigned char)f[10]) && f[11] == '.')
        f += 12;
    snprintf(o, 96, "%s", f);
    size_t l = strlen(o);
    if (l > 4 && EndsWith(o, ".iso")) o[l - 4] = 0;
    return o;
}

const char *Ps2GameTags(int i)
{
    static char t[64], rel[140], key[160], v[8];
    GameRel(i, rel, sizeof rel);
    snprintf(t, sizeof t, "%s", sG[i].cd ? "CD" : "DVD");
    snprintf(key, sizeof key, "%s|", rel);
    if (KvHasPrefix(&sKv, key)) strcat(t, ", Own settings");
    snprintf(key, sizeof key, "%s|mc0", rel);
    if (KvFind(&sKv, key, v, sizeof v)) strcat(t, ", Memory card");
    return t;
}

static int Usable(int dev)
{
    if (dev == DEV_USB) { UsbPoll(); return UsbReady(); }
    if (dev == DEV_MC1) return McProbe(0, NULL) == 1;
    return DevReady(dev);
}

void Ps2Scan(void)
{
    static const char *dirs[] = { "neutrino", "Neutrino", "NEUTRINO", "APPS/neutrino", "APPS/Neutrino", "APPS/NEUTRINO" };
    static const int order[] = { DEV_USB, DEV_MX4, DEV_ATA, DEV_MC1 };
    static const int gorder[] = { DEV_USB, DEV_MX4, DEV_ATA };
    sFound = 0; sN = 0; sMods = 0; sWhere[0] = sInfo[0] = 0; sKv.len = 0; sTxt[0] = 0;
    for (int o = 0; o < 4 && !sFound; o++)
    {
        int dev = order[o];
        if (!Usable(dev)) continue;
        for (int k = 0; k < (int)(sizeof dirs / sizeof dirs[0]) && !sFound; k++)
        {
            char rel[60]; snprintf(rel, sizeof rel, "%s/neutrino.elf", dirs[k]);
            if (FsExists(dev, rel)) { sFound = 1; sDev = dev; snprintf(sDir, sizeof sDir, "%s", dirs[k]); }
        }
    }
    if (!sFound) return;
    snprintf(sWhere, sizeof sWhere, "%s: %s/", DevLabel(sDev), sDir);
    char rel[60]; snprintf(rel, sizeof rel, "%s/modules", sDir);
    sMods = FsList(sDev, rel, sList, 4) > 0;
    /* jogos: .iso em DVD/ e CD/. Primeiro no proprio dispositivo do Neutrino (se nao for o memory card), depois nos outros. */
    int cand[4], nc = 0;
    if (sDev != DEV_MC1) cand[nc++] = sDev;
    for (int i = 0; i < 3; i++) if (gorder[i] != sDev && Usable(gorder[i])) cand[nc++] = gorder[i];
    sGDev = nc ? cand[0] : DEV_USB;
    for (int c = 0; c < nc && !sN; c++)
    {
        sGDev = cand[c];
        for (int pass = 0; pass < 2; pass++)
        {
            int n = FsList(sGDev, pass ? "CD" : "DVD", sList, PS2G_MAX);
            for (int i = 0; i < n && sN < PS2G_MAX; i++)
                if (!sList[i].isdir && EndsWith(sList[i].name, ".iso"))
                { snprintf(sG[sN].file, sizeof sG[sN].file, "%s", sList[i].name); sG[sN].cd = (unsigned char)pass; sN++; }
        }
    }
    if (!nc) snprintf(sInfo, sizeof sInfo, "%s  -  no game drive (USB, MX4SIO or HDD)%s", sWhere, sMods ? "" : "  -  modules/ MISSING");
    else snprintf(sInfo, sizeof sInfo, "%s  -  %d game%s%s%s", sWhere, sN, sN == 1 ? "" : "s", sGDev != sDev ? " on " : "", sGDev != sDev ? DevLabel(sGDev) : "");
    if (nc && !sMods) strncat(sInfo, "  -  modules/ MISSING", sizeof sInfo - strlen(sInfo) - 1);
    snprintf(rel, sizeof rel, "%s/xmb-games.cfg", sDir);
    int n = FsRead(sDev, rel, sTxt, sizeof sTxt - 2);
    sKv.len = n < 0 ? 0 : n; sTxt[sKv.len] = 0;
}

static int Save(void)
{
    char rel[60]; snprintf(rel, sizeof rel, "%s/xmb-games.cfg", sDir);
    return SaveAsync(sDev, rel, sTxt, sKv.len) == 0 ? 0 : -1;       /* em segundo plano */
}

/* ---------- opcoes ---------- */
typedef struct { const char *label, *key; int icon; int n; const char *val[6], *name[6]; } Opt;
static const Opt kOpt[] = {
    { "Video Mode",            "gsm",  ICON_DISPLAY, 6, { "def", "fp2", "fp1", "1080ix1", "1080ix2", "1080ix3" },
      { "Default (480i/576i)", "Force 480p/576p", "Force 240p/288p", "1080i x1 (small)", "1080i x2", "1080i x3" } },
    { "GS Compatibility",      "gsmc", ICON_DISPLAY, 4, { "none", "1", "2", "3" }, { "None", "Field flip 1 (GSM/OPL)", "Field flip 2", "Field flip 3" } },
    { "Fast Reads (gc 0)",     "gc0",  ICON_INFO,    2, { "off", "on" }, { "Off", "On" } },
    { "Sync Reads (gc 2)",     "gc2",  ICON_INFO,    2, { "off", "on" }, { "Off", "On" } },
    { "Unhook Syscalls (gc 3)", "gc3", ICON_INFO,    2, { "off", "on" }, { "Off", "On" } },
    { "Emulate DVD-DL (gc 5)", "gc5",  ICON_INFO,    2, { "off", "on" }, { "Off", "On" } },
    { "Fix Buffer Overrun (gc 7)", "gc7", ICON_INFO, 2, { "off", "on" }, { "Off", "On" } },
    { "PS2 Logo",              "logo", ICON_FOLDER,  2, { "off", "on" }, { "Off", "On" } },
    { "Debug Colors",          "dbc",  ICON_THEME,   2, { "off", "on" }, { "Off", "On" } },
};
#define NOPT ((int)(sizeof kOpt / sizeof kOpt[0]))

/* chave global ("gsm") ou do jogo ("DVD/Jogo.iso|gsm") */
static void Key(int game, const char *key, char *out, int n)
{
    if (game < 0) { snprintf(out, n, "%s", key); return; }
    char rel[140]; GameRel(game, rel, sizeof rel);
    snprintf(out, n, "%s|%s", rel, key);
}
static int Get(int game, const char *key, char *val, int nval)
{
    char k[200]; Key(game, key, k, sizeof k);
    return KvFind(&sKv, k, val, nval);
}
static int Set(int game, const char *key, const char *val)
{
    char k[200]; Key(game, key, k, sizeof k);
    int r = KvPut(&sKv, k, val);
    return r < 0 ? r : Save();
}
static int Idx(const Opt *op, const char *v)
{
    for (int i = 0; i < op->n; i++) if (!strcasecmp(v, op->val[i])) return i;
    return -2;
}
/* valor efetivo: do jogo, senao o global, senao o padrao (indice 0) */
static int Eff(int game, const Opt *op)
{
    char v[64]; int ix;
    if (game >= 0 && Get(game, op->key, v, sizeof v) && (ix = Idx(op, v)) >= 0) return ix;
    if (Get(-1, op->key, v, sizeof v) && (ix = Idx(op, v)) >= 0) return ix;
    return 0;
}

void Ps2PageOpen(int game)
{
    (void)game;
    sNVmc = 0;
    int n = FsList(sGDev, "VMC", sList, PS2G_MAX);
    for (int i = 0; i < n && sNVmc < 16; i++)
        if (!sList[i].isdir && (EndsWith(sList[i].name, ".bin") || EndsWith(sList[i].name, ".vmc")))
            sVmc[sNVmc++] = sList[i];
}
int Ps2PageRows(int game) { return game < 0 ? NOPT : NOPT + 2; }   /* por jogo: + cartoes virtuais 0 e 1 */
const char *Ps2RowLabel(int game, int r)
{
    (void)game;
    if (r < NOPT) return kOpt[r].label;
    return r == NOPT ? "Memory Card 0 (virtual)" : "Memory Card 1 (virtual)";
}
int Ps2RowIcon(int game, int r) { (void)game; return r < NOPT ? kOpt[r].icon : ICON_MEMCARD; }

const char *Ps2RowValue(int game, int r)
{
    static char b[200];
    char v[160];
    if (r >= NOPT)
    {
        if (!Get(game, r == NOPT ? "mc0" : "mc1", v, sizeof v)) return sNVmc ? "Off" : "Off  (put .bin files in VMC/)";
        const char *f = strrchr(v, '/'); snprintf(b, sizeof b, "%s", f ? f + 1 : v); return b;
    }
    const Opt *op = &kOpt[r];
    int has = Get(game, op->key, v, sizeof v), ix = has ? Idx(op, v) : -1;
    if (game < 0)
    {
        if (!has) { snprintf(b, sizeof b, "%s  (default)", op->name[0]); return b; }
        if (ix >= 0) return op->name[ix];
    }
    else
    {
        if (!has || ix < 0) { snprintf(b, sizeof b, "Global: %s", op->name[Eff(-1, op)]); return b; }
        return op->name[ix];
    }
    snprintf(b, sizeof b, "Custom: %.150s", v); return b;
}

int Ps2RowCycle(int game, int r)
{
    char v[160];
    if (r >= NOPT)           /* cartao virtual: (Off) -> arquivo 0 -> arquivo 1 ... -> (Off) */
    {
        const char *key = r == NOPT ? "mc0" : "mc1";
        if (!sNVmc) return 1;
        int has = Get(game, key, v, sizeof v), cur = -1;
        if (has) for (int i = 0; i < sNVmc; i++) { char rel[120]; snprintf(rel, sizeof rel, "VMC/%s", sVmc[i].name); if (!strcasecmp(rel, v)) cur = i; }
        int nxt = has ? cur + 1 : 0;
        if (has && cur < 0) nxt = 0;
        if (nxt >= sNVmc) return Set(game, key, NULL);
        char rel[120]; snprintf(rel, sizeof rel, "VMC/%s", sVmc[nxt].name);
        return Set(game, key, rel);
    }
    const Opt *op = &kOpt[r];
    int has = Get(game, op->key, v, sizeof v), ix = has ? Idx(op, v) : -1;
    if (game >= 0)           /* por jogo: (global) -> v0 -> v1 ... -> (global) */
    {
        if (ix == op->n - 1) return Set(game, op->key, NULL);
        return Set(game, op->key, op->val[ix < 0 ? 0 : ix + 1]);
    }
    if (!has) ix = 0;
    return Set(game, op->key, op->val[(ix < 0 ? 0 : ix + 1) % op->n]);
}

const char *Ps2Check(int g)
{
    (void)g;
    if (!sMods) return "modules/ folder is missing in the Neutrino folder";
    return NULL;
}

/* monta: neutrino.elf -cwd=mass:/<pasta> -dvd=usb:DVD/jogo.iso [-gsm=..] [-gc=..] [-mc0=..] [-mc1=..] [-logo] [-dbc] */
int Ps2Launch(int g, BootReq *r, const char **err)
{
    char rel[140];
    if (!sFound || g < 0 || g >= sN) return -1;
    if (sN == 0) { *err = "No games found"; return -1; }
    memset(r, 0, sizeof *r);
    r->dev = sDev; r->keepIop = 1;     /* o Neutrino reinicia o IOP sozinho; o ELF dele precisa dos nossos drivers de armazenamento para ler modules/ e config/ */
    r->keepMc = (sDev == DEV_MC1);     /* no memory card: manter XMCMAN/SIO2MAN carregados para ele conseguir ler la */
    snprintf(r->rel, sizeof r->rel, "%s/neutrino.elf", sDir);
    GameRel(g, rel, sizeof rel);
    int n = 0, w = 0;
    #define ARG(...) do { w = snprintf(r->args[n], sizeof r->args[n], __VA_ARGS__); if (w >= (int)sizeof r->args[n]) { *err = "Game name too long"; return -1; } n++; } while (0)
    { const char *root = sDev == DEV_MC1 ? "mc0:" : DevRoot(sDev); ARG("-cwd=%s/%s", sDev == DEV_USB ? "mass:" : root ? root : "mass:", sDir); }
    ARG("-dvd=%s:%s", Bsd(), rel);
    {   /* video: -gsm=<modo>[:<compat>] */
        int v = Eff(g, &kOpt[0]), c = Eff(g, &kOpt[1]);
        if (v || c) ARG("-gsm=%s%s%s", v ? kOpt[0].val[v] : "", c ? ":" : "", c ? kOpt[1].val[c] : "");
    }
    {   /* modos de compatibilidade: -gc=<digitos> */
        char d[8]; int k = 0;
        for (int i = 2; i <= 6; i++) if (Eff(g, &kOpt[i])) d[k++] = kOpt[i].key[2];
        d[k] = 0;
        if (k) ARG("-gc=%s", d);
    }
    for (int m = 0; m < 2; m++)
    {
        char v[120];
        if (Get(g, m ? "mc1" : "mc0", v, sizeof v) && v[0]) ARG("-mc%d=%s:%s", m, Bsd(), v);
    }
    if (Eff(g, &kOpt[7])) ARG("-logo");
    if (Eff(g, &kOpt[8])) ARG("-dbc");
    #undef ARG
    r->nargs = n;
    return 0;
}
