#define NEWLIB_PORT_AWARE
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include "input.h"

static char padBuf[256] __attribute__((aligned(64)));
static int padReady;
static unsigned prev, held[4];

void InputInit(void)
{
    SifInitRpc(0);
    padInit(0);
    if (padPortOpen(0, 0, padBuf)) padReady = 1;
}

unsigned InputPoll(void)
{
    unsigned cur = 0;
    if (padReady)
    {
        int st = padGetState(0, 0);
        struct padButtonStatus b;
        if ((st == PAD_STATE_STABLE || st == PAD_STATE_FINDCTP1) && padRead(0, 0, &b))
        {
            unsigned p = 0xFFFF ^ b.btns;   /* libpad: ativo em 0 */
            if (p & PAD_UP) cur |= IN_UP;       if (p & PAD_DOWN) cur |= IN_DOWN;
            if (p & PAD_LEFT) cur |= IN_LEFT;   if (p & PAD_RIGHT) cur |= IN_RIGHT;
            if (p & PAD_CROSS) cur |= IN_CROSS; if (p & PAD_CIRCLE) cur |= IN_CIRCLE;
            if (p & PAD_TRIANGLE) cur |= IN_TRIANGLE; if (p & PAD_SQUARE) cur |= IN_SQUARE;
            if (p & PAD_START) cur |= IN_START; if (p & PAD_SELECT) cur |= IN_SELECT;
            if (p & PAD_L1) cur |= IN_L1;      if (p & PAD_R1) cur |= IN_R1;
        }
    }
    unsigned out = cur & ~prev;
    for (int i = 0; i < 4; i++)            /* repeticao: depois de ~0,4 s, a cada ~0,1 s */
    {
        unsigned bit = 1u << i;
        if (cur & bit) { held[i]++; if (held[i] > 24 && (held[i] - 24) % 6 == 0) out |= bit; }
        else held[i] = 0;
    }
    prev = cur;
    return out;
}

/* so fecha o controle no lado do EE; os modulos do IOP sao descarregados por StorageCoreUnload() quando preciso */
void InputShutdown(int unloadIop)
{
    (void)unloadIop;
    if (padReady) { padPortClose(0, 0); padEnd(); padReady = 0; }
}
