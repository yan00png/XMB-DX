#ifndef AUDIO_H
#define AUDIO_H
#include "procgen.h"
int  AudioInit(void);                                   /* carrega libsd/audsrv; 0 se falhar (a interface segue muda) */
void AudioBuild(void (*progress)(int pct, void *u), void *u);   /* gera musica e efeitos (antes da interface) */
void AudioUpdate(void);                                 /* chamar todo quadro: alimenta o audsrv */
void AudioPlaySfx(int id);
void AudioSetSfx(int on);          /* sons de navegacao (menu) ligados/desligados */
void AudioPlayIntro(void);        /* toca o som de abertura gerado */
void AudioMusicStart(void);       /* a musica ambiente entra com fade-in */
void AudioSetMusic(int on);
void AudioSetVolume(int pct);
int  AudioOk(void);
void AudioShutdown(int unloadIop);   /* unloadIop = 1: descarrega audsrv/libsd do IOP (usado ao lancar o Ember sem reiniciar o IOP) */
#endif
