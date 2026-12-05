#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "ps1.h"
#include "storage.h"
#include "kv.h"
#include "boot.h"
#include "procgen.h"

typedef struct { char name[96]; char tags[72]; int ok; } Game;
static int sFound, sDev, sBios, sN;
static char sDir[8] = "Ember", sWhere[48], sInfo[80], sSelf[160];
static Game sG[PS1_MAX];

void Ps1SetSelf(const char *a)
{
    sSelf[0] = 0;
    if (!a) return;
    if (!strncmp(a, "host", 4) || !strncmp(a, "cdrom", 5) || !a[0]) return;   /* nao da para voltar para la */
    snprintf(sSelf, sizeof sSelf, "%s", a);
}

int Ps1Found(void) { return sFound; }
const char *Ps1Where(void) { return sWhere; }
const char *Ps1Info(void) { return sInfo; }
int Ps1GameCount(void) { return sN; }
const char *Ps1GameName(int i) { return sG[i].name; }
const char *Ps1GameTags(int i) { return sG[i].tags; }
int Ps1BiosOk(void) { return sBios; }
int Ps1GameOk(int i) { return sG[i].ok; }

static int EndsWith(const char *s, const char *ext)
{
    size_t l = strlen(s), e = strlen(ext);
    return l >= e && !strcasecmp(s + l - e, ext);
}

static void Tag(char *tags, int n, const char *t)
{
    if (strlen(tags) + strlen(t) + 3 >= (size_t)n) return;
    if (tags[0]) strcat(tags, ", ");
    strcat(tags, t);
}

static void ScanGame(Game *g)
{
    static DirEnt e[48];
    char rel[200]; snprintf(rel, sizeof rel, "%s/games/%s", sDir, g->name);
    int n = FsList(sDev, rel, e, 48), cue = 0, bin = 0, disc = 0, chit = 0, sbi = 0, shared = 0, set = 0;
    g->tags[0] = 0; g->ok = 0;
    for (int i = 0; i < n; i++)
    {
        if (e[i].isdir) continue;
        if (EndsWith(e[i].name, ".cue")) cue++;
        else if (EndsWith(e[i].name, ".bin")) bin++;
        else if (!strcasecmp(e[i].name, "Discs.txt")) disc = 1;
        else if (!strcasecmp(e[i].name, "Cheats.txt")) chit = 1;
        else if (EndsWith(e[i].name, ".sbi") || EndsWith(e[i].name, ".lsd")) sbi = 1;
        else if (!strcasecmp(e[i].name, "SharedMC.txt")) shared = 1;
        else if (!strcasecmp(e[i].name, "settings.txt")) set = 1;
    }
    g->ok = (cue || bin);
    if (!g->ok) { snprintf(g->tags, sizeof g->tags, "No .cue/.bin found"); return; }
    if (disc) Tag(g->tags, sizeof g->tags, "Multi-disc");
    if (chit) Tag(g->tags, sizeof g->tags, "Cheats");
    if (sbi) Tag(g->tags, sizeof g->tags, "LibCrypt");
    if (shared) Tag(g->tags, sizeof g->tags, "Shared card");
    if (set) Tag(g->tags, sizeof g->tags, "Own settings");
    if (!g->tags[0]) snprintf(g->tags, sizeof g->tags, "%s", cue ? "CUE/BIN" : "BIN");
}

/* o dispositivo esta pronto para procurar o Ember? (APA: usa a particao __common) */
static int DevUsable(int dev)
{
    switch (dev)
    {
    case DEV_USB: UsbPoll(); return UsbReady();
    case DEV_MC1: case DEV_MC2: return McProbe(dev - 1, NULL) == 1;
    case DEV_APA: return DevReady(DEV_APA) && ApaMount("__common") == 0;
    default: return DevReady(dev);
    }
}

