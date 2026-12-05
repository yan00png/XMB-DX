#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <gsKit.h>
#include <dmaKit.h>
#include <gsHires.h>
#include "video.h"

GSGLOBAL *gGs;
int gVidMode, gAspect, gHires, gPal, gVideoGen;
float gCanvasW = 960, gCanvasH = 720, gSX = 1, gSY = 1, gOX, gOY;
static int sAdd = -1;

static void Teardown(void)
{
    if (!gGs) return;
    if (gHires) gsKit_hires_deinit_global(gGs); else gsKit_deinit_global(gGs);
    gGs = NULL;
}

int VideoInit(int mode, int aspect)
{
    static int dmaReady;
    Teardown();
    gPal = (gsKit_check_rom() == GS_MODE_PAL);
    gVidMode = mode;
    gHires = (mode != VM_480I);
    if (mode == VM_480I) aspect = AR_4_3;
    if (mode == VM_1080I) aspect = AR_16_9;
    gAspect = aspect;
    if (!dmaReady)
    {
        dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
        dmaKit_chan_init(DMA_CHANNEL_GIF);
        dmaReady = 1;
    }
    GSGLOBAL *gs = gHires ? gsKit_hires_init_global() : gsKit_init_global();
    gs->PSMZ = GS_PSMZ_16S;
    gs->ZBuffering = GS_SETTING_OFF;
    gs->Dithering = GS_SETTING_OFF;
    if (gHires)
    {
        gs->PrimAlphaEnable = GS_SETTING_ON;
        gs->DoubleBuffering = GS_SETTING_ON;
        gs->Dithering = GS_SETTING_ON;
        if (mode == VM_480P)      /* igual ao OPL "DTV480P 704x480": progressivo, 24 bits, 2 passadas */
        {
            gs->Mode = GS_MODE_DTV_480P; gs->Width = 704; gs->Height = 480;
            gs->Interlace = GS_NONINTERLACED; gs->Field = GS_FRAME; gs->PSM = GS_PSM_CT24;
            gs->OffsetX = ((4096 - gs->Width) / 2) * 16; gs->OffsetY = ((4096 - gs->Height) / 2) * 16;
            gsKit_hires_init_screen(gs, 2);
        }
        else                      /* 1080i entrelacado em "frame", 16 bits, 3 passadas; cada unidade vertical = 2 linhas */
        {
            gs->Mode = GS_MODE_DTV_1080I; gs->Width = 1920; gs->Height = 1080;
            gs->Interlace = GS_INTERLACED; gs->Field = GS_FRAME; gs->PSM = GS_PSM_CT16S;
            gs->Height /= 2;
            gs->OffsetX = ((4096 - gs->Width) / 2) * 16; gs->OffsetY = ((4096 - gs->Height) / 2) * 16;
            gsKit_hires_init_screen(gs, 3);
        }
        gsKit_set_test(gs, GS_ZTEST_OFF);
    }
    else
    {
        gs->Mode = gsKit_check_rom();
        gs->PSM = GS_PSM_CT24;
        gs->DoubleBuffering = GS_SETTING_ON;
        gsKit_init_screen(gs);
        gsKit_mode_switch(gs, GS_ONESHOT);
    }
    gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);
    gs->PrimAlphaEnable = GS_SETTING_ON;
    gGs = gs;

    /* canvas logico (720 de altura) -> pixels */
    gCanvasH = 720.f;
    gCanvasW = (aspect == AR_16_9) ? 1280.f : 960.f;
    float W = gs->Width, H = gs->Height;
    gOX = gOY = 0;
    if (mode == VM_480P && aspect == AR_4_3)   /* imagem 4:3 no meio de uma tela 16:9: barras laterais */
    {
        float w43 = W * (4.f / 3.f) / (16.f / 9.f);
        gOX = (W - w43) * 0.5f; W = w43;
    }
    gSX = W / gCanvasW; gSY = H / gCanvasH;
    sAdd = -1; gVideoGen++;
    VideoBegin(); VideoEnd();
    return 1;
}

void VideoSetAdditive(int on)
{
    if (on == sAdd) return;
    sAdd = on;   /* (Cs-0)*As+Cd  (aditiva)  |  (Cs-Cd)*As+Cd  (normal) */
    gsKit_set_primalpha(gGs, on ? GS_SETREG_ALPHA(0, 2, 0, 1, 0) : GS_SETREG_ALPHA(0, 1, 0, 1, 0), 0);
}

void VideoBegin(void)
{
    sAdd = -1;
    VideoSetAdditive(0);   /* no hires cada fila de desenho precisa do seu proprio ALPHA */
    if (gHires) gsKit_prim_sprite(gGs, 0, 0, gGs->Width, gGs->Height, 1, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0));
    else gsKit_clear(gGs, GS_SETREG_RGBAQ(0, 0, 0, 0x80, 0));
}

void VideoEnd(void)
{
    if (gHires) { gsKit_hires_sync(gGs); gsKit_hires_flip(gGs); }
    else { gsKit_queue_exec(gGs); gsKit_sync_flip(gGs); }
}

void VideoShutdown(void) { Teardown(); }

const char *VideoName(void)
{
    static const char *n[] = { "480i", "480p", "1080i" };
    return n[gVidMode];
}
