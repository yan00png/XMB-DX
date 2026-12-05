#define NEWLIB_PORT_AWARE
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <fileXio_rpc.h>
#include <sbv_patches.h>
#include <iopcontrol.h>
#include <fcntl.h>
#include <libmc.h>
#include <fileio.h>
#include "storage.h"

#define IRX(n) extern unsigned char n##_irx[]; extern unsigned int size_##n##_irx;
IRX(iomanX) IRX(fileXio) IRX(usbd) IRX(bdm) IRX(bdmfs_fatfs) IRX(usbmass_bd)
IRX(mx4sio_bd) IRX(ata_bd) IRX(ps2dev9) IRX(ps2hdd_bdm) IRX(ps2fs)
IRX(sio2man) IRX(mcman) IRX(mcserv) IRX(padman)       /* open-source do ps2sdk (master): sio2man, mcman (XMCMAN), mcserv (XMCSERV), padman (XPADMAN) */

static char sStatus[48] = "USB: not started";
static char sDevBuf[12] = "mass0:";
static const char *sDev = sDevBuf;
static int sReady, sUp;
static int sMcInit, sMcOk, sModMcMan = -1, sModMcServ = -1, sModSio2 = -1, sModPad = -1;
static int sOwner[10];                 /* dono de cada unidade massN: (DEV_*); 0 = USB/desconhecido */
static int sMx4Unit = -1, sAtaUnit = -1, sMx4Loaded, sHddLoaded, sApaOk;
static char sRoot[2][12];              /* raizes do MX4SIO e do HDD exFAT: "mass1:" ... */
static char sApaPart[48];              /* particao APA montada como pfs0: */
static unsigned Cnt(void) { unsigned c; __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }   /* contador da CPU: 294,912 MHz */
static void SleepMs(unsigned ms)       /* espera ativa (ms <= 1000) */
{
    unsigned long long cyc = (unsigned long long)ms * 294912ULL; unsigned t0 = Cnt();
    while ((unsigned long long)(unsigned)(Cnt() - t0) < cyc) {}
}

const char *StorageStatus(void) { return sStatus; }
int UsbReady(void) { return sReady; }
const char *UsbDev(void) { return sDev; }

/* Reinicia o IOP (descarta drivers de uLaunchELF/OPL/FMCB) para usar so os modulos embutidos.
 * Nao reinicia quando o ELF vem de CD/DVD ou de host: (PCSX2/ps2link). */
void StorageResetIop(const char *argv0)
{
    if (argv0 && (!strncmp(argv0, "cdrom", 5) || !strncmp(argv0, "host", 4))) return;
    SifInitRpc(0);
    while (!SifIopReset("", 0)) {}
    while (!SifIopSync()) {}
    SifInitRpc(0);
}

/* Primeira coisa depois do reset do IOP (mesma ordem do wLaunchELF_R3Z): SIO2MAN -> MCMAN -> MCSERV -> PADMAN, todos open-source do
 * ps2sdk. O MX4SIO (mx4sio_bd) precisa desse SIO2MAN, e o controle/memory card passam a usar o protocolo X (libpadx, MC_TYPE_XMC). */
int StorageCoreInit(void)
{
    int ret = 0;
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    sModSio2 = SifExecModuleBuffer(sio2man_irx, size_sio2man_irx, 0, NULL, &ret);
    if (sModSio2 < 0) sModSio2 = SifLoadModule("rom0:XSIO2MAN", 0, NULL);        /* fallback: ROM */
    sModMcMan = SifExecModuleBuffer(mcman_irx, size_mcman_irx, 0, NULL, &ret);
    if (sModMcMan < 0)                                                           /* o mcman importa a secrman da ROM */
    {
        if (SifLoadModule("rom0:XSECRMAN", 0, NULL) < 0) SifLoadModule("rom0:SECRMAN", 0, NULL);
        sModMcMan = SifExecModuleBuffer(mcman_irx, size_mcman_irx, 0, NULL, &ret);
    }
    sModMcServ = SifExecModuleBuffer(mcserv_irx, size_mcserv_irx, 0, NULL, &ret);
    sModPad = SifExecModuleBuffer(padman_irx, size_padman_irx, 0, NULL, &ret);
    if (sModPad < 0) sModPad = SifLoadModule("rom0:XPADMAN", 0, NULL);
    return sModSio2 >= 0 && sModPad >= 0;
}

