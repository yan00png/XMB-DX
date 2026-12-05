/* Interface estilo XMB do PS3 (alfa): barra de categorias na horizontal, lista de itens na vertical,
 * ondas animadas ao fundo. Tudo desenhado por primitivas + atlas procedurais (nada e carregado de arquivo). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "xmb.h"
#include "video.h"
#include "gfx.h"
#include "input.h"
#include "audio.h"
#include "storage.h"
#include "intro.h"
#include "boot.h"
#include "ps1.h"
#include "ps2g.h"
#include "apps.h"

extern unsigned gBootMs[7];
#define VERSION_STR "PS2  alpha 0.1"

/* ---------- temas (cores das ondas) ---------- */
static const struct { const char *name; uint8_t top[3], bot[3], wave[3]; } kThemes[] = {
    { "Classic", {0, 0, 0},      {0, 0, 0},    {215, 220, 235} },
    { "Ocean",   {20, 58, 120}, {3, 9, 26},  {110, 175, 255} },
    { "Teal",    {10, 82, 92},  {2, 16, 22}, {90, 230, 215} },
    { "Forest",  {22, 82, 44},  {3, 18, 10}, {150, 235, 120} },
    { "Violet",  {70, 36, 120}, {12, 6, 30}, {190, 140, 255} },
    { "Crimson", {118, 22, 40}, {26, 4, 10}, {255, 120, 130} },
    { "Amber",   {120, 70, 12}, {28, 14, 3}, {255, 200, 100} },
    { "Slate",   {52, 60, 76},  {10, 12, 18},{190, 205, 230} },
    { "Rose",    {128, 40, 96}, {30, 6, 22}, {255, 150, 215} },
};
#define NTHEMES ((int)(sizeof kThemes / sizeof kThemes[0]))

/* ---------- estado ---------- */
enum { UI_MENU, UI_BROWSER, UI_INFO, UI_TABSET, UI_SUB };
#define CAT_PS1 5
#define CAT_PS2 6
#define CAT_APPS 7
static int sUi = UI_MENU;
/* item de menu: ou executa uma acao (act) ou abre um submenu (kids), como no XMB do PS3 */
typedef struct Item { const char *label; int icon; const char *(*sub)(void); int (*act)(void); const struct Item *kids; int nkids; } Item;
/* pilha de submenus (nivel 1..3); nivel 0 = lista da categoria */
typedef struct { const Item *items; int n, sel; float pos; const char *title; } Level;
static Level sLv[4];
static int sDepth;
static void BackToMenu(void) { sUi = sDepth > 0 ? UI_SUB : UI_MENU; }
static void PushSub(const Item *it)
{
    if (sDepth >= 3) return;
    sDepth++;
    sLv[sDepth].items = it->kids; sLv[sDepth].n = it->nkids; sLv[sDepth].sel = 0; sLv[sDepth].pos = 0; sLv[sDepth].title = it->label;
    sUi = UI_SUB;
}
static int sTheme, sMusicOn = 1, sVolIdx = 3, sAspPref = AR_16_9;
static int sCat = 4, sItem[10];
static float sCatPos = 4, sItemPos[10], sT;
static unsigned sFrame;
static char sToast[64]; static int sToastT;
static struct { int active, prevMode, prevAsp, frames; } sPend;   /* confirmacao do modo de video */
static int sMcState[2], sMcFree[2];
static int sBootPend, sPsGame, sPsSel;      /* sBootPend: quadros ate o boot (mostra "Starting...") */
static float sPsPos;
static BootReq sReq;                          /* ELF escolhido */
static char sBootName[48];
static const int kVol[] = { 25, 50, 75, 100 };

typedef struct { const char *label; int icon; const Item *items; int n; } Cat;

static void Toast(const char *s) { snprintf(sToast, sizeof sToast, "%s", s); sToastT = 150; }

/* ---------- navegador de arquivos (USB / memory card) ---------- */
#define MAXENT 96
static struct { int dev; char path[160]; DirEnt ent[MAXENT]; int n, sel; float pos; int err, apaPick; } br;   /* apaPick: lista de particoes do HD APA */

static void BrowserLoad(void)
{
    br.err = 0;
    br.n = (br.dev == DEV_APA && br.apaPick) ? ApaPartitions(br.ent, MAXENT) : FsList(br.dev, br.path, br.ent, MAXENT);
    if (br.n < 0) { br.n = 0; br.err = 1; }
    br.sel = 0; br.pos = 0;
}
static void OpenBrowser(int dev) { br.dev = dev; br.path[0] = 0; br.apaPick = (dev == DEV_APA); BrowserLoad(); sUi = UI_BROWSER; }

/* carregar drivers (MX4SIO/HD) demora: mostra "Starting..." por 2 quadros e so entao bloqueia */
static int sBusy, sBusyDev, sBusyOpen;
static char sBusyMsg[48];
static const char *sDevErr[3];                  /* ultimo erro: [0] MX4SIO, [1] HD */
static void StartEnable(int dev, int open);

static void RefreshDevices(void)
{
    UsbPoll();
    for (int p = 0; p < 2; p++) sMcState[p] = McProbe(p, &sMcFree[p]);
}

static int IsElf(const char *n)
{
    size_t l = strlen(n);
    return l > 4 && n[l - 4] == '.' && (n[l - 3] | 32) == 'e' && (n[l - 2] | 32) == 'l' && (n[l - 1] | 32) == 'f';
}
int XmbTakeBoot(BootReq *out)       /* o laco principal chama todo quadro; 1 = dar boot agora */
{
    if (sBootPend != 1) return 0;
    sBootPend = 0; *out = sReq;
    return 1;
}
void XmbBootFailed(int code) { Toast(BootErrText(code)); AudioPlaySfx(SFX_ERROR); }

/* ---------- video ---------- */
static void ApplyVideo(int mode, int asp, int confirm)
{
    int pm = gVidMode, pa = sAspPref;
    sAspPref = asp;
    VideoInit(mode, asp);
    GfxUpload();
    if (confirm) { sPend.active = 1; sPend.prevMode = pm; sPend.prevAsp = pa; sPend.frames = 600; }
}

