#ifndef INPUT_H
#define INPUT_H
enum { IN_UP = 1, IN_DOWN = 2, IN_LEFT = 4, IN_RIGHT = 8, IN_CROSS = 16, IN_CIRCLE = 32,
       IN_TRIANGLE = 64, IN_SQUARE = 128, IN_START = 256, IN_SELECT = 512, IN_L1 = 1024, IN_R1 = 2048 };
void InputInit(void);
void InputShutdown(int unloadIop);
unsigned InputPoll(void);   /* botoes recem-apertados (com repeticao nas direcoes) */
#endif