/* Ao lancar um ELF sem reiniciar o IOP (Ember/Neutrino): tira nossos modulos de controle/memory card para ele carregar os dele.
 * O SIO2MAN so sai se o MX4SIO nao estiver em uso (o mx4sio_bd depende dele); keepMc mantem tudo (ELF dentro do memory card). */
void StorageCoreUnload(int keepMc)
{
    int ret = 0;
    if (sModPad >= 0) { SifStopModule(sModPad, 0, NULL, &ret); SifUnloadModule(sModPad); sModPad = -1; }
    if (keepMc) return;
    if (sModMcServ >= 0) { SifStopModule(sModMcServ, 0, NULL, &ret); SifUnloadModule(sModMcServ); sModMcServ = -1; }
    if (sModMcMan >= 0) { SifStopModule(sModMcMan, 0, NULL, &ret); SifUnloadModule(sModMcMan); sModMcMan = -1; }
    sMcOk = 0; sMcInit = 1;
    if (sMx4Unit < 0 && sModSio2 >= 0) { SifStopModule(sModSio2, 0, NULL, &ret); SifUnloadModule(sModSio2); sModSio2 = -1; }
}

static int LoadMod(const char *name, void *buf, unsigned int size)
{
    int ret = 0, id = SifExecModuleBuffer(buf, size, 0, NULL, &ret);
    if (id < 0 || ret == 1) { snprintf(sStatus, sizeof sStatus, "USB: %s failed (%d)", name, id < 0 ? id : ret); return 0; }
    return 1;
}

int StorageInit(void)
{
    SifInitRpc(0);
    sbv_patch_enable_lmb();   /* o LOADFILE da BIOS nao carrega modulos de buffer sem este patch */
    if (!LoadMod("iomanX", iomanX_irx, size_iomanX_irx)) return 0;
    if (!LoadMod("fileXio", fileXio_irx, size_fileXio_irx)) return 0;
    if (fileXioInit() < 0) { snprintf(sStatus, sizeof sStatus, "USB: fileXioInit failed"); return 0; }
    if (!LoadMod("usbd", usbd_irx, size_usbd_irx)) return 0;
    if (!LoadMod("bdm", bdm_irx, size_bdm_irx)) return 0;
    if (!LoadMod("fatfs", bdmfs_fatfs_irx, size_bdmfs_fatfs_irx)) return 0;
    if (!LoadMod("usbmass", usbmass_bd_irx, size_usbmass_bd_irx)) return 0;
    sUp = 1;
    snprintf(sStatus, sizeof sStatus, "USB: looking for drive...");
    return 1;
}

static int DeviceUp(const char *dev)
{
    char p[16]; snprintf(p, sizeof p, "%s/", dev);
    int d = fileXioDopen(p);
    if (d < 0) return 0;
    fileXioDclose(d); return 1;
}

static int UsbPoll_i(void)
{
    if (!sUp) return 0;
    if (sReady)   /* ainda la? */
    {
        if (DeviceUp(sDev)) return 1;
        sReady = 0; snprintf(sStatus, sizeof sStatus, "USB: removed");
    }
    for (int u = 0; u < 10; u++)      /* primeira unidade massN: que nao pertence ao MX4SIO nem ao HDD */
    {
        char dev[12]; snprintf(dev, sizeof dev, "mass%d:", u);
        if (!sOwner[u] && DeviceUp(dev)) { snprintf(sDevBuf, sizeof sDevBuf, "%s", dev); sDev = sDevBuf; sReady = 1; snprintf(sStatus, sizeof sStatus, "USB: %s", sDev); return 1; }
    }
    if (!sOwner[0] && DeviceUp("mass:")) { snprintf(sDevBuf, sizeof sDevBuf, "mass:"); sDev = sDevBuf; sReady = 1; snprintf(sStatus, sizeof sStatus, "USB: mass:"); return 1; }
    return 0;
}

