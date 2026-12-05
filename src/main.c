/* XMB para PS2 (alfa). Inicializacao: IOP -> video -> fonte/icones/audio/musica gerados -> interface. */
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <sifrpc.h>
#include "video.h"
#include "gfx.h"
#include "input.h"
#include "audio.h"
#include "storage.h"
#include "xmb.h"
#include "intro.h"
#include "boot.h"
#include "ps1.h"

unsigned gBootMs[7];   /* ms por etapa: iop+video, fonte+icones, input+usb, audio, musica, dispositivos, total */
static unsigned sT0;
static unsigned Cnt(void) { unsigned c; __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }   /* CPU: 294,912 MHz */
static void Mark(int i) { unsigned c = Cnt(); gBootMs[i] = (c - sT0) / 294912u; gBootMs[6] += gBootMs[i]; sT0 = Cnt(); }

static float sAcc; static unsigned sLast;
/* preparacao: so um brilho respirando no preto (o tempo real decorrido move a animacao) */
static void Loading(int pct, const char *msg)
{
    (void)pct;
    unsigned c = Cnt(); sAcc += (float)(c - sLast) / 294912000.f; sLast = c;
    IntroIdle(sAcc, msg);
}
static void MusicProgress(int pct, void *u) { (void)u; Loading(50 + pct / 2, "Generating sounds..."); }

int main(int argc, char **argv)
{
    sT0 = Cnt(); sLast = sT0;
    StorageResetIop(argc > 0 ? argv[0] : NULL);
    StorageCoreInit();                   /* controle/memory card (ps2sdk) sobem primeiro, antes de qualquer outro modulo */
    VideoInit(VM_480I, AR_4_3);          /* modo seguro: todo televisor aceita */
    GfxGenFont(); GfxUpload();
    Mark(0);
    Loading(5, "Preparing icons...");
    GfxGenIcons(); GfxUpload();
    Mark(1);
    Loading(15, "Starting controller...");
    InputInit();
    Loading(25, "Loading USB drivers...");
    StorageInit();
    Mark(2);
    Loading(40, "Starting audio...");
    AudioInit();
    Mark(3);
    Loading(50, "Generating sounds...");
    AudioBuild(MusicProgress, NULL);
    Mark(4);
    Ps1SetSelf(argc > 0 ? argv[0] : NULL);
    Loading(95, "Checking devices...");
    XmbInit();
    Mark(5);
    IntroRun();
    for (;;)
    {
        unsigned in = InputPoll();
        XmbUpdate(in);
        VideoBegin();
        XmbDraw();
        VideoEnd();
        AudioUpdate();
        static BootReq req;
        if (XmbTakeBoot(&req)) XmbBootFailed(BootElfReq(&req));   /* so volta se der erro */
    }
    return 0;
}
