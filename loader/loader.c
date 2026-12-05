#define NEWLIB_PORT_AWARE
/* loader.elf - carregador residente, linkado em 0x90000 (abaixo de 0x100000, onde quase todo ELF e carregado).
 * Arquitetura da familia (w/u)LaunchELF (em especial wLaunchELF_ISR e o PS2Link): o programa principal copia este mini-ELF
 * para 0x90000 e o executa; ELE le o ELF escolhido direto do arquivo para o endereco final de cada segmento (sem area
 * intermediaria, logo sem limite artificial de tamanho nem de BSS), limpa a RAM de usuario, opcionalmente reinicia o IOP e
 * entrega o controle com ExecPS2.
 * Argumentos: argv[0] = caminho do ELF (mass0:/... ou mc0:/...), argv[1] = "-r" (reiniciar IOP) ou "-nr",
 *             argv[2...] = argumentos para o ELF (ex.: nome da pasta do jogo no Ember, opcoes do Neutrino). */
#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <iopcontrol.h>
#include <fileXio_rpc.h>
#include <fileio.h>
#include <string.h>

typedef struct { u8 ident[16]; u16 type, machine; u32 version, entry, phoff, shoff, flags; u16 ehsize, phentsize, phnum, shentsize, shnum, shstrndx; } Ehdr;
typedef struct { u32 type, offset, vaddr, paddr, filesz, memsz, flags, align; } Phdr;

#define LOADER_LO 0x00090000u      /* regiao do proprio loader + pilha (0x90000-0xFFFFF) */
#define LOADER_HI 0x00100000u
#define MEM_TOP   0x01FFC000u
#define MAX_PH    24
#define CHUNK     0x10000

static u8 hbuf[64] __attribute__((aligned(64)));
static Phdr ph[MAX_PH] __attribute__((aligned(64)));
static char tpath[200];
static int sXio, sFd;

static int Rd(void *b, int n) { return sXio ? fileXioRead(sFd, b, n) : fioRead(sFd, b, n); }
static int Sk(int o) { return sXio ? fileXioLseek(sFd, o, 0) : fioLseek(sFd, o, 0); }

/* zera a RAM de usuario (de 0x100000 ao topo) com stores de 128 bits, como o PS2Link faz */
static void Wipe(void)
{
    u32 top = GetMemorySize();
    for (u32 a = 0x100000; a < top; a += 64)
        __asm__ volatile("sq $0, 0(%0)\n sq $0, 16(%0)\n sq $0, 32(%0)\n sq $0, 48(%0)\n" ::"r"(a) : "memory");
}

int main(int argc, char *argv[])
{
    char *path, *args[10];
    int argc2 = 1;
    if (argc < 2) return -1;
    path = argv[0];
    SifInitRpc(0);
    sXio = strncmp(path, "mc", 2) != 0;                 /* mass0:/mass:/... via fileXio; mc0:/mc1: via fio */
    if (sXio) { if (fileXioInit() < 0) return -2; } else fioInit();
    sFd = sXio ? fileXioOpen(path, 1) : fioOpen(path, 1);
    if (sFd < 0) return -3;
    if (Rd(hbuf, 64) < 52) return -4;
    {
        Ehdr *e = (Ehdr *)hbuf;
        if (e->ident[0] != 0x7F || e->ident[1] != 'E' || e->ident[2] != 'L' || e->ident[3] != 'F' || e->machine != 8 ||
            e->phentsize != 32 || e->phnum == 0 || e->phnum > MAX_PH) return -5;
        u32 entry = e->entry, n = e->phnum;
        if (Sk(e->phoff) < 0 || Rd(ph, n * 32) != (int)(n * 32)) return -6;
        for (u32 i = 0; i < n; i++)                      /* nunca sobrescrever o proprio loader */
            if (ph[i].type == 1 && ph[i].memsz && (ph[i].vaddr < 0x80000u || (ph[i].vaddr < LOADER_HI && ph[i].vaddr + ph[i].memsz > LOADER_LO) || ph[i].vaddr + ph[i].memsz > MEM_TOP)) return -7;

        Wipe();
        FlushCache(0);                                   /* grava e invalida o D-cache antes do DMA do IOP escrever na RAM */
        for (u32 i = 0; i < n; i++)
        {
            if (ph[i].type != 1 || !ph[i].memsz) continue;
            u8 *dst = (u8 *)ph[i].vaddr;
            if (ph[i].vaddr < 0x100000u) { memset(dst, 0, ph[i].memsz); FlushCache(0); }
            if (Sk(ph[i].offset) < 0) return -8;
            for (u32 done = 0; done < ph[i].filesz;)
            {
                u32 want = ph[i].filesz - done < CHUNK ? ph[i].filesz - done : CHUNK;
                int got = Rd(dst + done, want);
                if (got <= 0) return -9;
                done += got;
            }
        }
        if (sXio) fileXioClose(sFd); else fioClose(sFd);
        FlushCache(0);
        FlushCache(2);
        if (!strcmp(argv[1], "-r"))                      /* IOP limpo para o programa novo */
        {
            while (!SifIopReset("", 0)) {}
            while (!SifIopSync()) {}
        }
        /* argv[0] do programa novo: "mass0:" vira "mass:" (forma que a maioria dos ELFs espera) */
        if (!strncmp(path, "mass0:", 6)) { strcpy(tpath, "mass:"); strncat(tpath, path + 6, sizeof tpath - 8); }
        else { strncpy(tpath, path, sizeof tpath - 1); }
        args[0] = tpath;
        for (int i = 2; i < argc && argc2 < 9; i++) args[argc2++] = argv[i];   /* argumentos do ELF novo */
        SifExitRpc();
        FlushCache(0);
        FlushCache(2);
        ExecPS2((void *)entry, NULL, argc2, args);
    }
    return 0;
}