/* ---------- itens ---------- */
static char sSb[72];
static const char *SubVideo(void)
{
    static const char *a[] = { "4:3", "16:9", "16:9" };
    snprintf(sSb, sizeof sSb, "%s  %s", VideoName(), gAspect == AR_16_9 ? "16:9" : a[0]);
    return sSb;
}
static const char *SubAspect(void)
{
    if (gVidMode != VM_480P) return gVidMode == VM_480I ? "Fixed 4:3 in 480i" : "Fixed 16:9 in 1080i";
    return gAspect == AR_16_9 ? "16:9 (full screen)" : "4:3 (side bars)";
}
static const char *SubTheme(void) { return kThemes[sTheme].name; }
static const char *SubMusic(void) { return AudioOk() ? (sMusicOn ? "On" : "Off") : "Audio unavailable"; }
static const char *SubVol(void) { snprintf(sSb, sizeof sSb, "%d%%", kVol[sVolIdx]); return sSb; }
static const char *SubVer(void) { return "Version and devices"; }
static const char *SubSoon(void) { return "Coming soon"; }
static const char *SubMc(int p)
{
    if (sMcState[p] == 1) snprintf(sSb, sizeof sSb, "%d KB free", sMcFree[p]);
    else snprintf(sSb, sizeof sSb, "%s", sMcState[p] == 2 ? "Not formatted" : "No card");
    return sSb;
}
static const char *SubMc0(void) { return SubMc(0); }
static const char *SubMc1(void) { return SubMc(1); }
static const char *SubUsb(void) { if (UsbReady()) { snprintf(sSb, sizeof sSb, "Connected (%s)", UsbDev()); return sSb; } return "Not connected"; }

static int ActVideo(void) { ApplyVideo((gVidMode + 1) % VM_COUNT, sAspPref, 1); return 0; }
static int ActAspect(void) { if (gVidMode != VM_480P) return 1; ApplyVideo(VM_480P, sAspPref == AR_16_9 ? AR_4_3 : AR_16_9, 0); return 0; }
static int ActTheme(void) { sTheme = (sTheme + 1) % NTHEMES; return 0; }
static int ActMusic(void) { if (!AudioOk()) return 1; sMusicOn ^= 1; AudioSetMusic(sMusicOn); return 0; }
static int ActVol(void) { sVolIdx = (sVolIdx + 1) % 4; AudioSetVolume(kVol[sVolIdx]); return 0; }
static int ActInfo(void) { RefreshDevices(); sUi = UI_INFO; return 0; }
static int ActNone(void) { return 1; }
static int ActMc(int p) { sMcState[p] = McProbe(p, &sMcFree[p]); if (sMcState[p] != 1) { Toast(sMcState[p] == 2 ? "Memory card is not formatted" : "No memory card"); return 1; } OpenBrowser(1 + p); return 0; }
static int ActMc0(void) { return ActMc(0); }
static int ActMc1(void) { return ActMc(1); }
static const char *SubMx4(void)
{
    if (DevReady(DEV_MX4)) { snprintf(sSb, sizeof sSb, "Ready  (%s)", DevRoot(DEV_MX4)); return sSb; }
    return sDevErr[0] ? sDevErr[0] : "Off  (press X to start)";
}
static const char *SubHdd(void)       /* aba Settings: liga o HD (exFAT e/ou APA) */
{
    if (DevReady(DEV_ATA) || DevReady(DEV_APA)) { snprintf(sSb, sizeof sSb, "Ready  (%s%s%s)", DevReady(DEV_ATA) ? "exFAT" : "", DevReady(DEV_ATA) && DevReady(DEV_APA) ? " + " : "", DevReady(DEV_APA) ? "APA" : ""); return sSb; }
    return sDevErr[1] ? sDevErr[1] : "Off  (press X to start)";
}
static const char *SubAta(void) { return DevReady(DEV_ATA) ? "Ready" : "Press X to start the HDD"; }
static const char *SubApa(void) { return DevReady(DEV_APA) ? "Ready  (choose a partition)" : "Press X to start the HDD"; }
static int ActSetMx4(void) { if (DevReady(DEV_MX4)) { Toast("MX4SIO is already running"); return 1; } StartEnable(DEV_MX4, 0); return 0; }
static int ActSetHdd(void) { if (DevReady(DEV_ATA) || DevReady(DEV_APA)) { Toast("The HDD is already running"); return 1; } StartEnable(-1, 0); return 0; }
static int ActBrowseMx4(void) { if (DevReady(DEV_MX4)) OpenBrowser(DEV_MX4); else StartEnable(DEV_MX4, 1); return 0; }
static int ActBrowseAta(void) { if (DevReady(DEV_ATA)) OpenBrowser(DEV_ATA); else StartEnable(DEV_ATA, 1); return 0; }
static int ActBrowseApa(void) { if (DevReady(DEV_APA)) OpenBrowser(DEV_APA); else StartEnable(DEV_APA, 1); return 0; }
static int ActUsb(void) { UsbPoll(); if (!UsbReady()) { Toast("No USB drive found"); return 1; } OpenBrowser(0); return 0; }

#define NA(a) (int)(sizeof(a) / sizeof((a)[0]))

