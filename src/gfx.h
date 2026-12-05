#ifndef GFX_H
#define GFX_H
#include <stdint.h>
#include "procgen.h"
/* Desenho em unidades do "canvas" (720 de altura; 1280 ou 960 de largura). Cores 0xAARRGGBB (A: 0..255). */
#define RGBA(r,g,b,a) ((uint32_t)(((a) << 24) | ((b) << 16) | ((g) << 8) | (r)))
void GfxGenFont(void);            /* gera o atlas de texto na RAM (sem GS) */
void GfxGenIcons(void);           /* gera o atlas de icones na RAM */
void GfxUpload(void);             /* envia os atlas para a VRAM (chamar depois de VideoInit) */
void GfxRect(float x, float y, float w, float h, uint32_t c);
void GfxRectV(float x, float y, float w, float h, uint32_t top, uint32_t bottom);
void GfxQuad(float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2,
             float x3, float y3, uint32_t c3, float x4, float y4, uint32_t c4);  /* ordem em Z: TL TR BL BR */
void GfxIcon(int id, float cx, float cy, float size, uint32_t c);
enum { AL_LEFT, AL_CENTER, AL_RIGHT };
void GfxText(const char *s, float x, float y, float size, uint32_t c, int align);   /* y = topo do texto; size = unidades por pixel da fonte (altura ~ 8*size) */
float GfxTextW(const char *s, float size);
void GfxSetAlpha(float k);      /* multiplica o alfa de tudo que for desenhado depois (0..1) */
uint32_t GfxFade(uint32_t c, float k);   /* multiplica o alfa */
#endif