void Ps1Scan(void)
{
    static const char *names[2] = { "Ember", "EMBER" };      /* memory card e PFS diferenciam maiusculas; FAT nao */
    static const int order[] = { DEV_USB, DEV_MX4, DEV_ATA, DEV_APA, DEV_MC1, DEV_MC2 };
    static DirEnt list[PS1_MAX + 8];
    sFound = 0; sN = 0; sWhere[0] = sInfo[0] = 0;
    for (int o = 0; o < (int)(sizeof order / sizeof order[0]) && !sFound; o++)
    {
        int dev = order[o];
        if (!DevUsable(dev)) continue;
        for (int k = 0; k < 2 && !sFound; k++)
        {
            char rel[40]; snprintf(rel, sizeof rel, "%s/ember.elf", names[k]);
            if (FsExists(dev, rel)) { sFound = 1; sDev = dev; snprintf(sDir, sizeof sDir, "%s", names[k]); }
        }
    }
    if (!sFound) return;
    snprintf(sWhere, sizeof sWhere, "%s: %s/", DevLabel(sDev), sDir);
    char rel[48]; snprintf(rel, sizeof rel, "%s/bios.bin", sDir);
    sBios = FsExists(sDev, rel);
    snprintf(sInfo, sizeof sInfo, "%s  -  bios.bin %s", sWhere, sBios ? "OK" : "MISSING");
    snprintf(rel, sizeof rel, "%s/games", sDir);
    int n = FsList(sDev, rel, list, PS1_MAX + 8);
    for (int i = 0; i < n && sN < PS1_MAX; i++)
        if (list[i].isdir) { snprintf(sG[sN].name, sizeof sG[sN].name, "%s", list[i].name); ScanGame(&sG[sN]); sN++; }
}

const char *Ps1Check(int g)
{
    if (!sBios) return "bios.bin is missing in the Ember folder";
    if (!sG[g].ok) return "No .cue/.bin in this game's folder";
    return NULL;
}

int Ps1Launch(int g, BootReq *r, const char **err)
{
    static char e[48];
    if (!sFound || g < 0 || g >= sN) return -1;
    if (strlen(sG[g].name) >= sizeof r->args[0]) { *err = "Game folder name too long"; return -1; }
    if (sDev == DEV_APA && ApaMount("__common") != 0) { *err = "Cannot mount the HDD partition"; return -1; }
    memset(r, 0, sizeof *r);
    r->dev = sDev; r->keepIop = 1; r->nargs = 1;                  /* o Ember herda os drivers do IOP: nao reiniciar */
    snprintf(r->rel, sizeof r->rel, "%s/ember.elf", sDir);
    snprintf(r->args[0], sizeof r->args[0], "%s", sG[g].name);
    (void)e;
    return 0;
}

/* ---------- settings.txt: "chave: valor" por linha; '#' e ';' sao comentarios; chaves desconhecidas sao preservadas ---------- */
static char sTxt[4096];
static Kv sKv = { sTxt, sizeof sTxt, 0 };

static void SetPath(int game, char *rel, int n)
{
    if (game < 0) snprintf(rel, n, "%s/settings.txt", sDir);
    else snprintf(rel, n, "%s/games/%s/settings.txt", sDir, sG[game].name);
}

void Ps1PageOpen(int game)
{
    char rel[220]; SetPath(game, rel, sizeof rel);
    int n = FsRead(sDev, rel, sTxt, sizeof sTxt - 2);
    sKv.len = n < 0 ? 0 : n; sTxt[sKv.len] = 0;
}

static int Put(int game, const char *key, const char *val)   /* val NULL = remove a chave; grava o arquivo */
{
    int r = KvPut(&sKv, key, val);
    if (r < 0) return r;
    char rel[220]; SetPath(game, rel, sizeof rel);
    return SaveAsync(sDev, rel, sTxt, sKv.len) == 0 ? 0 : -1;       /* em segundo plano */
}