/* ---- escolhas diretas (uma linha por valor, "Selected" marca o atual) ---- */
static int SetMode(int m)
{
    if (m == gVidMode) { Toast("This video mode is already active"); return 1; }
    ApplyVideo(m, sAspPref, 1);
    return 0;
}
#define MODE_FN(n, m) static int ActMode##n(void) { return SetMode(m); } static const char *SubMode##n(void) { return gVidMode == (m) ? "Selected" : ""; }
MODE_FN(0, VM_480I) MODE_FN(1, VM_480P) MODE_FN(2, VM_1080I)
static int SetAsp(int a)
{
    if (gVidMode != VM_480P) { Toast("Aspect ratio is fixed: 4:3 in 480i, 16:9 in 1080i"); return 1; }
    if (gAspect != a) ApplyVideo(VM_480P, a, 0);
    return 0;
}
static const char *SubAspSel(int a)
{
    if (gVidMode == VM_480P) return gAspect == a ? "Selected" : "";
    return ((a == AR_4_3 && gVidMode == VM_480I) || (a == AR_16_9 && gVidMode == VM_1080I)) ? "Selected  (fixed in this mode)" : "";
}
static int ActAsp169(void) { return SetAsp(AR_16_9); }
static int ActAsp43(void) { return SetAsp(AR_4_3); }
static const char *SubAsp169(void) { return SubAspSel(AR_16_9); }
static const char *SubAsp43(void) { return SubAspSel(AR_4_3); }
static int SetMusic(int on) { if (!AudioOk()) return 1; sMusicOn = on; AudioSetMusic(on); return 0; }
static int ActMusOn(void) { return SetMusic(1); }
static int ActMusOff(void) { return SetMusic(0); }
static const char *SubMusOn(void) { return AudioOk() ? (sMusicOn ? "Selected" : "") : "Audio unavailable"; }
static const char *SubMusOff(void) { return AudioOk() ? (!sMusicOn ? "Selected" : "") : "Audio unavailable"; }
#define VOL_FN(i) static int ActVol##i(void) { sVolIdx = i; AudioSetVolume(kVol[i]); return 0; } static const char *SubVol##i(void) { return sVolIdx == i ? "Selected" : ""; }
VOL_FN(0) VOL_FN(1) VOL_FN(2) VOL_FN(3)
static int sNavSnd = 1;
static int ActNavOn(void) { sNavSnd = 1; AudioSetSfx(1); return 0; }
static int ActNavOff(void) { sNavSnd = 0; AudioSetSfx(0); return 0; }
static const char *SubNavOn(void) { return sNavSnd ? "Selected" : ""; }
static const char *SubNavOff(void) { return !sNavSnd ? "Selected" : ""; }
static const char *SubNav(void) { return sNavSnd ? "On" : "Off"; }
#define THEME_FN(i) static int ActTh##i(void) { sTheme = i; return 0; } static const char *SubTh##i(void) { return sTheme == i ? "Selected" : ""; }
THEME_FN(0) THEME_FN(1) THEME_FN(2) THEME_FN(3) THEME_FN(4) THEME_FN(5) THEME_FN(6) THEME_FN(7) THEME_FN(8)

/* ---- resumos mostrados na linha do submenu pai ---- */
static const char *SubVideoOut(void) { return VideoName(); }
static const char *SubSoundSum(void) { snprintf(sSb, sizeof sSb, "Music %s,  volume %d%%", sMusicOn ? "on" : "off", kVol[sVolIdx]); return sSb; }
static const char *SubStorSum(void) { snprintf(sSb, sizeof sSb, "MX4SIO %s,  HDD %s", DevReady(DEV_MX4) ? "ready" : "off", (DevReady(DEV_ATA) || DevReady(DEV_APA)) ? "ready" : "off"); return sSb; }
static const char *SubDevSum(void) { return "USB, MX4SIO, HDD and memory cards"; }
static const char *SubMcSum(void) { return "Browse saved data"; }

/* ---- listas de escolha ---- */
static const Item kThemeKids[] = {
    { "Classic", ICON_THEME, SubTh0, ActTh0 }, { "Ocean", ICON_THEME, SubTh1, ActTh1 }, { "Teal", ICON_THEME, SubTh2, ActTh2 },
    { "Forest", ICON_THEME, SubTh3, ActTh3 }, { "Violet", ICON_THEME, SubTh4, ActTh4 }, { "Crimson", ICON_THEME, SubTh5, ActTh5 },
    { "Amber", ICON_THEME, SubTh6, ActTh6 }, { "Slate", ICON_THEME, SubTh7, ActTh7 }, { "Rose", ICON_THEME, SubTh8, ActTh8 } };
static const Item kModeKids[] = {
    { "480i   (4:3)", ICON_DISPLAY, SubMode0, ActMode0 }, { "480p   (16:9 or 4:3)", ICON_DISPLAY, SubMode1, ActMode1 }, { "1080i   (16:9)", ICON_DISPLAY, SubMode2, ActMode2 } };
static const Item kAspKids[] = { { "16:9", ICON_DISPLAY, SubAsp169, ActAsp169 }, { "4:3", ICON_DISPLAY, SubAsp43, ActAsp43 } };
static const Item kDisplayKids[] = {
    { "Video Output Settings", ICON_DISPLAY, SubVideoOut, NULL, kModeKids, NA(kModeKids) },
    { "Aspect Ratio", ICON_DISPLAY, SubAspect, NULL, kAspKids, NA(kAspKids) } };
static const Item kMusKids[] = { { "On", ICON_MUSIC, SubMusOn, ActMusOn }, { "Off", ICON_MUSIC, SubMusOff, ActMusOff } };
static const Item kVolKids[] = { { "25%", ICON_SOUND, SubVol0, ActVol0 }, { "50%", ICON_SOUND, SubVol1, ActVol1 }, { "75%", ICON_SOUND, SubVol2, ActVol2 }, { "100%", ICON_SOUND, SubVol3, ActVol3 } };
static const Item kNavKids[] = { { "On", ICON_SOUND, SubNavOn, ActNavOn }, { "Off", ICON_SOUND, SubNavOff, ActNavOff } };
static const Item kSoundKids[] = {
    { "Ambient Music", ICON_MUSIC, SubMusic, NULL, kMusKids, NA(kMusKids) },
    { "Volume", ICON_SOUND, SubVol, NULL, kVolKids, NA(kVolKids) },
    { "Navigation Sounds", ICON_SOUND, SubNav, NULL, kNavKids, NA(kNavKids) } };
static const Item kStorageSetKids[] = { { "MX4SIO", ICON_MEMCARD, SubMx4, ActSetMx4 }, { "Internal HDD", ICON_DISC, SubHdd, ActSetHdd } };
static const Item kMcKids[] = { { "Memory Card Slot 1", ICON_MEMCARD, SubMc0, ActMc0 }, { "Memory Card Slot 2", ICON_MEMCARD, SubMc1, ActMc1 } };
static const Item kDevStor[] = {
    { "USB Mass Storage", ICON_USB, SubUsb, ActUsb }, { "MX4SIO (SD card)", ICON_MEMCARD, SubMx4, ActBrowseMx4 },
    { "Internal HDD (exFAT)", ICON_DISC, SubAta, ActBrowseAta }, { "Internal HDD (APA)", ICON_DISC, SubApa, ActBrowseApa } };
