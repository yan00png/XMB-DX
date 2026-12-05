/* Boot de ELF no estilo (w/u)LaunchELF (ver wLaunchELF_ISR): um mini-ELF residente (loader/loader.c, linkado em 0x90000)
 * e copiado para a RAM e executado; ele le o ELF escolhido direto para os enderecos finais dos segmentos (sem area
 * intermediaria), limpa a RAM de usuario, reinicia o IOP se pedido e chama ExecPS2. Aqui so validamos o ELF antes
 * (para poder avisar o erro e continuar na interface) e passamos os argumentos. */
#define NEWLIB_PORT_AWARE
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sifrpc.h>
#include "boot.h"
#include "video.h"
#include "audio.h"
#include "input.h"
#include "storage.h"

extern unsigned char loader_elf[];
extern unsigned int size_loader_elf;

#define LOADER_LO 0x00090000u     /* regiao do loader + pilha: nenhum segmento do ELF pode cair aqui */
#define LOADER_HI 0x00100000u
#define LOW_LIMIT 0x00080000u
#define MEM_TOP   0x01FFC000u
#define MAX_PH    24

const char *BootErrText(int c)
{
    switch (c)
    {
    case BOOT_ERR_OPEN: return "Cannot open the file";
    case BOOT_ERR_BIG:  return "ELF too big";
    case BOOT_ERR_READ: return "Read error";
    case BOOT_ERR_ELF:  return "Not a valid PS2 ELF";
    case BOOT_ERR_SEG:  return "ELF uses reserved memory";
    case BOOT_ERR_LONG: return "Path too long";
    default:            return "Cannot start the ELF";
    }
}

int BootElf(int dev, const char *rel) { return BootElfEx(dev, rel, NULL, 0); }

int BootElfEx(int dev, const char *rel, const char *arg, int keepIop)
{
    static BootReq r;
    memset(&r, 0, sizeof r);
    r.dev = dev; r.keepIop = keepIop;
    snprintf(r.rel, sizeof r.rel, "%s", rel);
    if (arg && arg[0]) { snprintf(r.args[0], sizeof r.args[0], "%s", arg); r.nargs = 1; }
    return BootElfReq(&r);
}

int BootElfReq(const BootReq *rq)
{
    int dev = rq->dev, keepIop = rq->keepIop;
    const char *rel = rq->rel;
    SaveFlush();                                  /* termina as gravacoes em segundo plano antes de sair */
    static uint8_t hb[2048] __attribute__((aligned(64)));
    static char path[200], a1[8];
    char *args[2 + BOOT_MAX_ARGS];
    int argc = 2;

    /* 1) valida o cabecalho e os segmentos (ainda dando para voltar para a interface em caso de erro) */
    int n = FsRead(dev, rel, hb, sizeof hb);
    if (n < 0) return BOOT_ERR_OPEN;
    if (n < 52 || hb[0] != 0x7F || hb[1] != 'E' || hb[2] != 'L' || hb[3] != 'F' || hb[4] != 1 || hb[5] != 1) return BOOT_ERR_ELF;
    uint16_t machine = *(const uint16_t *)(hb + 18), phentsize = *(const uint16_t *)(hb + 42), phnum = *(const uint16_t *)(hb + 44);
    uint32_t phoff = *(const uint32_t *)(hb + 28);
    if (machine != 8 || phentsize != 32 || phnum == 0 || phnum > MAX_PH || phoff + (uint32_t)phnum * 32 > (uint32_t)n) return BOOT_ERR_ELF;
    int loads = 0;
    for (int i = 0; i < phnum; i++)
    {
        const uint32_t *ph = (const uint32_t *)(hb + phoff + (uint32_t)i * 32);
        uint32_t type = ph[0], vaddr = ph[2], filesz = ph[4], memsz = ph[5];
        if (type != 1 || memsz == 0) continue;
        if (filesz > memsz) return BOOT_ERR_ELF;
        if (vaddr < LOW_LIMIT || (vaddr < LOADER_HI && vaddr + memsz > LOADER_LO) || vaddr + memsz > MEM_TOP) return BOOT_ERR_SEG;
        loads++;
    }
    if (!loads) return BOOT_ERR_ELF;

    /* 2) copia o loader para 0x90000 (como o RunLoaderElf do wLaunchELF) */
    const uint8_t *le = loader_elf;
    if (le[0] != 0x7F || le[1] != 'E') return BOOT_ERR_ELF;
    uint32_t lph = *(const uint32_t *)(le + 28), lent = *(const uint32_t *)(le + 24);
    uint16_t lnum = *(const uint16_t *)(le + 44);
    for (int i = 0; i < lnum; i++)
    {
        const uint32_t *ph = (const uint32_t *)(le + lph + (uint32_t)i * 32);
        if (ph[0] != 1) continue;
        memcpy((void *)ph[2], le + ph[1], ph[4]);
        if (ph[5] > ph[4]) memset((uint8_t *)ph[2] + ph[4], 0, ph[5] - ph[4]);
    }

    /* 3) argumentos do loader: caminho, "-r"/"-nr" (reiniciar IOP ou nao), argumento opcional do ELF */
    FsPath(path, sizeof path, dev, rel);
    snprintf(a1, sizeof a1, "%s", keepIop ? "-nr" : "-r");
    int total = (int)strlen(path) + (int)strlen(a1) + 2;
    for (int i = 0; i < rq->nargs && i < BOOT_MAX_ARGS; i++) total += (int)strlen(rq->args[i]) + 1;
    if (total > 240) return BOOT_ERR_LONG;                    /* o kernel guarda os argumentos num buffer pequeno */
    args[0] = path; args[1] = a1;
    for (int i = 0; i < rq->nargs && i < BOOT_MAX_ARGS; i++) args[argc++] = (char *)rq->args[i];

    /* 4) desliga o que nosso programa mantem ligado e passa o controle ao loader */
    AudioShutdown(keepIop); InputShutdown(0); VideoShutdown();
    if (keepIop) StorageCoreUnload(rq->keepMc);   /* IOP mantido (Ember/Neutrino): tira nossos modulos de controle/memory card para ele carregar os seus */
    SifExitRpc();
    FlushCache(0);
    FlushCache(2);
    ExecPS2((void *)lent, NULL, argc, args);
    return 0;                                   /* nunca chega aqui */
}
