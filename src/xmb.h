#ifndef XMB_H
#define XMB_H
#include "boot.h"
void XmbInit(void);
void XmbUpdate(unsigned pressed);
void XmbDraw(void);
int  XmbTakeBoot(BootReq *out);   /* 1 = ha um ELF para iniciar */
void XmbBootFailed(int code);
void XmbDrawEx(float uiAlpha);   /* uiAlpha: opacidade da interface (o fundo e sempre total) */
#endif