static void Sort(DirEnt *e, int n)
{
    for (int i = 1; i < n; i++)
    {
        DirEnt t = e[i]; int j = i - 1;
        while (j >= 0 && (e[j].isdir < t.isdir || (e[j].isdir == t.isdir && strcasecmp(e[j].name, t.name) > 0))) { e[j + 1] = e[j]; j--; }
        e[j + 1] = t;
    }
}

static int ListFx(const char *root, const char *rel, DirEnt *out, int max)
{
    if (!root) return -1;
    char p[200]; snprintf(p, sizeof p, "%s/%s", root, rel);
    int d = fileXioDopen(p);
    if (d < 0) return -1;
    iox_dirent_t de; int n = 0;
    while (n < max && fileXioDread(d, &de) > 0)
    {
        if (!strcmp(de.name, ".") || !strcmp(de.name, "..")) continue;
        snprintf(out[n].name, sizeof out[n].name, "%s", de.name);
        out[n].isdir = FIO_S_ISDIR(de.stat.mode) ? 1 : 0;
        out[n].size = de.stat.size;
        n++;
    }
    fileXioDclose(d);
    Sort(out, n);
    return n;
}
static int UsbList_i(const char *rel, DirEnt *out, int max) { return sReady ? ListFx(sDev, rel, out, max) : -1; }

/* ---- memory card (libmc e assincrona: sincroniza com timeout para nunca travar a interface) ---- */
/* Espera a libmc por no maximo ~1,2 s (tempo real). Se estourar, o memory card e dado como indisponivel e nunca mais
 * consultado: em emuladores sem cartao a RPC pode nunca responder e travava o boot inteiro. */
static int McWait(void)
{
    int cmd, r = -99;
    unsigned t0 = Cnt();
    while (Cnt() - t0 < 354000000u)
    {
        if (mcSync(1, &cmd, &r) != 0) return r;
    }
    sMcOk = 0;
    return -99;
}
static int McUp(void)
{
    if (sMcInit) return sMcOk;
    sMcInit = 1;
    SifInitRpc(0);
    if (sModMcMan < 0) sModMcMan = SifLoadModule("rom0:XMCMAN", 0, NULL);       /* so se os do ps2sdk nao subiram */
    if (sModMcServ < 0) sModMcServ = SifLoadModule("rom0:XMCSERV", 0, NULL);
    sMcOk = (mcInit(MC_TYPE_XMC) >= 0);
    return sMcOk;
}

/* descarrega XMCSERV/XMCMAN do IOP (dependem do SIO2MAN: precisam sair antes dele) */
static void McShutdown_i(void)
{
    int ret = 0;
    if (sModMcServ >= 0) { SifStopModule(sModMcServ, 0, NULL, &ret); SifUnloadModule(sModMcServ); sModMcServ = -1; }
    if (sModMcMan >= 0) { SifStopModule(sModMcMan, 0, NULL, &ret); SifUnloadModule(sModMcMan); sModMcMan = -1; }
    sMcOk = 0; sMcInit = 1;
}

static int McProbe_i(int port, int *freeKb)
{
    int type = 0, freeb = 0, fmt = 0, r = -99;
    if (freeKb) *freeKb = 0;
    if (!McUp() || (port == 1 && sMx4Unit >= 0)) return 0;     /* o MX4SIO usa a SIO2 do slot 2 */
    for (int k = 0; k < 2 && sMcOk; k++) { mcGetInfo(port, 0, &type, &freeb, &fmt); r = McWait(); }   /* a 1a consulta so registra a troca de cartao */
    if (!sMcOk || r < -1 || type != MC_TYPE_PS2) return 0;
    if (!fmt) return 2;
    if (freeKb) *freeKb = freeb;
    return 1;
}

