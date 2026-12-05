#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <gsKit.h>
#include <gsToolkit.h>
#include "video.h"
#include "gfx.h"

static uint8_t *sIconMem, *sFontMem;
static u32 *sClut;
static GSTEXTURE sIconTex, sFontTex;

static float sAlphaK = 1.f;
void GfxSetAlpha(float k) { sAlphaK = k < 0 ? 0 : k > 1 ? 1 : k; }

static u64 GC(uint32_t c)
{
    u32 r = (c & 255), g = (c >> 8) & 255, b = (c >> 16) & 255, a = (u32)(((c >> 24) & 255) * sAlphaK);
    return GS_SETREG_RGBAQ((r * 128 + 127) / 255, (g * 128 + 127) / 255, (b * 128 + 127) / 255, (a * 128 + 127) / 255, 0);
}
uint32_t GfxFade(uint32_t c, float k) { int a = (int)(((c >> 24) & 255) * k); if (a < 0) a = 0; if (a > 255) a = 255; return (c & 0x00FFFFFF) | ((uint32_t)a << 24); }

static inline float PX(float x) { return gOX + x * gSX; }
static inline float PY(float y) { return gOY + y * gSY; }

/* CLUT: indice = cobertura -> RGB branco com alfa (0..128). Ordem fisica do CSM1 de 8 bits: troca os bits 3 e 4 do indice. */
static void MakeClut(void)
{
    if (!sClut) sClut = (u32 *)memalign(128, 256 * 4);
    for (int i = 0; i < 256; i++)
    {
        int p = (i & ~0x18) | ((i & 8) << 1) | ((i & 16) >> 1);
        sClut[p] = 0x00FFFFFFu | ((uint32_t)((i * 128 + 127) / 255) << 24);
    }
}

void GfxGenFont(void)
{
    if (!sFontMem) sFontMem = (uint8_t *)memalign(128, FONT_ATLAS_W * FONT_ATLAS_H);
    if (!sIconMem) { sIconMem = (uint8_t *)memalign(128, ICON_ATLAS_W * ICON_ATLAS_H); memset(sIconMem, 0, ICON_ATLAS_W * ICON_ATLAS_H); }
    GenFontAtlas(sFontMem);
}
void GfxGenIcons(void)
{
    if (!sIconMem) sIconMem = (uint8_t *)memalign(128, ICON_ATLAS_W * ICON_ATLAS_H);
    GenIconAtlas(sIconMem);
}

static void SetupTex(GSTEXTURE *t, void *mem, int w, int h)
{
    memset(t, 0, sizeof *t);
    t->Width = w; t->Height = h; t->PSM = GS_PSM_T8; t->TBW = w / 64;
    t->Mem = (u32 *)mem; t->Clut = sClut;
    t->ClutPSM = GS_PSM_CT32; t->ClutStorageMode = GS_CLUT_STORAGE_CSM1;
    t->Filter = GS_FILTER_LINEAR;
    t->Vram = gsKit_vram_alloc(gGs, gsKit_texture_size(w, h, GS_PSM_T8), GSKIT_ALLOC_USERBUFFER);
    t->VramClut = gsKit_vram_alloc(gGs, gsKit_texture_size(16, 16, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
    if (t->Vram == GSKIT_ALLOC_ERROR || t->VramClut == GSKIT_ALLOC_ERROR) printf("xmb: sem VRAM para a textura %dx%d\n", w, h);
}

void GfxUpload(void)
{
    static int sGen = -1;
    if (sGen != gVideoGen)   /* a VRAM foi refeita: aloca de novo */
    {
        MakeClut();
        SetupTex(&sFontTex, sFontMem, FONT_ATLAS_W, FONT_ATLAS_H);
        SetupTex(&sIconTex, sIconMem, ICON_ATLAS_W, ICON_ATLAS_H);
        sGen = gVideoGen;
    }
    FlushCache(0);
    gsKit_texture_upload(gGs, &sFontTex);
    gsKit_texture_upload(gGs, &sIconTex);
}

void GfxRect(float x, float y, float w, float h, uint32_t c)
{
    gsKit_prim_sprite(gGs, PX(x), PY(y), PX(x + w), PY(y + h), 1, GC(c));
}
void GfxRectV(float x, float y, float w, float h, uint32_t t, uint32_t b)
{
    GfxQuad(x, y, t, x + w, y, t, x, y + h, b, x + w, y + h, b);
}
void GfxQuad(float x1, float y1, uint32_t c1, float x2, float y2, uint32_t c2,
             float x3, float y3, uint32_t c3, float x4, float y4, uint32_t c4)
{
    gsKit_prim_quad_gouraud(gGs, PX(x1), PY(y1), PX(x2), PY(y2), PX(x3), PY(y3), PX(x4), PY(y4), 1, GC(c1), GC(c2), GC(c3), GC(c4));
}

void GfxIcon(int id, float cx, float cy, float size, uint32_t c)
{
    float u = (id % 8) * ICON_CELL, v = (id / 8) * ICON_CELL, h = size * 0.5f;
    gsKit_prim_sprite_texture(gGs, &sIconTex, PX(cx - h), PY(cy - h), u, v, PX(cx + h), PY(cy + h), u + ICON_CELL, v + ICON_CELL, 1, GC(c));
}

float GfxTextW(const char *s, float size) { return (float)strlen(s) * 6.f * size; }

void GfxText(const char *s, float x, float y, float size, uint32_t c, int align)
{
    float w = GfxTextW(s, size);
    if (align == AL_CENTER) x -= w * 0.5f; else if (align == AL_RIGHT) x -= w;
    float k = size / 3.f;
    for (int pass = 0; pass < 2; pass++)     /* sombra, depois o texto */
    {
        float cx = x + (pass == 0 ? size * 0.35f : 0), cy = y + (pass == 0 ? size * 0.35f : 0);
        uint32_t col = pass == 0 ? RGBA(0, 0, 0, ((c >> 24) & 255) * 110 / 255) : c;
        for (const char *p = s; *p; p++, cx += 6.f * size)
        {
            int g = (unsigned char)*p - 32;
            if (g <= 0 || g >= 95) continue;
            float u = (g % FONT_COLS) * FONT_CELL_W, v = (g / FONT_COLS) * FONT_CELL_H;
            gsKit_prim_sprite_texture(gGs, &sFontTex, PX(cx - k), PY(cy - 2.f * k), u, v,
                                      PX(cx - k + FONT_CELL_W * k), PY(cy - 2.f * k + FONT_CELL_H * k), u + FONT_CELL_W, v + FONT_CELL_H, 1, GC(col));
        }
    }
}
