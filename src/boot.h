#ifndef BOOT_H
#define BOOT_H
/* Da boot em um ELF do USB (dev 0) ou do memory card (dev 1 = slot 1, dev 2 = slot 2). 'rel' e o caminho dentro do dispositivo.
 * So retorna se der erro (codigos abaixo); em caso de sucesso o ELF assume o console. */
enum { BOOT_ERR_OPEN = -1, BOOT_ERR_BIG = -2, BOOT_ERR_READ = -3, BOOT_ERR_ELF = -4, BOOT_ERR_SEG = -5, BOOT_ERR_LONG = -6 };
#define BOOT_MAX_ARGS 8
typedef struct BootReq { int dev, keepIop, keepMc, nargs; char rel[200]; char args[BOOT_MAX_ARGS][120]; } BootReq;   /* keepMc: o ELF esta no memory card: nao descarregar XMCMAN/SIO2MAN */
int BootElfReq(const BootReq *r);        /* so retorna se der erro */
int BootElf(int dev, const char *rel);
/* arg: argumento extra (argv[1]) ou NULL; keepIop = 1: nao reinicia o IOP (o programa novo herda os drivers carregados) */
int BootElfEx(int dev, const char *rel, const char *arg, int keepIop);
const char *BootErrText(int code);
#endif
