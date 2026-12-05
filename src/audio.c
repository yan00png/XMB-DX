#define NEWLIB_PORT_AWARE
#include <kernel.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <audsrv.h>
#include <sbv_patches.h>
#include "audio.h"

extern unsigned char libsd_irx[], audsrv_irx[];
extern unsigned int size_libsd_irx, size_audsrv_irx;

#define CH_FRAMES 1024
static int sOk, sMusicOn = 1, sModLibsd = -1, sModAudsrv = -1;
static int16_t *sMusic;                       /* MUS_FRAMES estereo */
static int16_t *sSfx[SFX_COUNT]; static int sSfxLen[SFX_COUNT];
static struct { int id, pos; } sVoice[4];
static int sPos;
static int16_t *sIntro; static int sIntroPos = -1;
static float sGain; static int sMusicStarted;
static int16_t sBuf[CH_FRAMES * 2] __attribute__((aligned(64)));

int AudioOk(void) { return sOk; }

int AudioInit(void)
{
    int ret = 0;
    SifInitRpc(0);
    sbv_patch_enable_lmb();
    int a = SifExecModuleBuffer(libsd_irx, size_libsd_irx, 0, NULL, &ret);
    int b = SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret);
    sModLibsd = a; sModAudsrv = b;
    if (a < 0 || b < 0) return 0;
    if (audsrv_init() != 0) return 0;
    audsrv_fmt_t fmt = { .freq = MUS_RATE, .bits = 16, .channels = 2 };
    if (audsrv_set_format(&fmt) != 0) return 0;
    audsrv_set_volume(MAX_VOLUME);
    sOk = 1;
    return 1;
}

void AudioBuild(void (*progress)(int, void *), void *u)
{
    sMusic = (int16_t *)memalign(64, MUS_FRAMES * 4);
    if (sMusic) GenMusic(sMusic, progress, u);
    sIntro = (int16_t *)memalign(64, INTRO_FRAMES * 4);
    if (sIntro) GenIntro(sIntro);
    for (int i = 0; i < SFX_COUNT; i++)
    {
        sSfx[i] = (int16_t *)memalign(64, SFX_MAX * 2);
        if (sSfx[i]) sSfxLen[i] = GenSfx(i, sSfx[i]);
    }
}

static int sSfxOn = 1;
void AudioSetSfx(int on) { sSfxOn = on; }
void AudioPlaySfx(int id)
{
    if (!sSfx[id] || !sSfxOn) return;
    for (int i = 0; i < 4; i++) if (!sVoice[i].id) { sVoice[i].id = id + 1; sVoice[i].pos = 0; return; }
}
void AudioPlayIntro(void) { if (sIntro) sIntroPos = 0; }
void AudioMusicStart(void) { sMusicStarted = 1; }
void AudioSetMusic(int on) { sMusicOn = on; }
void AudioSetVolume(int pct) { if (sOk) audsrv_set_volume(pct < 0 ? 0 : pct > 100 ? 100 : pct); }

static void Mix(void)
{
    for (int i = 0; i < CH_FRAMES; i++)
    {
        int l = 0, r = 0;
        if (sMusicStarted && sGain < 1.f) sGain += 1.f / 96000.f;   /* fade-in de 2 s */
        if (sMusic && sMusicOn && sMusicStarted) { l = (int)(sMusic[sPos * 2] * sGain); r = (int)(sMusic[sPos * 2 + 1] * sGain); }
        if (sIntroPos >= 0) { l += sIntro[sIntroPos * 2]; r += sIntro[sIntroPos * 2 + 1]; if (++sIntroPos >= INTRO_FRAMES) sIntroPos = -1; }
        if (++sPos >= MUS_FRAMES) sPos = 0;
        for (int v = 0; v < 4; v++)
            if (sVoice[v].id)
            {
                int id = sVoice[v].id - 1, s = sSfx[id][sVoice[v].pos];
                l += s; r += s;
                if (++sVoice[v].pos >= sSfxLen[id]) sVoice[v].id = 0;
            }
        sBuf[i * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        sBuf[i * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
}

void AudioUpdate(void)
{
    if (!sOk) return;
    int avail = audsrv_available();
    while (avail >= CH_FRAMES * 4)
    {
        Mix();
        audsrv_play_audio((const char *)sBuf, CH_FRAMES * 4);
        avail -= CH_FRAMES * 4;
    }
}

void AudioShutdown(int unloadIop)
{
    if (sOk) { audsrv_quit(); sOk = 0; }
    if (unloadIop)
    {
        int ret = 0;
        if (sModAudsrv >= 0) { SifStopModule(sModAudsrv, 0, NULL, &ret); SifUnloadModule(sModAudsrv); sModAudsrv = -1; }
        if (sModLibsd >= 0) { SifStopModule(sModLibsd, 0, NULL, &ret); SifUnloadModule(sModLibsd); sModLibsd = -1; }
    }
}