static const Item kDevAll[] = {
    { "USB Mass Storage", ICON_USB, SubUsb, ActUsb }, { "MX4SIO (SD card)", ICON_MEMCARD, SubMx4, ActBrowseMx4 },
    { "Internal HDD (exFAT)", ICON_DISC, SubAta, ActBrowseAta }, { "Internal HDD (APA)", ICON_DISC, SubApa, ActBrowseApa },
    { "Memory Card Slot 1", ICON_MEMCARD, SubMc0, ActMc0 }, { "Memory Card Slot 2", ICON_MEMCARD, SubMc1, ActMc1 } };
static const Item kNetKids[] = { { "Not available yet", ICON_INFO, SubSoon, ActNone } };

/* ---- categorias (estrutura do XMB do PS3: itens que abrem submenus) ---- */
static const Item kSettings[] = {
    { "Theme Settings", ICON_THEME, SubTheme, NULL, kThemeKids, NA(kThemeKids) },
    { "Display Settings", ICON_DISPLAY, SubVideo, NULL, kDisplayKids, NA(kDisplayKids) },
    { "Sound Settings", ICON_SOUND, SubSoundSum, NULL, kSoundKids, NA(kSoundKids) },
    { "Storage Settings", ICON_USB, SubStorSum, NULL, kStorageSetKids, NA(kStorageSetKids) },
    { "System Information", ICON_INFO, SubVer, ActInfo } };
static const Item kPhoto[] = { { "Storage Devices", ICON_USB, SubDevSum, NULL, kDevAll, NA(kDevAll) } };
static const Item kMusicI[] = {
    { "Music Settings", ICON_MUSIC, SubSoundSum, NULL, kSoundKids, NA(kSoundKids) },
    { "Storage Devices", ICON_USB, SubDevSum, NULL, kDevAll, NA(kDevAll) } };
static const Item kVideoI[] = {
    { "Video Settings", ICON_VIDEO, SubVideo, NULL, kDisplayKids, NA(kDisplayKids) },
    { "Storage Devices", ICON_USB, SubDevSum, NULL, kDevAll, NA(kDevAll) } };
static const Item kGame[] = {
    { "Memory Card Utility", ICON_MEMCARD, SubMcSum, NULL, kMcKids, NA(kMcKids) },
    { "Storage Devices", ICON_USB, SubDevSum, NULL, kDevStor, NA(kDevStor) } };
static const Item kTabDummy[] = { { "", ICON_DISC, SubSoon, ActNone } };   /* so ocupa o lugar: as linhas das abas PS1/PS2 sao dinamicas */
static const Item kNet[] = { { "Network Settings", ICON_NETWORK, SubSoon, NULL, kNetKids, NA(kNetKids) } };
static const Cat kCats[] = {
    { "Settings", ICON_SETTINGS, kSettings, NA(kSettings) }, { "Photo", ICON_PHOTO, kPhoto, NA(kPhoto) },
    { "Music", ICON_MUSIC, kMusicI, NA(kMusicI) }, { "Video", ICON_VIDEO, kVideoI, NA(kVideoI) },
    { "Game", ICON_GAME, kGame, NA(kGame) }, { "PS1", ICON_DISC, kTabDummy, 1 }, { "PS2", ICON_DVD, kTabDummy, 1 },
    { "Apps", ICON_APPS, kTabDummy, 1 }, { "Network", ICON_NETWORK, kNet, NA(kNet) } };
#define NCATS NA(kCats)
/* ---------- abas dinamicas (PS1/Ember e PS2/Neutrino): linha 0 = configuracoes (ou aviso), depois um item por jogo ---------- */
typedef struct Tab {
    const char *backend, *settingsLabel, *notFoundSub, *emptyLabel, *emptySub, *unavailable;
    int (*found)(void); void (*scan)(void); const char *(*where)(void), *(*info)(void);
    int (*count)(void); const char *(*name)(int), *(*tags)(int), *(*check)(int);
    int (*launch)(int, BootReq *, const char **);
    void (*pageOpen)(int); int (*pageRows)(int); const char *(*rowLabel)(int, int), *(*rowValue)(int, int);
    int (*rowIcon)(int, int), (*rowCycle)(int, int);
    int gameIcon, scanned;
    int hasSettings;           /* 1: linha 0 = configuracoes e jogos a partir da 1; 0: so itens (Apps) */
} Tab;
static Tab kTabPs1 = { "Ember", "Ember Settings", "Put Ember/ember.elf on USB or a memory card  (press X to search)", "No games found", "One folder per game inside Ember/games/",
    "Not available: unknown start location", Ps1Found, Ps1Scan, Ps1Where, Ps1Info, Ps1GameCount, Ps1GameName, Ps1GameTags, Ps1Check, Ps1Launch,
    Ps1PageOpen, Ps1PageRows, Ps1RowLabel, Ps1RowValue, Ps1RowIcon, Ps1RowCycle, ICON_DISC, 0, 1 };
static Tab kTabPs2 = { "Neutrino", "Neutrino Settings", "Put neutrino/neutrino.elf (with modules/ and config/) on USB, MX4SIO, HDD or Memory Card 1  (press X to search)", "No games found",
    "Put .iso files in DVD/ or CD/ on USB, MX4SIO or the HDD", "No .bin files in VMC/", Ps2Found, Ps2Scan, Ps2Where, Ps2Info, Ps2GameCount, Ps2GameName, Ps2GameTags, Ps2Check, Ps2Launch,
    Ps2PageOpen, Ps2PageRows, Ps2RowLabel, Ps2RowValue, Ps2RowIcon, Ps2RowCycle, ICON_DVD, 0, 1 };
static Tab kTabApps = { "APPS folder", "", "Create an APPS folder on the USB drive root and put .elf files in it  (press X to search)", "No apps found", "Put .elf files in APPS/",
    "", AppsFound, AppsScan, AppsWhere, AppsInfo, AppsCount, AppsName, AppsTags, AppsCheck, AppsLaunch,
    NULL, NULL, NULL, NULL, NULL, NULL, ICON_FILE, 0, 0 };