typedef struct { const char *label, *key; int icon, perGame, n; const char *val[4], *name[4]; } Opt;
static const Opt kOpt[] = {
    { "Display",            "display",     ICON_DISPLAY, 0, 3, { "480", "240", "480p" },        { "480i", "240p", "480p" } },
    { "Deinterlace (480p)", "deinterlace", ICON_DISPLAY, 1, 2, { "blend", "weave" },            { "Blend", "Weave" } },
    { "Shading",            "shading",     ICON_THEME,   1, 3, { "15", "24", "24d" },           { "15-bit", "24-bit", "24-bit dark" } },
    { "Dither",             "dither",      ICON_THEME,   1, 2, { "on", "off" },                 { "On", "Off" } },
    { "Timing",             "timing",      ICON_INFO,    1, 3, { "auto", "ntsc", "pal" },       { "Auto", "NTSC 60 Hz", "PAL 50 Hz" } },
    { "Controller",         "controller",  ICON_GAME,    1, 3, { "auto", "analog", "d2a" },     { "Auto", "Analog", "Digital to analog" } },
    { "Ember Menu",         "menu",        ICON_FOLDER,  0, 2, { "on", "off" },                 { "On", "Off" } },
    { "Debug Log",          "debug",       ICON_INFO,    0, 2, { "off", "on" },                 { "Off", "On" } },
};
#define NOPT ((int)(sizeof kOpt / sizeof kOpt[0]))

/* linha r da pagina -> opcao (ou NOPT = linha especial "Exit to this menu", so na pagina global) */
static int RowToOpt(int game, int r)
{
    if (game >= 0) { for (int i = 0; i < NOPT; i++) if (kOpt[i].perGame && r-- == 0) return i; return -1; }
    return r < NOPT ? r : r == NOPT ? NOPT : -1;
}
int Ps1PageRows(int game)
{
    if (game >= 0) { int n = 0; for (int i = 0; i < NOPT; i++) n += kOpt[i].perGame; return n; }
    return NOPT + 1;
}
const char *Ps1RowLabel(int game, int r)
{
    int o = RowToOpt(game, r);
    return o < 0 ? "" : o == NOPT ? "Exit Game Returns Here" : kOpt[o].label;
}
int Ps1RowIcon(int game, int r)
{
    int o = RowToOpt(game, r);
    return o < 0 ? ICON_INFO : o == NOPT ? ICON_ARROW : kOpt[o].icon;
}

static int CurIdx(const Opt *op, const char *v)
{
    for (int i = 0; i < op->n; i++) if (!strcasecmp(v, op->val[i])) return i;
    return -2;
}

const char *Ps1RowValue(int game, int r)
{
    static char b[200];
    char v[160]; int o = RowToOpt(game, r);
    if (o < 0) return "";
    int has = KvFind(&sKv, o == NOPT ? "exit path" : kOpt[o].key, v, sizeof v);
    if (o == NOPT)
    {
        if (!has || !v[0]) return "Off  (back to the PS2 browser)";
        if (sSelf[0] && !strcasecmp(v, sSelf)) return "On  (back to this menu)";
        snprintf(b, sizeof b, "Custom: %.150s", v); return b;
    }
    const Opt *op = &kOpt[o];
    if (!has) { if (game >= 0) return "Global setting"; snprintf(b, sizeof b, "%s  (default)", op->name[0]); return b; }
    int ix = CurIdx(op, v);
    if (ix >= 0) return op->name[ix];
    snprintf(b, sizeof b, "Custom: %.150s", v); return b;
}

int Ps1RowCycle(int game, int r)
{
    char v[160]; int o = RowToOpt(game, r);
    if (o < 0) return 1;
    if (o == NOPT)    /* alterna "exit path" entre este programa e vazio */
    {
        if (!sSelf[0]) return 1;
        int has = KvFind(&sKv, "exit path", v, sizeof v);
        if (has && !strcasecmp(v, sSelf)) return Put(game, "exit path", NULL);
        return Put(game, "exit path", sSelf);
    }
    const Opt *op = &kOpt[o];
    int has = KvFind(&sKv, op->key, v, sizeof v), ix = has ? CurIdx(op, v) : -1;
    if (game >= 0)    /* por jogo: (global) -> v0 -> v1 -> ... -> (global) */
    {
        if (ix == op->n - 1) return Put(game, op->key, NULL);
        return Put(game, op->key, op->val[ix < 0 ? 0 : ix + 1]);
    }
    if (!has) ix = 0;                  /* sem a chave vale o padrao (indice 0): o primeiro toque ja muda para o proximo */
    return Put(game, op->key, op->val[(ix < 0 ? 0 : ix + 1) % op->n]);
}
