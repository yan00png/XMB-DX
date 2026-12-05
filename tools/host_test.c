/* Teste no PC: grava os atlas (PGM) e a musica (WAV) gerados por src/procgen.c e mede o loop. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "../src/procgen.h"
static void Prog(int p, void *u) { (void)u; fprintf(stderr, "musica %d%%\n", p); }
int main(void)
{
    static uint8_t ia[ICON_ATLAS_W * ICON_ATLAS_H], fa[FONT_ATLAS_W * FONT_ATLAS_H];
    GenIconAtlas(ia); GenFontAtlas(fa);
    FILE *f = fopen("icons.pgm", "wb"); fprintf(f, "P5 %d %d 255\n", ICON_ATLAS_W, ICON_ATLAS_H); fwrite(ia, 1, sizeof ia, f); fclose(f);
    f = fopen("font.pgm", "wb"); fprintf(f, "P5 %d %d 255\n", FONT_ATLAS_W, FONT_ATLAS_H); fwrite(fa, 1, sizeof fa, f); fclose(f);
    int16_t *m = malloc(MUS_FRAMES * 4);
    clock_t t0 = clock(); GenMusic(m, Prog, 0);
    fprintf(stderr, "tempo musica (PC): %.2fs\n", (double)(clock() - t0) / CLOCKS_PER_SEC);
    int pk = 0; double rms = 0;
    for (int i = 0; i < MUS_FRAMES * 2; i++) { int a = abs(m[i]); if (a > pk) pk = a; rms += (double)m[i] * m[i]; }
    printf("pico %d  rms %.0f  seam: fim(%d,%d) inicio(%d,%d)\n", pk, sqrt(rms / (MUS_FRAMES * 2.0)),
           m[MUS_FRAMES * 2 - 2], m[MUS_FRAMES * 2 - 1], m[0], m[1]);
    f = fopen("music.wav", "wb"); int sz = MUS_FRAMES * 4, br = MUS_RATE * 4, v;
    fwrite("RIFF", 1, 4, f); v = 36 + sz; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f);
    short s2 = 1; fwrite(&s2, 2, 1, f); s2 = 2; fwrite(&s2, 2, 1, f); v = MUS_RATE; fwrite(&v, 4, 1, f); fwrite(&br, 4, 1, f);
    s2 = 4; fwrite(&s2, 2, 1, f); s2 = 16; fwrite(&s2, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite(m, 1, sz, f); fclose(f);
    int16_t s[SFX_MAX]; for (int i = 0; i < SFX_COUNT; i++) printf("sfx %d: %d amostras\n", i, GenSfx(i, s));
    return 0;
}