static Tab *sPageTab;      /* aba dona da pagina de opcoes aberta */
static Tab *TabOf(int c) { return c == CAT_PS1 ? &kTabPs1 : c == CAT_PS2 ? &kTabPs2 : c == CAT_APPS ? &kTabApps : NULL; }
static int TabRows(const Tab *t) { return t->found() ? t->hasSettings + (t->count() ? t->count() : 1) : 1; }
static int CatCount(int c) { Tab *t = TabOf(c); return t ? TabRows(t) : kCats[c].n; }
static void OnCatEnter(void)
{
    if (sCat == 4) RefreshDevices();
    Tab *t = TabOf(sCat);
    if (t && !t->scanned) { t->scan(); t->scanned = 1; }
}
static void DoEnable(void)
{
    const char *e = NULL; int ok;
    if (sBusyDev == -1) ok = HddStart(&e);
    else ok = DevEnable(sBusyDev, &e);
    int slot = sBusyDev == DEV_MX4 ? 0 : 1;
    sDevErr[slot] = ok ? NULL : (e ? e : "Failed to start");
    if (ok)
    {
        for (int c = 0; c < (int)NCATS; c++) { Tab *t = TabOf(c); if (t) t->scanned = 0; }    /* as abas passam a procurar tambem neste dispositivo */
        { Tab *t = TabOf(sCat); if (t) { t->scan(); t->scanned = 1; } }
        if (sBusyOpen) OpenBrowser(sBusyDev);
        else Toast(sBusyDev == DEV_MX4 ? "MX4SIO ready" : "Internal HDD ready");
    }
    else Toast(sDevErr[slot]);
    AudioPlaySfx(ok ? SFX_SELECT : SFX_ERROR);
}
static void StartEnable(int dev, int open)
{
    sBusyDev = dev; sBusyOpen = open; sBusy = 3;
    snprintf(sBusyMsg, sizeof sBusyMsg, "%s", dev == DEV_MX4 ? "Starting MX4SIO" : "Starting the internal HDD (this can take a few seconds)");
}
static void OpenPage(Tab *t, int game) { sPageTab = t; sPsGame = game; t->pageOpen(game); sPsSel = 0; sPsPos = 0; sUi = UI_TABSET; }
static int TabActivate(Tab *t)
{
    int row = sItem[sCat];
    if (!t->found() || (t->hasSettings && row == 0))
    {
        if (!t->found())
        {
            char m[64]; t->scan();
            snprintf(m, sizeof m, "%s %s", t->backend, t->found() ? "found" : "not found");
            Toast(m); return !t->found();
        }
        OpenPage(t, -1);
        return 0;
    }
    if (!t->count()) return 1;
    int g = row - t->hasSettings;
    const char *msg = t->check(g), *err = "Cannot start";
    if (msg) { Toast(msg); return 1; }
    if (t->launch(g, &sReq, &err)) { Toast(err); return 1; }
    snprintf(sBootName, sizeof sBootName, "%.40s", t->name(g));
    sBootPend = 4;
    return 0;
}

void XmbInit(void)
{
    RefreshDevices();
    for (int i = 0; i < 10; i++) sItemPos[i] = 0;
}

/* ---------- atualizacao ---------- */
static void Revert(void)
{
    sPend.active = 0;
    ApplyVideo(sPend.prevMode, sPend.prevAsp, 0);
    Toast("Video mode restored");
}

static void BrowserUp(void)
{
    char *s = strrchr(br.path, '/');
    if (s) { *s = 0; BrowserLoad(); }
    else if (br.path[0]) { br.path[0] = 0; BrowserLoad(); }
    else if (br.dev == DEV_APA && !br.apaPick) { br.apaPick = 1; BrowserLoad(); }       /* volta para a lista de particoes */
    else { BackToMenu(); }
}

