#ifndef STORAGE_H
#define STORAGE_H
/* USB (FAT32/exFAT via usbd+bdm+bdmfs_fatfs+usbmass_bd embutidos, lidos pelo fileXio) e memory card (libmc/XMCMAN).
 * Drivers e logica de montagem baseados em yan00png/Metroid-zero-mission-DX (MIT). */
typedef struct { char name[96]; int isdir; unsigned size; } DirEnt;
void StorageResetIop(const char *argv0);   /* primeira coisa do programa */
int  StorageCoreInit(void);                /* logo depois: sio2man, mcman, mcserv, padman (ps2sdk) */
void StorageCoreUnload(int keepMc);        /* antes de lancar Ember/Neutrino sem reiniciar o IOP */
int  StorageInit(void);                    /* carrega os drivers (nao espera o pen-drive) */
int  UsbPoll(void);                        /* tenta montar; 1 se pronto */
int  UsbReady(void);
const char *UsbDev(void);
int  UsbList(const char *rel, DirEnt *out, int max);          /* rel: "" ou "pasta/sub" */
/* memory card: retorno de McProbe: 0 sem cartao, 1 ok, 2 nao formatado */
void McShutdown(void);                     /* descarrega os modulos de memory card do IOP */
int  McProbe(int port, int *freeKb);
int  McList(int port, const char *rel, DirEnt *out, int max);
const char *StorageStatus(void);
/* dispositivos: USB, memory cards, MX4SIO e HD interno (exFAT via BDM/ATA; APA/PFS por particao) */
enum { DEV_USB = 0, DEV_MC1 = 1, DEV_MC2 = 2, DEV_MX4 = 3, DEV_ATA = 4, DEV_APA = 5, DEV_COUNT };
const char *DevLabel(int dev);
int  DevIsMc(int dev);
int  DevReady(int dev);                         /* pronto agora (MX4/ATA/APA so depois de DevEnable) */
int  DevEnable(int dev, const char **err);      /* carrega os drivers sob demanda; bloqueia ate ~10 s (HDD) */
int  HddStart(const char **err);                /* carrega o HD (exFAT e/ou APA): 1 se algum ficou pronto */
const char *DevRoot(int dev);                   /* "mass0:", "mass1:", "pfs0:"... ou NULL */
int  ApaPartitions(DirEnt *out, int max);       /* particoes de hdd0: */
int  ApaMount(const char *part);                /* monta hdd0:<part> como pfs0: (0 = ok) */
const char *ApaCurrent(void);
/* acesso generico: 'rel' e o caminho dentro do dispositivo */
void FsPath(char *out, int n, int dev, const char *rel);
int  FsRead(int dev, const char *rel, void *buf, int max);          /* bytes lidos ou < 0 */
int  FsWrite(int dev, const char *rel, const void *buf, int n);     /* 0 = ok (cria/sobrescreve) */
int  FsExists(int dev, const char *rel);
int  FsList(int dev, const char *rel, DirEnt *out, int max);
/* salvamento assincrono: grava em segundo plano (thread propria) sem travar a interface */
int  SaveAsync(int dev, const char *rel, const void *buf, int n);   /* 0 = enfileirado (ou gravado); < 0 = erro */
int  SaveBusy(void);                                                /* ha gravacao pendente? */
int  SaveTakeError(void);                                           /* < 0 se alguma gravacao falhou (limpa o erro) */
void SaveFlush(void);                                               /* espera terminar (ate ~3 s); chamar antes de lancar outro ELF */
#endif