static int McList_i(int port, const char *rel, DirEnt *out, int max)
{
    static sceMcTblGetDir tbl[96] __attribute__((aligned(64)));
    if (!McUp() || !sMcOk || (port == 1 && sMx4Unit >= 0)) return -1;
    if (max > 96) max = 96;
    char p[80]; snprintf(p, sizeof p, "/%s%s*", rel, rel[0] ? "/" : "");
    mcGetDir(port, 0, p, 0, max, tbl);
    int r = McWait();
    if (r < 0) return -1;
    int n = 0;
    for (int i = 0; i < r && n < max; i++)
    {
        const char *nm = (const char *)tbl[i].EntryName;
        if (!strcmp(nm, ".") || !strcmp(nm, "..")) continue;
        snprintf(out[n].name, sizeof out[n].name, "%s", nm);
        out[n].isdir = (tbl[i].AttrFile & MC_ATTR_SUBDIR) ? 1 : 0;
        out[n].size = tbl[i].FileSizeByte;
        n++;
    }
    Sort(out, n);
    return n;
}

/* ---- dispositivos extras: MX4SIO (cartao SD no slot 2) e HD interno (exFAT via BDM/ATA e APA/PFS) ---- */
int DevIsMc(int dev) { return dev == DEV_MC1 || dev == DEV_MC2; }
const char *DevLabel(int dev)
{
    static const char *n[] = { "USB", "Memory Card 1", "Memory Card 2", "MX4SIO", "Internal HDD (exFAT)", "Internal HDD (APA)" };
    return dev >= 0 && dev < DEV_COUNT ? n[dev] : "?";
}
const char *DevRoot(int dev)
{
    switch (dev)
    {
    case DEV_USB: return sReady ? sDev : NULL;
    case DEV_MX4: return sMx4Unit >= 0 ? sRoot[0] : NULL;
    case DEV_ATA: return sAtaUnit >= 0 ? sRoot[1] : NULL;
    case DEV_APA: return sApaPart[0] ? "pfs0:" : NULL;
    default: return NULL;
    }
}
int DevReady(int dev)        /* so olha os estados ja conhecidos (barato: a interface chama isto a cada quadro) */
{
    switch (dev)
    {
    case DEV_USB: return sReady;
    case DEV_MX4: return sMx4Unit >= 0;
    case DEV_ATA: return sAtaUnit >= 0;
    case DEV_APA: return sApaOk;
    default: return 0;
    }
}

static unsigned UnitMask(void)
{
    unsigned m = 0;
    for (int u = 0; u < 10; u++) { char p[12]; snprintf(p, sizeof p, "mass%d:", u); if (DeviceUp(p)) m |= 1u << u; }
    return m;
}
/* acha uma unidade nova (nao existia em 'before') e a atribui ao dispositivo 'dev' */
static int ClaimNewUnit(unsigned before, int dev)
{
    unsigned now = UnitMask() & ~before;
    for (int u = 0; u < 10; u++)
        if ((now & (1u << u)) && !sOwner[u])
        {
            sOwner[u] = dev;
            snprintf(sRoot[dev == DEV_MX4 ? 0 : 1], sizeof sRoot[0], "mass%d:", u);
            if (dev == DEV_MX4) sMx4Unit = u; else sAtaUnit = u;
            if (sReady && !strcmp(sDev, sRoot[dev == DEV_MX4 ? 0 : 1])) sReady = 0;    /* a "USB" era na verdade este dispositivo */
            return 1;
        }
    return 0;
}
static int LoadIrx(void *buf, unsigned size, int arglen, const char *args)
{
    int ret = 0, id = SifExecModuleBuffer(buf, size, arglen, args, &ret);
    return id >= 0 && ret >= 0 ? 1 : 0;
}