void XmbUpdate(unsigned in)
{
    sFrame++; sT += gPal ? 0.02f : 0.01667f;
    if (SaveTakeError() < 0) { Toast("Could not save the settings file"); AudioPlaySfx(SFX_ERROR); }
    if (sToastT > 0) sToastT--;
    if (sBootPend > 1) sBootPend--;     /* dois quadros mostrando "Starting..." antes de bloquear no boot */
    sCatPos += (sCat - sCatPos) * 0.2f;
    for (int i = 0; i < 10; i++) sItemPos[i] += (sItem[i] - sItemPos[i]) * 0.22f;
    br.pos += (br.sel - br.pos) * 0.22f;
    sPsPos += (sPsSel - sPsPos) * 0.22f;
    if (sDepth > 0) sLv[sDepth].pos += (sLv[sDepth].sel - sLv[sDepth].pos) * 0.22f;
    if (sFrame % 240 == 0) UsbPoll();   /* detecta pen-drive espetado/removido */

    if (sBusy) { if (sBusy > 1) sBusy--; else { sBusy = 0; DoEnable(); } return; }      /* carregando drivers */
    if (sBootPend) return;               /* iniciando um ELF: ignora botoes */
    if (sPend.active)                   /* pergunta de confirmacao do modo de video (a tela pode nao exibir) */
    {
        if (in & IN_CROSS) { sPend.active = 0; AudioPlaySfx(SFX_SELECT); }
        else if ((in & IN_CIRCLE) || --sPend.frames <= 0) Revert();
        return;
    }
    if (sUi == UI_INFO) { if (in & (IN_CIRCLE | IN_CROSS)) { BackToMenu(); AudioPlaySfx(SFX_BACK); } return; }
    if (sUi == UI_SUB)
    {
        Level *L = &sLv[sDepth];
        if ((in & IN_UP) && L->sel > 0) { L->sel--; AudioPlaySfx(SFX_TICK); }
        if ((in & IN_DOWN) && L->sel < L->n - 1) { L->sel++; AudioPlaySfx(SFX_TICK); }
        if (in & IN_CROSS)
        {
            const Item *it = &L->items[L->sel];
            if (it->nkids) { PushSub(it); AudioPlaySfx(SFX_SELECT); }
            else AudioPlaySfx(it->act() ? SFX_ERROR : SFX_SELECT);
        }
        if (in & IN_CIRCLE) { sDepth--; if (sDepth == 0) sUi = UI_MENU; AudioPlaySfx(SFX_BACK); }
        return;
    }
    if (sUi == UI_TABSET)
    {
        int n = sPageTab->pageRows(sPsGame);
        if ((in & IN_UP) && sPsSel > 0) { sPsSel--; AudioPlaySfx(SFX_TICK); }
        if ((in & IN_DOWN) && sPsSel < n - 1) { sPsSel++; AudioPlaySfx(SFX_TICK); }
        if (in & IN_CROSS)
        {
            int r = sPageTab->rowCycle(sPsGame, sPsSel);
            if (r == 0) AudioPlaySfx(SFX_SELECT);
            else { Toast(r > 0 ? sPageTab->unavailable : "Cannot write the settings file"); AudioPlaySfx(SFX_ERROR); }
        }
        if (in & IN_CIRCLE) { BackToMenu(); AudioPlaySfx(SFX_BACK); }
        return;
    }
    if (sUi == UI_BROWSER)
    {
        if ((in & IN_UP) && br.sel > 0) { br.sel--; AudioPlaySfx(SFX_TICK); }
        if ((in & IN_DOWN) && br.sel < br.n - 1) { br.sel++; AudioPlaySfx(SFX_TICK); }
        if ((in & IN_CROSS) && br.n > 0)
        {
            DirEnt *e = &br.ent[br.sel];
            if (br.dev == DEV_APA && br.apaPick)       /* escolheu uma particao: monta como pfs0: */
            {
                if (ApaMount(e->name) == 0) { br.apaPick = 0; br.path[0] = 0; BrowserLoad(); AudioPlaySfx(SFX_SELECT); }
                else { Toast("Cannot mount this partition (not PFS?)"); AudioPlaySfx(SFX_ERROR); }
            }
            else if (e->isdir && strlen(br.path) + strlen(e->name) + 2 < sizeof br.path)
            {
                if (br.path[0]) strcat(br.path, "/");
                strcat(br.path, e->name);
                BrowserLoad(); AudioPlaySfx(SFX_SELECT);
            }
            else if (!e->isdir && IsElf(e->name))
            {
                static char sBootRel[200];
                snprintf(sBootRel, sizeof sBootRel, "%s%s%s", br.path, br.path[0] ? "/" : "", e->name);
                snprintf(sBootName, sizeof sBootName, "%s", e->name);
                memset(&sReq, 0, sizeof sReq); sReq.dev = br.dev; snprintf(sReq.rel, sizeof sReq.rel, "%s", sBootRel); sBootPend = 4; AudioPlaySfx(SFX_SELECT);
            }
            else AudioPlaySfx(SFX_ERROR);
        }
        if (in & IN_CIRCLE) { BrowserUp(); AudioPlaySfx(SFX_BACK); }
        return;
    }
    if ((in & IN_LEFT) && sCat > 0) { sCat--; AudioPlaySfx(SFX_MOVE); }
    if ((in & IN_RIGHT) && sCat < (int)NCATS - 1) { sCat++; AudioPlaySfx(SFX_MOVE); OnCatEnter(); }
    if ((in & IN_LEFT) && sCat > 0) OnCatEnter();
    if ((in & IN_UP) && sItem[sCat] > 0) { sItem[sCat]--; AudioPlaySfx(SFX_TICK); }
    if ((in & IN_DOWN) && sItem[sCat] < CatCount(sCat) - 1) { sItem[sCat]++; AudioPlaySfx(SFX_TICK); }
    Tab *tab = TabOf(sCat);
    if ((in & IN_TRIANGLE) && tab && tab->hasSettings && tab->found() && tab->count() && sItem[sCat] >= 1)   /* opcoes do jogo */
    {
        OpenPage(tab, sItem[sCat] - 1); AudioPlaySfx(SFX_SELECT);
    }
    if ((in & IN_CROSS) && tab) AudioPlaySfx(TabActivate(tab) ? SFX_ERROR : SFX_SELECT);
    else if (in & IN_CROSS)
    {
        const Item *it = &kCats[sCat].items[sItem[sCat]];
        if (it->nkids) { PushSub(it); AudioPlaySfx(SFX_SELECT); }
        else AudioPlaySfx(it->act() ? SFX_ERROR : SFX_SELECT);
    }
}

/* ---------- desenho ---------- */
static float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
#define WHITE(a) RGBA(255, 255, 255, (int)(a))

/* fundo = o mesmo da introducao: preto com a fita prateada (nos outros temas, gradiente e fita coloridos) */
static void DrawBackground(void)
{
    const uint8_t *t = kThemes[sTheme].top, *b = kThemes[sTheme].bot, *w = kThemes[sTheme].wave;
    if (t[0] | t[1] | t[2] | b[0] | b[1] | b[2])
        GfxRectV(0, 0, gCanvasW, gCanvasH, RGBA(t[0], t[1], t[2], 255), RGBA(b[0], b[1], b[2], 255));
    IntroRibbon(sT + 3.9f, 1.f, w[0], w[1], w[2]);    /* o tempo continua de onde a introducao parou */
}

static void DrawIconGlow(int icon, float x, float y, float size, float k)
{
    VideoSetAdditive(1);
    GfxIcon(icon, x, y, size * 1.25f, RGBA(120, 160, 255, (int)(40 * k)));
    VideoSetAdditive(0);
}

static void DrawEntryRow(int icon, const char *label, const char *sub, float x, float y, float w, float fade)
{
    float a = (0.45f + 0.55f * w) * fade;
    float sz = 50.f + 12.f * w;
    if (w > 0.5f) DrawIconGlow(icon, x, y, sz, (w - 0.5f) * 2.f * fade);
    GfxIcon(icon, x, y, sz, WHITE(255 * a));
    float s = 2.9f + 0.5f * w;
    GfxText(label, x + 52.f, y - 4.f * s - (sub ? 6.f : 0.f), s, WHITE(255 * a), AL_LEFT);
    if (sub) GfxText(sub, x + 52.f, y + 6.f, 2.3f, RGBA(176, 190, 215, (int)(220 * a)), AL_LEFT);
}

