#ifndef VIDEO_H
#define VIDEO_H
#include <gsKit.h>
/* Modos de video (baseados no backend_gs.c de yan00png/Metroid-zero-mission-DX, MIT):
 *   480i (640x448/512, 4:3), 480p (704x480, 16:9 ou 4:3 com barras), 1080i (1920x1080, 16:9, 3 passadas). */
enum { VM_480I, VM_480P, VM_1080I, VM_COUNT };
enum { AR_4_3, AR_16_9 };
extern GSGLOBAL *gGs;
extern int gVidMode, gAspect, gHires, gPal, gVideoGen;
extern float gCanvasW, gCanvasH;      /* area logica da interface: 960x720 (4:3) ou 1280x720 (16:9) */
extern float gSX, gSY, gOX, gOY;      /* canvas -> pixels do GS */
int  VideoInit(int mode, int aspect); /* (re)inicia o video; recria a VRAM: reenviar texturas depois */
void VideoBegin(void);                /* limpa e prepara o quadro */
void VideoEnd(void);                  /* envia e troca o quadro (espera o vsync) */
void VideoSetAdditive(int on);        /* mistura: 0 = alfa normal, 1 = aditiva (brilhos) */
void VideoShutdown(void);           /* desliga o GS/handlers (antes de dar boot em outro ELF) */
const char *VideoName(void);
#endif
