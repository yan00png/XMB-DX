#ifndef PROCGEN_H
#define PROCGEN_H
#include <stdint.h>
/* Tudo que a interface mostra/toca e gerado aqui, em codigo, a partir de pre-definicoes (tabelas). Nada e lido de arquivo. */

/* ---- icones: 64x64, 8 bits de cobertura (0..255), atlas 512x256 ---- */
#define ICON_CELL 64
#define ICON_ATLAS_W 512
#define ICON_ATLAS_H 256
enum { ICON_USER, ICON_SETTINGS, ICON_PHOTO, ICON_MUSIC, ICON_VIDEO, ICON_GAME, ICON_NETWORK,
       ICON_USB, ICON_MEMCARD, ICON_DISPLAY, ICON_SOUND, ICON_INFO, ICON_FOLDER, ICON_FILE,
       ICON_CROSS, ICON_CIRCLE, ICON_TRIANGLE, ICON_SQUARE, ICON_ARROW, ICON_THEME, ICON_DISC, ICON_DVD, ICON_APPS, ICON_COUNT };
void GenIconAtlas(uint8_t *atlas);          /* atlas: ICON_ATLAS_W*ICON_ATLAS_H bytes */

/* ---- fonte 5x8 (tabela) ampliada 3x e suavizada; atlas 256x256 ---- */
#define FONT_CELL_W 18
#define FONT_CELL_H 28
#define FONT_COLS 14
#define FONT_ATLAS_W 256
#define FONT_ATLAS_H 256
void GenFontAtlas(uint8_t *atlas);

/* ---- musica ambiente em loop (estereo 16 bits, 48 kHz) e efeitos ---- */
#define MUS_RATE 48000
#define MUS_SECS 24
#define MUS_FRAMES (MUS_RATE * MUS_SECS)
void GenMusic(int16_t *stereo, void (*progress)(int pct, void *u), void *u);
/* som de abertura (estereo, 48 kHz, 7 s): baseado na abertura antiga do PS3 (grave + harmonicos de A) */
#define INTRO_SECS 7
#define INTRO_FRAMES (MUS_RATE * INTRO_SECS)
void GenIntro(int16_t *stereo);
enum { SFX_MOVE, SFX_TICK, SFX_SELECT, SFX_BACK, SFX_ERROR, SFX_COUNT };
#define SFX_MAX 12000
int GenSfx(int id, int16_t *mono);          /* devolve o numero de amostras (<= SFX_MAX) */
#endif