static void DrawList(float selX, int n, float pos, const char *(*label)(int), const char *(*sub)(int), int (*icon)(int))
{
    const float base = 400.f, step = 84.f;
    for (int j = 0; j < n; j++)
    {
        float d = j - pos, y = base + d * step + (d > 0.001f ? 14.f : d < -0.001f ? -14.f : 0.f);
        float fade = Clamp01((y - 335.f) / 40.f) * Clamp01((690.f - y) / 40.f);
        if (fade <= 0.01f) continue;
        float w = Clamp01(1.f - fabsf(d));
        DrawEntryRow(icon(j), label(j), sub ? sub(j) : NULL, selX, y, w, fade);
    }
}

/* adaptadores para DrawList */
static int sDrawCat;
static const char *MenuLabel(int j) { return kCats[sDrawCat].items[j].label; }
static const char *MenuSub(int j) { return kCats[sDrawCat].items[j].sub(); }
static int MenuIcon(int j) { return kCats[sDrawCat].items[j].icon; }
static const char *Trunc(const char *s, int maxc);
static const char *BrLabel(int j) { return Trunc(br.ent[j].name, 30); }
static const char *BrSub(int j)
{
    static char b[40];
    if (br.ent[j].isdir) return "Folder";
    if (IsElf(br.ent[j].name)) return "ELF  -  press X to start";
    unsigned s = br.ent[j].size;
    if (s >= 1048576) snprintf(b, sizeof b, "%u.%u MB", s >> 20, ((s & 1048575) * 10) >> 20);
    else if (s >= 1024) snprintf(b, sizeof b, "%u KB", s >> 10);
    else snprintf(b, sizeof b, "%u bytes", s);
    return b;
}
static int BrIcon(int j) { return br.ent[j].isdir ? ICON_FOLDER : ICON_FILE; }

static const char *Trunc(const char *s, int maxc)      /* nomes de pasta compridos nao podem sair da tela */
{
    static char b[4][64]; static int k;
    char *o = b[k++ & 3];
    if ((int)strlen(s) <= maxc) { snprintf(o, 64, "%s", s); return o; }
    snprintf(o, 64, "%.*s...", maxc - 3, s);
    return o;
}
static Tab *sDrawTab;      /* aba sendo desenhada (adaptadores do DrawList) */
static const char *PsLabel(int j)
{
    Tab *t = sDrawTab; int g = j - t->hasSettings;
    if (!t->found()) return "Not found";
    if (g < 0) return t->settingsLabel;
    return t->count() ? Trunc(t->name(g), 30) : t->emptyLabel;
}
static const char *PsSub(int j)
{
    Tab *t = sDrawTab; int g = j - t->hasSettings;
    if (!t->found()) return t->notFoundSub;
    if (g < 0) return t->info();
    return t->count() ? t->tags(g) : t->emptySub;
}
static int PsIcon(int j)
{
    Tab *t = sDrawTab; int g = j - t->hasSettings;
    if (!t->found()) return ICON_INFO;
    if (g < 0) return ICON_SETTINGS;
    return t->count() ? t->gameIcon : ICON_FOLDER;
}
static const char *SbLabel(int j) { return sLv[sDepth].items[j].label; }
static const char *SbSub(int j) { const Item *it = &sLv[sDepth].items[j]; const char *s = it->sub ? it->sub() : NULL; return s && s[0] ? s : NULL; }
static int SbIcon(int j) { return sLv[sDepth].items[j].icon; }
static const char *PgLabel(int j) { return sPageTab->rowLabel(sPsGame, j); }
static const char *PgSub(int j) { return sPageTab->rowValue(sPsGame, j); }
static int PgIcon(int j) { return sPageTab->rowIcon(sPsGame, j); }

static void DrawHints(void)
{
    float y = gCanvasH - 38.f;
    GfxIcon(ICON_CROSS, 62, y, 34, WHITE(230));  GfxText(sUi == UI_TABSET ? "Change" : (sUi == UI_MENU || sUi == UI_SUB) ? "Enter" : "Open", 86, y - 11, 2.8f, WHITE(220), AL_LEFT);
    GfxIcon(ICON_CIRCLE, 190, y, 34, WHITE(230)); GfxText("Back", 214, y - 11, 2.8f, WHITE(220), AL_LEFT);
    if (sUi == UI_MENU && TabOf(sCat) && TabOf(sCat)->hasSettings && TabOf(sCat)->found() && TabOf(sCat)->count() && sItem[sCat] >= 1)
    { GfxIcon(ICON_TRIANGLE, 310, y, 34, WHITE(230)); GfxText("Game options", 334, y - 11, 2.8f, WHITE(220), AL_LEFT); }
    GfxIcon(ICON_USB, gCanvasW - 100, y, 34, WHITE(UsbReady() ? 230 : 70));
    GfxIcon(ICON_MEMCARD, gCanvasW - 52, y, 34, WHITE((sMcState[0] == 1 || sMcState[1] == 1) ? 230 : 70));
}

static void DrawInfo(void)
{
    float cw = gCanvasW, x = cw * 0.5f - 330.f;
    GfxRect(x - 20, 140, 700, 520, RGBA(0, 0, 0, 150));
    GfxText("System Information", x, 175, 3.6f, WHITE(255), AL_LEFT);
    char b[96]; float y = 235;
    snprintf(b, sizeof b, "%s", VERSION_STR); GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    snprintf(b, sizeof b, "Video: %s  %s  (%s)", VideoName(), gAspect == AR_16_9 ? "16:9" : "4:3", gPal ? "PAL console" : "NTSC console");
    GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    snprintf(b, sizeof b, "Screen: %dx%d%s", (int)gGs->Width, (int)gGs->Height * (gVidMode == VM_1080I ? 2 : 1), gVidMode == VM_480I ? " (interlaced)" : gVidMode == VM_1080I ? " (interlaced)" : "");
    GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    snprintf(b, sizeof b, "%s", StorageStatus()); GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    for (int p = 0; p < 2; p++)
    {
        snprintf(b, sizeof b, "Memory card %d: %s", p + 1, sMcState[p] == 1 ? "OK" : sMcState[p] == 2 ? "not formatted" : "none");
        GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    }
    snprintf(b, sizeof b, "Audio: %s", AudioOk() ? "OK (generated at boot)" : "unavailable");
    GfxText(b, x, y, 2.8f, WHITE(230), AL_LEFT); y += 46;
    snprintf(b, sizeof b, "Boot ms: iop+video %u  icons %u  usb %u", gBootMs[0], gBootMs[1], gBootMs[2]);
    GfxText(b, x, y, 2.3f, RGBA(176, 190, 215, 230), AL_LEFT); y += 32;
    snprintf(b, sizeof b, "audio %u  music %u  devices %u  total %u", gBootMs[3], gBootMs[4], gBootMs[5], gBootMs[6]);
    GfxText(b, x, y, 2.3f, RGBA(176, 190, 215, 230), AL_LEFT);
}

