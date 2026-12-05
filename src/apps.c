#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "apps.h"
#include "storage.h"
#include "boot.h"

typedef struct { char rel[140]; char name[96]; unsigned size; int dev; } App;
static App sA[APPS_MAX];
static int sN, sFound;
static char sInfo[64];
static DirEnt sList[96], sSub[48];

int AppsFound(void) { return sFound; }
const char *AppsWhere(void) { return "APPS/"; }
const char *AppsInfo(void) { return sInfo; }
int AppsCount(void) { return sN; }
const char *AppsName(int i) { return sA[i].name; }
const char *AppsCheck(int i) { (void)i; return NULL; }

static int IsElf(const char *n)
{
    size_t l = strlen(n);
    return l > 4 && !strcasecmp(n + l - 4, ".elf");
}

static void Add(int dev, const char *rel, const char *name, unsigned size)
{
    if (sN >= APPS_MAX) return;
    snprintf(sA[sN].rel, sizeof sA[sN].rel, "%s", rel);
    snprintf(sA[sN].name, sizeof sA[sN].name, "%s", name);
    size_t l = strlen(sA[sN].name);
    if (l > 4 && !strcasecmp(sA[sN].name + l - 4, ".elf")) sA[sN].name[l - 4] = 0;
    sA[sN].size = size; sA[sN].dev = dev; sN++;
}

const char *AppsTags(int i)
{
    static char t[200];
    unsigned s = sA[i].size;
    if (s >= 1048576) snprintf(t, sizeof t, "%s: %s  -  %u.%u MB", DevLabel(sA[i].dev), sA[i].rel, s >> 20, ((s & 1048575) * 10) >> 20);
    else snprintf(t, sizeof t, "%s: %s  -  %u KB", DevLabel(sA[i].dev), sA[i].rel, s >> 10);
    return t;
}

static void ScanDev(int dev)
{
    int n = FsList(dev, "APPS", sList, 96);
    if (n < 0) return;                          /* sem a pasta APPS/ neste dispositivo */
    sFound = 1;
    for (int i = 0; i < n; i++)                 /* .elf direto em APPS/ */
        if (!sList[i].isdir && IsElf(sList[i].name))
        { char rel[140]; snprintf(rel, sizeof rel, "APPS/%s", sList[i].name); Add(dev, rel, sList[i].name, sList[i].size); }
    for (int i = 0; i < n; i++)                 /* um nivel de subpastas: APPS/Pasta/arquivo.elf */
        if (sList[i].isdir)
        {
            char dir[120]; snprintf(dir, sizeof dir, "APPS/%s", sList[i].name);
            int m = FsList(dev, dir, sSub, 48);
            for (int k = 0; k < m; k++)
                if (!sSub[k].isdir && IsElf(sSub[k].name))
                {
                    char rel[140], nm[96], base[96];
                    snprintf(rel, sizeof rel, "%s/%s", dir, sSub[k].name);
                    snprintf(base, sizeof base, "%s", sSub[k].name);
                    size_t l = strlen(base); if (l > 4) base[l - 4] = 0;
                    if (!strcasecmp(base, sList[i].name)) snprintf(nm, sizeof nm, "%s", sList[i].name);      /* arquivo com o nome da pasta: so a pasta */
                    else snprintf(nm, sizeof nm, "%.40s / %s", sList[i].name, sSub[k].name);
                    Add(dev, rel, nm, sSub[k].size);
                }
        }
}

/* procura em APPS/ do USB, MX4SIO, HD exFAT e HD APA (particao __common), os que estiverem prontos */
void AppsScan(void)
{
    sFound = 0; sN = 0; sInfo[0] = 0;
    UsbPoll();
    if (UsbReady()) ScanDev(DEV_USB);
    if (DevReady(DEV_MX4)) ScanDev(DEV_MX4);
    if (DevReady(DEV_ATA)) ScanDev(DEV_ATA);
    if (DevReady(DEV_APA) && ApaMount("__common") == 0) ScanDev(DEV_APA);
    snprintf(sInfo, sizeof sInfo, "APPS/  -  %d app%s", sN, sN == 1 ? "" : "s");
}

int AppsLaunch(int i, BootReq *r, const char **err)
{
    if (!sFound || i < 0 || i >= sN) return -1;
    (void)err;
    if (sA[i].dev == DEV_APA && ApaMount("__common") != 0) return -1;
    memset(r, 0, sizeof *r);
    r->dev = sA[i].dev; r->keepIop = 0;         /* ELF comum: IOP reiniciado pelo loader */
    snprintf(r->rel, sizeof r->rel, "%s", sA[i].rel);
    return 0;
}