static int Mx4Enable(const char **err)
{
    static unsigned before;
    if (sMx4Unit >= 0) return 1;
    if (!sUp) { *err = "USB/BDM drivers are not running"; return 0; }
    UsbPoll();
    if (!sMx4Loaded)
    {
        before = UnitMask();
        if (!LoadIrx(mx4sio_bd_irx, size_mx4sio_bd_irx, 0, NULL)) { *err = "MX4SIO driver failed to load"; return 0; }
        sMx4Loaded = 1;
    }
    for (int i = 0; i < 30; i++)             /* o cartao SD e detectado de forma assincrona (ate ~3 s) */
    {
        if (ClaimNewUnit(before, DEV_MX4)) return 1;
        SleepMs(100);
    }
    *err = "No SD card found in the MX4SIO adapter";
    return 0;
}

/* HD interno, na ordem do wLaunchELF_R3Z / nhddl: BDM -> BDMFS -> DEV9 -> ATA_BD -> pausa -> PS2HDD(bdm) -> PS2FS */
static int HddEnable(const char **err)
{
    static unsigned before;
    static const char hddarg[] = "-o\\0" "4\\0" "-n\\0" "20";
    static const char pfsarg[] = "-m\\0" "4\\0" "-o\\0" "10\\0" "-n\\0" "40";
    if (!sUp) { *err = "USB/BDM drivers are not running"; return 0; }
    if (!sHddLoaded)
    {
        UsbPoll();
        before = UnitMask();
        int ret = 0, id = SifExecModuleBuffer(ps2dev9_irx, size_ps2dev9_irx, 0, NULL, &ret);
        if (id < 0 || ret != 0) { *err = "No internal HDD interface (DEV9) found"; return 0; }   /* DEV9 so fica residente se houver o adaptador */
        if (!LoadIrx(ata_bd_irx, size_ata_bd_irx, 0, NULL)) { *err = "ATA driver failed to load"; return 0; }
        SleepMs(1000);
        LoadIrx(ps2hdd_bdm_irx, size_ps2hdd_bdm_irx, sizeof hddarg, hddarg);
        LoadIrx(ps2fs_irx, size_ps2fs_irx, sizeof pfsarg, pfsarg);
        sHddLoaded = 1;
    }
    for (int i = 0; i < 40; i++)             /* o disco gira e e identificado (ate ~10 s) */
    {
        if (sAtaUnit < 0) ClaimNewUnit(before, DEV_ATA);
        if (!sApaOk) { int d = fileXioDopen("hdd0:"); if (d >= 0) { fileXioDclose(d); sApaOk = 1; } }
        if (sAtaUnit >= 0 && sApaOk) break;
        if (i >= 12 && (sAtaUnit >= 0 || sApaOk)) break;      /* um dos dois basta depois de ~3 s */
        SleepMs(250);
    }
    if (sAtaUnit < 0 && !sApaOk) { *err = "No usable partition found on the internal HDD"; return 0; }
    return 1;
}

static int HddStart_i(const char **err) { static const char *d; if (!err) err = &d; return HddEnable(err); }

static int DevEnable_i(int dev, const char **err)
{
    static const char *dummy;
    if (!err) err = &dummy;
    switch (dev)
    {
    case DEV_MX4: return Mx4Enable(err);
    case DEV_ATA: if (sAtaUnit >= 0) return 1; return HddEnable(err) && (sAtaUnit >= 0 ? 1 : (*err = "The internal HDD has no exFAT/FAT partition", 0));
    case DEV_APA: if (sApaOk) return 1; return HddEnable(err) && (sApaOk ? 1 : (*err = "The internal HDD is not APA formatted", 0));
    default: return 1;
    }
}