void XmbDrawEx(float ui)
{
    float cw = gCanvasW, selX = cw > 1000.f ? 300.f : 215.f;
    DrawBackground();
    GfxSetAlpha(ui);      /* esmaece so a interface (o fundo fica) */

    GfxText(VERSION_STR, 40, 34, 2.3f, RGBA(255, 255, 255, 140), AL_LEFT);
    if (SaveBusy()) GfxText("Saving...", cw - 40, 34, 2.3f, RGBA(255, 255, 255, 150), AL_RIGHT);

    /* categorias */
    for (int i = 0; i < (int)NCATS; i++)
    {
        float d = i - sCatPos, x = selX + d * 150.f;
        if (x < -80.f || x > cw + 80.f) continue;
        float w = Clamp01(1.f - fabsf(d)), sz = 62.f + 38.f * w;
        if (w > 0.4f) DrawIconGlow(kCats[i].icon, x, 235.f, sz, w);
        GfxIcon(kCats[i].icon, x, 235.f, sz, WHITE(120 + 135 * w));
        if (w > 0.2f) GfxText(kCats[i].label, x, 296.f, 3.1f, WHITE(255 * w), AL_CENTER);
    }

    /* itens da categoria ou navegador */
    if (sUi == UI_BROWSER)
    {
        char h[200];
        if (br.dev == DEV_APA) snprintf(h, sizeof h, "%s  -  %s  /%s", DevLabel(br.dev), br.apaPick ? "choose a partition" : ApaCurrent(), br.path);
        else snprintf(h, sizeof h, "%s  /%s", DevLabel(br.dev), br.path);
        GfxText(h, selX - 28.f, 335.f, 2.4f, RGBA(176, 190, 215, 230), AL_LEFT);
        if (br.n == 0) GfxText(br.err ? "Cannot read this location" : "(empty)", selX + 24.f, 410.f, 2.9f, WHITE(200), AL_LEFT);
        else DrawList(selX, br.n, br.pos, BrLabel, BrSub, BrIcon);
    }
    else if (sUi == UI_SUB)
    {
        char h[200]; snprintf(h, sizeof h, "%s", kCats[sCat].label);
        for (int d = 1; d <= sDepth; d++) { strncat(h, "   >   ", sizeof h - strlen(h) - 1); strncat(h, sLv[d].title, sizeof h - strlen(h) - 1); }
        GfxText(h, selX - 28.f, 335.f, 2.4f, RGBA(176, 190, 215, 230), AL_LEFT);
        DrawList(selX, sLv[sDepth].n, sLv[sDepth].pos, SbLabel, SbSub, SbIcon);
    }
    else if (sUi == UI_TABSET)
    {
        char h[160];
        if (sPsGame < 0) snprintf(h, sizeof h, "%s  -  %s", sPageTab->settingsLabel, sPageTab->where());
        else snprintf(h, sizeof h, "%s  -  game options", Trunc(sPageTab->name(sPsGame), 30));
        GfxText(h, selX - 28.f, 335.f, 2.4f, RGBA(176, 190, 215, 230), AL_LEFT);
        DrawList(selX, sPageTab->pageRows(sPsGame), sPsPos, PgLabel, PgSub, PgIcon);
    }
    else if (TabOf(sCat)) { sDrawTab = TabOf(sCat); DrawList(selX, TabRows(sDrawTab), sItemPos[sCat], PsLabel, PsSub, PsIcon); }
    else
    {
        sDrawCat = sCat;
        DrawList(selX, kCats[sCat].n, sItemPos[sCat], MenuLabel, MenuSub, MenuIcon);
    }
    DrawHints();
    if (sUi == UI_INFO) DrawInfo();
    if (sToastT > 0)
    {
        float a = Clamp01(sToastT / 30.f), w = GfxTextW(sToast, 3.f) + 60.f;
        GfxRect(cw * 0.5f - w * 0.5f, 600, w, 44, RGBA(0, 0, 0, (int)(170 * a)));
        GfxText(sToast, cw * 0.5f, 611, 3.f, WHITE(255 * a), AL_CENTER);
    }
    if (sBusy)
    {
        GfxRect(0, 0, cw, gCanvasH, RGBA(0, 0, 0, 190));
        GfxText(sBusyMsg, cw * 0.5f, 340, 3.2f, WHITE(255), AL_CENTER);
        GfxText("Please wait...", cw * 0.5f, 400, 2.6f, WHITE(190), AL_CENTER);
    }
    if (sBootPend)
    {
        char b[80];
        GfxRect(0, 0, cw, gCanvasH, RGBA(0, 0, 0, 190));
        snprintf(b, sizeof b, "Starting %s...", sBootName);
        GfxText(b, cw * 0.5f, 340, 3.6f, WHITE(255), AL_CENTER);
    }
    if (sPend.active)
    {
        char b[64];
        GfxRect(0, 0, cw, gCanvasH, RGBA(0, 0, 0, 170));
        GfxText("Keep this video mode?", cw * 0.5f, 270, 4.f, WHITE(255), AL_CENTER);
        snprintf(b, sizeof b, "Press X to keep it. Reverting in %d s", sPend.frames / 60 + 1);
        GfxText(b, cw * 0.5f, 340, 3.f, WHITE(230), AL_CENTER);
        GfxText("(If you see nothing, wait: the previous mode returns by itself)", cw * 0.5f, 390, 2.2f, WHITE(170), AL_CENTER);
    }
    GfxSetAlpha(1.f);
}

void XmbDraw(void) { XmbDrawEx(1.f); }
