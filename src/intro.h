#ifndef INTRO_H
#define INTRO_H
void IntroIdle(float t, const char *msg);   /* fase A: durante a preparacao (tela preta com luz respirando) */
void IntroRun(void);
void IntroRibbon(float t, float k, int r, int g, int b);   /* fita de fundo (tambem usada pela interface) */       /* fase B: abertura com som; termina com a interface ja revelada */
#endif
