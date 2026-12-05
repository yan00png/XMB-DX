/* Abertura baseada na primeira introducao do PS3 (antiga, pre 3.00), conforme o video de referencia:
 * preto -> texto pequeno a direita do centro -> uma fita prateada e translucida se abre da esquerda para a direita
 * (no meio da tela) -> o texto some -> a interface surge do preto. Som: grave que cresce + harmonicos (procgen.c). */
#include <math.h>
#include <stdio.h>
#include "intro.h"
#include "video.h"
#include "gfx.h"
#include "input.h"
#include "audio.h"
#include "xmb.h"

#define INTRO_TEXT "PS2"      /* texto pequeno da abertura (troque a vontade) */

static float Sm(float x) { if (x <= 0) return 0; if (x >= 1) return 1; return x * x * (3.f - 2.f * x); }

/* fita de seda: 5 fios translucidos (aditivos) com espessura e posicao variando ao longo de x */
void IntroRibbon(float t, float k, int cr, int cg, int cb)
{
    if (k <= 0.005f) return;
    const int SEG = 32;
    float cw = gCanvasW, dx = (cw + 60.f) / SEG;
    VideoSetAdditive(1);
    for (int s = 0; s < 5; s++)
    {
        float ph = s * 0.9f, off = (s - 2) * 9.f, px = 0, py = 0, pt = 0, pa = 0;
        for (int i = 0; i <= SEG; i++)
        {
            float u = (float)i / SEG, x = i * dx - 30.f;
            float y = 360.f + off * (0.5f + 0.5f * sinf(u * 3.f + ph)) + 34.f * sinf(u * 4.2f + 0.35f * t + ph * 0.5f)
                      - 14.f * sinf(u * 9.f - 0.5f * t + ph) + 14.f * u;
            float th = 10.f + 9.f * (0.5f + 0.5f * sinf(u * 5.f + 0.4f * t + ph));
            float a = k * Sm((t - 1.2f - 0.7f * u) / 1.8f) * (0.55f + 0.45f * sinf(u * 6.f + ph)) * Sm(u * 8.f) * Sm((1.f - u) * 8.f);
            if (a < 0) a = 0;
            a *= 95.f;
            if (i > 0)
            {
                uint32_t e0 = RGBA(cr, cg, cb, 0), e1 = e0, m0 = RGBA(cr, cg, cb, (int)pa), m1 = RGBA(cr, cg, cb, (int)a);
                GfxQuad(px, py - pt, e0, x, y - th, e1, px, py, m0, x, y, m1);
                GfxQuad(px, py, m0, x, y, m1, px, py + pt, e0, x, y + th, e1);
            }
            px = x; py = y; pt = th; pa = a;
        }
    }
    VideoSetAdditive(0);
}

#define SHOW_BOOT_LOG 1    /* 1 = mostra, bem discreto, a etapa atual da preparacao (ajuda a achar onde um emulador trava) */
void IntroIdle(float t, const char *msg)
{
    (void)t;
    VideoBegin();      /* a abertura comeca no preto */
#if SHOW_BOOT_LOG
    if (msg && msg[0]) GfxText(msg, 40.f, gCanvasH - 46.f, 2.2f, RGBA(150, 160, 180, 150), AL_LEFT);
#endif
    VideoEnd();
}

void IntroRun(void)
{
    const float dt = gPal ? 0.02f : 0.01667f, T_REV = 3.9f, T_END = 5.4f;
    float cw = gCanvasW, tb = 0;
    int music = 0;
    AudioPlayIntro();
    while (tb < T_END)
    {
        unsigned in = InputPoll();
        if ((in & (IN_CROSS | IN_START)) && tb < T_REV) tb = T_REV;      /* pular */
        float rev = Sm((tb - T_REV) / 1.5f), keep = 1.f;
        if (tb >= T_REV) XmbUpdate(0);
        VideoBegin();
        if (tb < T_REV) IntroRibbon(tb, 1.f, 215, 220, 235);
        else XmbDrawEx(rev);                  /* o fundo (a mesma fita) continua; so a interface surge */
        float ta = Sm((tb - 0.2f) / 0.7f) * (1.f - Sm((tb - 2.8f) / 0.8f)) * keep;   /* texto: entra em ~0,9 s, sai em ~3,6 s */
        if (ta > 0.01f) GfxText(INTRO_TEXT, cw * 0.92f, 0.49f * gCanvasH - 12.f, 3.0f, RGBA(205, 208, 215, (int)(235 * ta)), AL_RIGHT);
        VideoEnd();
        AudioUpdate();
        if (!music && tb > 4.6f) { AudioMusicStart(); music = 1; }
        tb += dt;
    }
    if (!music) AudioMusicStart();
}