/* ---- HD APA: particoes em hdd0:, montadas como pfs0: ---- */
static int ApaPartitions_i(DirEnt *out, int max)
{
    if (!sApaOk) return -1;
    int d = fileXioDopen("hdd0:");
    if (d < 0) return -1;
    iox_dirent_t de; int n = 0;
    while (n < max && fileXioDread(d, &de) > 0)
    {
        if (!de.name[0]) continue;
        snprintf(out[n].name, sizeof out[n].name, "%s", de.name);
        out[n].isdir = 1; out[n].size = 0; n++;
    }
    fileXioDclose(d);
    Sort(out, n);
    return n;
}
static int ApaMount_i(const char *part)
{
    if (!sApaOk) return -1;
    if (sApaPart[0] && !strcmp(sApaPart, part)) return 0;
    if (sApaPart[0]) { fileXioUmount("pfs0:"); sApaPart[0] = 0; }
    char dev[64]; snprintf(dev, sizeof dev, "hdd0:%s", part);
    int r = fileXioMount("pfs0:", dev, 0 /* FIO_MT_RDWR */);
    if (r < 0) r = fileXioMount("pfs0:", dev, 1 /* FIO_MT_RDONLY */);
    if (r < 0) return -1;
    snprintf(sApaPart, sizeof sApaPart, "%s", part);
    return 0;
}
const char *ApaCurrent(void) { return sApaPart; }

/* ---- acesso generico (USB/MX4SIO/HDD via fileXio, memory card via fio) ---- */
static char sFsTmp[4096] __attribute__((aligned(64)));
void FsPath(char *out, int n, int dev, const char *rel)
{
    if (DevIsMc(dev)) snprintf(out, n, "mc%d:/%s", dev - 1, rel);
    else { const char *r = DevRoot(dev); snprintf(out, n, "%s/%s", r ? r : "none:", rel); }
}
static int FsRead_i(int dev, const char *rel, void *buf, int max)
{
    char p[220]; FsPath(p, sizeof p, dev, rel);
    int mc = DevIsMc(dev), fd, total = 0;
    if (mc) fioInit();
    fd = mc ? fioOpen(p, 1) : fileXioOpen(p, 1);
    if (fd < 0) return -1;
    while (total < max)
    {
        int want = max - total < (int)sizeof sFsTmp ? max - total : (int)sizeof sFsTmp;
        int got = mc ? fioRead(fd, sFsTmp, want) : fileXioRead(fd, sFsTmp, want);
        if (got <= 0) break;
        memcpy((char *)buf + total, sFsTmp, got); total += got;
    }
    if (mc) fioClose(fd); else fileXioClose(fd);
    return total;
}
/* escreve um arquivo (sem snprintf/malloc: tambem e chamada pela thread de salvamento) */
static char sWTmp[4096] __attribute__((aligned(64)));
static int WriteFile(int mc, const char *path, const void *buf, int n)
{
    int fd, off = 0;
    if (mc) fioInit();
    fd = mc ? fioOpen(path, 0x0002 | 0x0200 | 0x0400) : fileXioOpen(path, 0x0002 | 0x0200 | 0x0400, 0666);
    if (fd < 0) return -1;
    while (off < n)
    {
        int len = n - off < (int)sizeof sWTmp ? n - off : (int)sizeof sWTmp;
        memcpy(sWTmp, (const char *)buf + off, len);
        int put = mc ? fioWrite(fd, sWTmp, len) : fileXioWrite(fd, sWTmp, len);
        if (put != len) { if (mc) fioClose(fd); else fileXioClose(fd); return -2; }
        off += len;
    }
    if (mc) fioClose(fd); else fileXioClose(fd);
    return 0;
}
static int FsWrite_i(int dev, const char *rel, const void *buf, int n)
{
    char p[220]; FsPath(p, sizeof p, dev, rel);
    return WriteFile(DevIsMc(dev), p, buf, n);
}
static int FsExists_i(int dev, const char *rel)
{
    char p[220]; FsPath(p, sizeof p, dev, rel);
    int fd;
    if (DevIsMc(dev)) { fioInit(); fd = fioOpen(p, 1); if (fd >= 0) fioClose(fd); }
    else { fd = fileXioOpen(p, 1); if (fd >= 0) fileXioClose(fd); }
    return fd >= 0;
}
static int FsList_i(int dev, const char *rel, DirEnt *out, int max)
{
    if (DevIsMc(dev)) return McList(dev - 1, rel, out, max);
    return ListFx(DevRoot(dev), rel, out, max);
}

/* ============ trava recursiva + salvamento assincrono ============
 * O RPC de arquivos (fileXio/fio/libmc) nao e thread-safe: toda E/S de armazenamento passa por esta trava. A thread de
 * salvamento (prioridade menor que a principal) faz as gravacoes enquanto a interface continua desenhando. */
static int sLockSema = -1, sLockOwner = -1, sLockDepth;
static void LockInit(void)
{
    if (sLockSema >= 0) return;
    ee_sema_t sm; memset(&sm, 0, sizeof sm); sm.init_count = 1; sm.max_count = 1;
    sLockSema = CreateSema(&sm);
}
static void Lock(void)
{
    LockInit();
    int me = GetThreadId();
    if (sLockOwner == me) { sLockDepth++; return; }
    WaitSema(sLockSema); sLockOwner = me; sLockDepth = 1;
}
static void Unlock(void) { if (--sLockDepth == 0) { sLockOwner = -1; SignalSema(sLockSema); } }

int UsbPoll(void) { Lock(); int r = UsbPoll_i(); Unlock(); return r; }
int UsbList(const char *rel, DirEnt *out, int max) { Lock(); int r = UsbList_i(rel, out, max); Unlock(); return r; }
void McShutdown(void) { Lock(); McShutdown_i(); Unlock(); }
int McProbe(int port, int *freeKb) { Lock(); int r = McProbe_i(port, freeKb); Unlock(); return r; }
int McList(int port, const char *rel, DirEnt *out, int max) { Lock(); int r = McList_i(port, rel, out, max); Unlock(); return r; }
int HddStart(const char **err) { Lock(); int r = HddStart_i(err); Unlock(); return r; }
int DevEnable(int dev, const char **err) { Lock(); int r = DevEnable_i(dev, err); Unlock(); return r; }
int ApaPartitions(DirEnt *out, int max) { Lock(); int r = ApaPartitions_i(out, max); Unlock(); return r; }
int ApaMount(const char *part) { SaveFlush(); Lock(); int r = ApaMount_i(part); Unlock(); return r; }   /* trocar de particao: grava antes o que esta pendente */
int FsRead(int dev, const char *rel, void *buf, int max) { SaveFlush(); Lock(); int r = FsRead_i(dev, rel, buf, max); Unlock(); return r; }   /* nao ler dado velho */
int FsWrite(int dev, const char *rel, const void *buf, int n) { Lock(); int r = FsWrite_i(dev, rel, buf, n); Unlock(); return r; }
int FsExists(int dev, const char *rel) { Lock(); int r = FsExists_i(dev, rel); Unlock(); return r; }
int FsList(int dev, const char *rel, DirEnt *out, int max) { Lock(); int r = FsList_i(dev, rel, out, max); Unlock(); return r; }

#define SAVE_SLOTS 4
#define SAVE_MAX 16384
typedef struct { int used, started, dev, mc, n; unsigned seq; char rel[200], path[220]; char data[SAVE_MAX]; } SaveJob;
static SaveJob sJob[SAVE_SLOTS];
static int sQSema = -1, sJobSema = -1, sDoneSema = -1, sWorker = -1;
static volatile int sPending, sSaveErr, sFlushTimeout;
static unsigned sSeq;
static char sWStack[0x4000] __attribute__((aligned(16)));
extern void *_gp;

static void QLock(void) { WaitSema(sQSema); }
static void QUnlock(void) { SignalSema(sQSema); }

static void SaveWorker(void *arg)
{
    (void)arg;
    for (;;)
    {
        WaitSema(sJobSema);
        int pick = -1; unsigned best = ~0u;
        QLock();
        for (int i = 0; i < SAVE_SLOTS; i++)
            if (sJob[i].used && !sJob[i].started && sJob[i].seq < best) { best = sJob[i].seq; pick = i; }
        if (pick >= 0) sJob[pick].started = 1;     /* a partir daqui o slot e so da thread de salvamento */
        QUnlock();
        if (pick < 0) continue;
        Lock();                                    /* espera a thread principal soltar o armazenamento */
        int r = WriteFile(sJob[pick].mc, sJob[pick].path, sJob[pick].data, sJob[pick].n);
        Unlock();
        QLock();
        if (r < 0) sSaveErr = r;
        sJob[pick].used = 0; sPending--;
        QUnlock();
        SignalSema(sDoneSema);
    }
}

static int SaveInit(void)
{
    if (sWorker >= 0) return 1;
    LockInit();
    ee_sema_t sm;
    memset(&sm, 0, sizeof sm); sm.init_count = 1; sm.max_count = 1;          sQSema = CreateSema(&sm);
    memset(&sm, 0, sizeof sm); sm.init_count = 0; sm.max_count = SAVE_SLOTS * 2; sJobSema = CreateSema(&sm);
    memset(&sm, 0, sizeof sm); sm.init_count = 0; sm.max_count = 64;         sDoneSema = CreateSema(&sm);
    if (sQSema < 0 || sJobSema < 0 || sDoneSema < 0) return 0;
    ee_thread_status_t st; memset(&st, 0, sizeof st);
    ReferThreadStatus(GetThreadId(), &st);
    int prio = st.current_priority + 2; if (prio > 120) prio = 120;           /* menos prioritaria que a principal */
    ee_thread_t t; memset(&t, 0, sizeof t);
    t.func = (void *)SaveWorker; t.stack = sWStack; t.stack_size = sizeof sWStack; t.gp_reg = &_gp; t.initial_priority = prio;
    sWorker = CreateThread(&t);
    if (sWorker < 0) return 0;
    StartThread(sWorker, NULL);
    return 1;
}

/* enfileira a gravacao e volta na hora. Pedidos para o mesmo arquivo que ainda nao comecaram sao juntados (so vale o ultimo). */
int SaveAsync(int dev, const char *rel, const void *buf, int n)
{
    if (n < 0 || n > SAVE_MAX) return -1;
    if (!SaveInit()) return FsWrite(dev, rel, buf, n) == 0 ? 0 : -1;        /* sem thread: grava na hora */
    int slot = -1, fresh = 0;
    QLock();
    for (int i = 0; i < SAVE_SLOTS; i++)
        if (sJob[i].used && !sJob[i].started && sJob[i].dev == dev && !strcmp(sJob[i].rel, rel)) { slot = i; break; }
    if (slot < 0) for (int i = 0; i < SAVE_SLOTS; i++) if (!sJob[i].used) { slot = i; fresh = 1; break; }
    if (slot < 0) { QUnlock(); return FsWrite(dev, rel, buf, n) == 0 ? 0 : -1; }    /* fila cheia: grava na hora */
    SaveJob *j = &sJob[slot];
    memcpy(j->data, buf, n); j->n = n; j->seq = ++sSeq;
    if (fresh)
    {
        j->dev = dev; j->mc = DevIsMc(dev); j->started = 0;
        snprintf(j->rel, sizeof j->rel, "%s", rel);
        FsPath(j->path, sizeof j->path, dev, rel);
        j->used = 1; sPending++;
    }
    QUnlock();
    if (fresh) SignalSema(sJobSema);
    return 0;
}

int SaveBusy(void) { return sPending > 0; }
int SaveTakeError(void) { int e = sSaveErr; sSaveErr = 0; return e; }

static void FlushAlarm(s32 id, u16 time, void *common) { (void)id; (void)time; (void)common; sFlushTimeout = 1; iSignalSema(sDoneSema); }
void SaveFlush(void)      /* espera as gravacoes pendentes (no maximo ~3 s) */
{
    if (sWorker < 0 || sPending <= 0) return;
    sFlushTimeout = 0;
    s32 al = SetAlarm(47000, FlushAlarm, NULL);                  /* ~3 s (a unidade e 1/15734 s) */
    while (sPending > 0 && !sFlushTimeout) WaitSema(sDoneSema);
    if (!sFlushTimeout) ReleaseAlarm(al);
}
