/* Geracao procedural: icones (SDF), fonte (tabela 5x8), musica ambiente e efeitos sonoros.
 * C puro (sem SDK): compila no PC para teste (tools/host_test.c). */
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "procgen.h"

/* ================= ICONES ================= */
typedef struct { uint8_t op, a, b, c, d, e, f; } Sh;
enum { O_DISC, O_RING, O_RECT, O_FRAME, O_LINE, O_TRI, O_CUT = 0x80 };
#define DISC(x,y,r)          {O_DISC,x,y,r,0,0,0}
#define RING(x,y,r,w)        {O_RING,x,y,r,w,0,0}
#define RECT(x,y,w,h,r)      {O_RECT,x,y,w,h,r,0}
#define FRAME(x,y,w,h,r,t)   {O_FRAME,x,y,w,h,r,t}
#define LINE(a,b,c,d,w)      {O_LINE,a,b,c,d,w,0}
#define TRI(a,b,c,d,e,f)     {O_TRI,a,b,c,d,e,f}
#define cDISC(x,y,r)         {O_DISC|O_CUT,x,y,r,0,0,0}
#define cRECT(x,y,w,h,r)     {O_RECT|O_CUT,x,y,w,h,r,0}
#define cLINE(a,b,c,d,w)     {O_LINE|O_CUT,a,b,c,d,w,0}
#define cTRI(a,b,c,d,e,f)    {O_TRI|O_CUT,a,b,c,d,e,f}
#define END {255,0,0,0,0,0,0}

static const Sh kUser[]     = { DISC(32,20,11), RECT(12,36,40,24,12), END };
static const Sh kSettings[] = { FRAME(6,20,52,34,6,5), LINE(6,35,58,35,4), FRAME(22,9,20,15,4,4), RECT(28,31,8,9,2), END };
static const Sh kPhoto[]    = { FRAME(6,14,52,38,7,5), RING(32,33,10,5), RECT(42,19,10,5,2), END };
static const Sh kMusic[]    = { DISC(19,47,8), DISC(43,42,8), LINE(26,46,26,14,5), LINE(50,41,50,9,5), LINE(26,16,50,10,7), END };
static const Sh kVideo[]    = { FRAME(6,14,52,36,5,5), TRI(26,22,26,42,43,32), END };
static const Sh kGame[]     = { RECT(5,20,54,30,13), cRECT(16,32,14,5,2), cRECT(21,27,5,15,2),
                                cDISC(43,28,3), cDISC(43,41,3), cDISC(36,35,3), cDISC(50,35,3), END };
static const Sh kNetwork[]  = { RING(32,32,22,4), LINE(10,32,54,32,3), LINE(32,10,32,54,3), RING(32,32,11,3), END };
static const Sh kUsb[]      = { FRAME(22,6,20,22,3,4), RECT(28,10,3,6,1), RECT(34,10,3,6,1), RECT(26,28,12,8,0), LINE(32,36,32,58,6), END };
static const Sh kMemcard[]  = { RECT(14,6,36,52,5), cTRI(36,5,51,5,51,20), cRECT(20,38,4,14,1), cRECT(27,38,4,14,1),
                                cRECT(34,38,4,14,1), cRECT(41,38,4,14,1), cRECT(20,12,18,14,2), END };
static const Sh kDisplay[]  = { FRAME(6,10,52,34,5,5), LINE(32,44,32,54,5), LINE(18,54,46,54,5), END };
static const Sh kSound[]    = { RING(36,32,12,4), RING(36,32,21,4), cRECT(0,0,36,64,0),
                                RECT(8,24,10,16,2), TRI(16,24,34,10,34,54), TRI(16,24,34,54,16,40), END };
static const Sh kInfo[]     = { RING(32,32,24,5), DISC(32,19,4), LINE(32,28,32,46,6), END };
static const Sh kFolder[]   = { RECT(6,18,52,36,5), RECT(6,10,22,12,3), END };
static const Sh kFile[]     = { RECT(14,6,36,52,4), cTRI(36,5,51,5,51,20), TRI(38,6,50,18,38,18),
                                cLINE(20,30,44,30,3), cLINE(20,39,44,39,3), cLINE(20,48,36,48,3), END };
static const Sh kCross[]    = { RING(32,32,24,4), LINE(22,22,42,42,5), LINE(42,22,22,42,5), END };
static const Sh kCircle[]   = { RING(32,32,24,4), RING(32,32,10,5), END };
static const Sh kTriangle[] = { RING(32,32,24,4), LINE(32,18,44,40,4), LINE(44,40,20,40,4), LINE(20,40,32,18,4), END };
static const Sh kSquare[]   = { RING(32,32,24,4), FRAME(21,21,22,22,1,4), END };
static const Sh kArrow[]    = { LINE(24,12,44,32,6), LINE(44,32,24,52,6), END };
static const Sh kTheme[]    = { RING(32,32,24,5), DISC(21,29,4), DISC(32,19,4), DISC(43,29,4), DISC(32,43,5), END };

static const Sh kDisc[]     = { DISC(32,32,25), cDISC(32,32,7), {O_RING|O_CUT,32,32,16,2,0,0}, cLINE(44,16,52,24,3), END };

static const Sh kDvd[]      = { DISC(32,32,25), cDISC(32,32,9), {O_RING|O_CUT,32,32,15,2,0,0}, {O_RING|O_CUT,32,32,21,2,0,0}, DISC(32,32,4), END };

static const Sh kApps[]     = { RECT(8,8,22,22,6), RECT(34,8,22,22,6), RECT(8,34,22,22,6), RECT(34,34,22,22,6), END };

static const Sh *const kIcons[ICON_COUNT] = {
    kUser, kSettings, kPhoto, kMusic, kVideo, kGame, kNetwork, kUsb, kMemcard, kDisplay,
    kSound, kInfo, kFolder, kFile, kCross, kCircle, kTriangle, kSquare, kArrow, kTheme, kDisc, kDvd, kApps };

static float sdSeg(float x, float y, float ax, float ay, float bx, float by)
{
    float px = x - ax, py = y - ay, dx = bx - ax, dy = by - ay;
    float h = (px * dx + py * dy) / (dx * dx + dy * dy);
    if (h < 0) h = 0; if (h > 1) h = 1;
    float qx = px - dx * h, qy = py - dy * h;
    return sqrtf(qx * qx + qy * qy);
}
static float sdRRect(float x, float y, float rx, float ry, float rw, float rh, float r)
{
    float qx = fabsf(x - (rx + rw * 0.5f)) - (rw * 0.5f - r);
    float qy = fabsf(y - (ry + rh * 0.5f)) - (rh * 0.5f - r);
    float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    float in = qx > qy ? qx : qy; if (in > 0) in = 0;
    return sqrtf(ox * ox + oy * oy) + in - r;
}
static float sdTri(float x, float y, const float *v)
{
    float s = ((v[2] - v[0]) * (v[5] - v[1]) - (v[3] - v[1]) * (v[4] - v[0])) > 0 ? 1.f : -1.f;
    float m = 1e9f;
    for (int i = 0; i < 3; i++)
    {
        int j = (i + 1) % 3;
        float ex = v[j * 2] - v[i * 2], ey = v[j * 2 + 1] - v[i * 2 + 1];
        float len = sqrtf(ex * ex + ey * ey);
        float c = s * (ex * (y - v[i * 2 + 1]) - ey * (x - v[i * 2])) / len;
        if (c < m) m = c;
    }
    return -m;
}
static float Cov(float sd) { float c = 0.5f - sd; return c < 0 ? 0 : c > 1 ? 1 : c; }

static void RenderIcon(const Sh *sh, uint8_t *dst, int stride)
{
    static float cov[ICON_CELL * ICON_CELL];
    memset(cov, 0, sizeof cov);
    for (; sh->op != 255; sh++)
    {
        int cut = sh->op & O_CUT, op = sh->op & 0x7F;
        float a = sh->a, b = sh->b, c = sh->c, d = sh->d, e = sh->e, f = sh->f;
        float tri[6] = { a, b, c, d, e, f };
        float x0, x1, y0, y1;                      /* caixa da forma (+ folga de 2 px): o resto nao muda */
        switch (op)
        {
        case O_DISC: x0 = a - c; x1 = a + c; y0 = b - c; y1 = b + c; break;
        case O_RING: x0 = a - c - d; x1 = a + c + d; y0 = b - c - d; y1 = b + c + d; break;
        case O_RECT: case O_FRAME: x0 = a; x1 = a + c; y0 = b; y1 = b + d; break;
        case O_LINE: x0 = (a < c ? a : c) - e; x1 = (a > c ? a : c) + e; y0 = (b < d ? b : d) - e; y1 = (b > d ? b : d) + e; break;
        default: x0 = fminf(a, fminf(c, e)); x1 = fmaxf(a, fmaxf(c, e)); y0 = fminf(b, fminf(d, f)); y1 = fmaxf(b, fmaxf(d, f)); break;
        }
        int ix0 = (int)x0 - 2, ix1 = (int)x1 + 3, iy0 = (int)y0 - 2, iy1 = (int)y1 + 3;
        if (ix0 < 0) ix0 = 0; if (iy0 < 0) iy0 = 0; if (ix1 > ICON_CELL) ix1 = ICON_CELL; if (iy1 > ICON_CELL) iy1 = ICON_CELL;
        for (int py = iy0; py < iy1; py++)
            for (int px = ix0; px < ix1; px++)
            {
                float x = px + 0.5f, y = py + 0.5f, sd;
                switch (op)
                {
                case O_DISC:  sd = sqrtf((x - a) * (x - a) + (y - b) * (y - b)) - c; break;
                case O_RING:  sd = fabsf(sqrtf((x - a) * (x - a) + (y - b) * (y - b)) - c) - d * 0.5f; break;
                case O_RECT:  sd = sdRRect(x, y, a, b, c, d, e); break;
                case O_FRAME: sd = fabsf(sdRRect(x, y, a, b, c, d, e) + f * 0.5f) - f * 0.5f; break;
                case O_LINE:  sd = sdSeg(x, y, a, b, c, d) - e * 0.5f; break;
                default:      sd = sdTri(x, y, tri); break;
                }
                float k = Cov(sd), *p = &cov[py * ICON_CELL + px];
                if (cut) { float keep = 1.f - k; if (keep < *p) *p = keep; }
                else if (k > *p) *p = k;
            }
    }
    for (int y = 0; y < ICON_CELL; y++)
        for (int x = 0; x < ICON_CELL; x++) dst[y * stride + x] = (uint8_t)(cov[y * ICON_CELL + x] * 255.f + 0.5f);
}

void GenIconAtlas(uint8_t *atlas)
{
    memset(atlas, 0, ICON_ATLAS_W * ICON_ATLAS_H);
    for (int i = 0; i < ICON_COUNT; i++)
        RenderIcon(kIcons[i], atlas + (i / 8) * ICON_CELL * ICON_ATLAS_W + (i % 8) * ICON_CELL, ICON_ATLAS_W);
}

/* ================= FONTE (ASCII 32..126, 5 colunas x 8 linhas, bit0 = linha de cima) ================= */
static const uint8_t kFont[95][5] = {
{0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x56,0x20,0x50},{0x00,0x05,0x03,0x00,0x00},
{0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x2A,0x1C,0x7F,0x1C,0x2A},{0x08,0x08,0x3E,0x08,0x08},
{0x00,0x80,0x70,0x30,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x00,0x60,0x60,0x00},{0x20,0x10,0x08,0x04,0x02},
{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},
{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,0x09,0x07},
{0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0x00,0x00,0x14,0x00,0x00},{0x00,0x40,0x34,0x00,0x00},
{0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x59,0x09,0x06},
{0x3E,0x41,0x5D,0x59,0x4E},{0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
{0x7F,0x41,0x41,0x41,0x3E},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x41,0x51,0x73},
{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
{0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x1C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
{0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x26,0x49,0x49,0x49,0x32},
{0x03,0x01,0x7F,0x01,0x03},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
{0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x59,0x49,0x4D,0x43},{0x00,0x7F,0x41,0x41,0x41},
{0x02,0x04,0x08,0x10,0x20},{0x41,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
{0x00,0x03,0x07,0x08,0x00},{0x20,0x54,0x54,0x78,0x40},{0x7F,0x28,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x28},
{0x38,0x44,0x44,0x28,0x7F},{0x38,0x54,0x54,0x54,0x18},{0x00,0x08,0x7E,0x09,0x02},{0x18,0xA4,0xA4,0x9C,0x78},
{0x7F,0x08,0x04,0x04,0x78},{0x00,0x44,0x7D,0x40,0x00},{0x20,0x40,0x40,0x3D,0x00},{0x7F,0x10,0x28,0x44,0x00},
{0x00,0x41,0x7F,0x40,0x00},{0x7C,0x04,0x78,0x04,0x78},{0x7C,0x08,0x04,0x04,0x78},{0x38,0x44,0x44,0x44,0x38},
{0xFC,0x18,0x24,0x24,0x18},{0x18,0x24,0x24,0x18,0xFC},{0x7C,0x08,0x04,0x04,0x08},{0x48,0x54,0x54,0x54,0x24},
{0x04,0x04,0x3F,0x44,0x24},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
{0x44,0x28,0x10,0x28,0x44},{0x4C,0x90,0x90,0x90,0x7C},{0x44,0x64,0x54,0x4C,0x44},{0x00,0x08,0x36,0x41,0x00},
{0x00,0x00,0x77,0x00,0x00},{0x00,0x41,0x36,0x08,0x00},{0x02,0x01,0x02,0x04,0x02}};

void GenFontAtlas(uint8_t *atlas)
{
    static uint8_t tmp[FONT_ATLAS_W * FONT_ATLAS_H];
    memset(tmp, 0, sizeof tmp);
    for (int g = 0; g < 95; g++)
    {
        int ox = (g % FONT_COLS) * FONT_CELL_W + 1, oy = (g / FONT_COLS) * FONT_CELL_H + 2;
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 8; r++)
                if (kFont[g][c] & (1 << r))
                    for (int dy = 0; dy < 3; dy++)
                        for (int dx = 0; dx < 3; dx++) tmp[(oy + r * 3 + dy) * FONT_ATLAS_W + ox + c * 3 + dx] = 255;
    }
    /* suaviza (blur 3x3) e reforca um pouco: cantos arredondados em vez de blocos */
    for (int y = 1; y < FONT_ATLAS_H - 1; y++)
        for (int x = 1; x < FONT_ATLAS_W - 1; x++)
        {
            int s = 0;
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) s += tmp[(y + j) * FONT_ATLAS_W + x + i] * ((i == 0 && j == 0) ? 2 : 1);
            s = s * 13 / 100;   /* soma de pesos = 10; ganho de 1,3 */
            atlas[y * FONT_ATLAS_W + x] = s > 255 ? 255 : s;
        }
}

/* ================= MUSICA =================
 * Otimizada para o EE (sem FPU de dupla precisao, libm lenta): tudo e renderizado a 12 kHz (1/4 da taxa final) com
 * fase em inteiro de 32 bits (tabela de seno sem floorf), envelope calculado a cada 32 amostras e interpolado,
 * indice circular sem '%'. No fim sobe para 48 kHz por interpolacao linear. */
#define LDIV 4
#define LRATE (MUS_RATE / LDIV)
#define LFR (MUS_FRAMES / LDIV)
#define BLK 32
static float sTab[4096];
static void InitTab(void) { static int ok; if (ok) return; ok = 1; for (int i = 0; i < 4096; i++) sTab[i] = sinf(i * 6.2831853f / 4096.f); }
static float MidiHz(int m) { return 440.f * powf(2.f, (m - 69) / 12.f); }
static float Smooth(float x) { if (x <= 0) return 0; if (x >= 1) return 1; return x * x * (3.f - 2.f * x); }

static const int kChord[4][5] = {          /* Dmaj9 | Bm9 | Gmaj9 | Asus4 (loop em D maior) */
    {38, 57, 61, 66, 76}, {47, 57, 62, 66, 73}, {43, 59, 62, 66, 69}, {45, 57, 62, 64, 69} };
static const int kScale[6] = { 74, 76, 78, 81, 83, 86 };   /* pentatonica de D maior */

static float Env(float t, float dur, float att, float rel, float decay)
{
    float e = 1.f;
    if (att > 0) e = Smooth(t / att);
    if (rel > 0) { float r = Smooth((dur - t) / rel); if (r < e) e = r; }
    if (decay > 0) e *= expf(-t * decay);
    return e;
}

/* soma uma nota (parciais 1, 2 e 3) no buffer circular de baixa taxa */
static void AddNote(float *L, float *R, float t0, float dur, float hz, float amp, float pan,
                    float att, float rel, float decay, const float *part, float trem, float td)
{
    int n = (int)(dur * LRATE);
    int k = (int)(t0 * LRATE) % LFR; if (k < 0) k += LFR;
    float gl = amp * (1.f - 0.5f * pan), gr = amp * (1.f + 0.5f * pan);
    uint32_t ph = 0, inc = (uint32_t)(hz / LRATE * 4294967296.0f);
    float p1 = part[0], p2 = part[1], p3 = part[2];
    for (int b = 0; b < n; b += BLK)
    {
        int m = n - b < BLK ? n - b : BLK;
        float e = Env((float)b / LRATE, dur, att, rel, decay), e1 = Env((float)(b + m) / LRATE, dur, att, rel, decay);
        if (trem > 0.f)   /* tremolo (cintilacao dos harmonicos) */
        {
            e *= 1.f + td * sinf(6.2831853f * trem * ((float)b / LRATE));
            e1 *= 1.f + td * sinf(6.2831853f * trem * ((float)(b + m) / LRATE));
        }
        float de = (e1 - e) / m;
        for (int j = 0; j < m; j++, ph += inc, e += de)
        {
            float s = (sTab[ph >> 20] * p1 + sTab[(ph * 2u) >> 20] * p2 + sTab[(ph * 3u) >> 20] * p3) * e;
            L[k] += s * gl; R[k] += s * gr;
            if (++k >= LFR) k = 0;
        }
    }
}

void GenMusic(int16_t *out, void (*progress)(int, void *), void *u)
{
    InitTab();
    float *L = (float *)calloc(LFR, sizeof(float)), *R = (float *)calloc(LFR, sizeof(float));
    if (!L || !R) { free(L); free(R); memset(out, 0, MUS_FRAMES * 4); return; }
    static const float padPart[3] = { 1.0f, 0.30f, 0.10f };
    static const float pan[5] = { 0.f, -0.6f, 0.5f, -0.3f, 0.7f };
    for (int c = 0; c < 4; c++)                                    /* pad: acordes longos que se sobrepoem */
    {
        for (int k = 0; k < 5; k++)
            AddNote(L, R, c * 6.f - 1.f, 8.5f, MidiHz(kChord[c][k]), k == 0 ? 0.11f : 0.075f, pan[k], 2.0f, 2.5f, 0.f, padPart, 0.f, 0.f);
        if (progress) progress((c + 1) * 12, u);
    }
    static const float belPart[3] = { 1.0f, 0.28f, 0.09f };
    unsigned seed = 7;
    for (int b = 0; b < 20; b++)                                   /* sinos esparsos (sequencia fixa) */
    {
        seed = seed * 1664525u + 1013904223u;
        int note = kScale[(seed >> 16) % 6];
        float pn = (((seed >> 8) & 255) / 255.f) * 1.6f - 0.8f;
        float amp = 0.05f + 0.05f * (((seed >> 4) & 15) / 15.f);
        AddNote(L, R, b * 1.2f + ((seed >> 20) & 7) * 0.06f, 4.f, MidiHz(note), amp, pn, 0.004f, 0.f, 1.5f, belPart, 0.f, 0.f);
        if (progress && (b % 5) == 4) progress(48 + (b + 1) * 2, u);
    }
    /* eco/reverb simples: duas realimentacoes cruzadas (L<-R, R<-L) */
    const int d1 = (int)(0.29f * LRATE), d2 = (int)(0.43f * LRATE);
    for (int i = 0; i < LFR; i++)
    {
        int a = i - d1; if (a < 0) a += LFR;
        int b = i - d2; if (b < 0) b += LFR;
        L[i] += 0.32f * R[a];
        R[i] += 0.32f * L[b];
    }
    if (progress) progress(94, u);
    float pk = 1e-6f;
    for (int i = 0; i < LFR; i++) { float a = fabsf(L[i]), b = fabsf(R[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
    float g = 0.55f * 32767.f / pk, q = 1.f / LDIV;
    int16_t *o = out;
    for (int i = 0; i < LFR; i++)                                  /* sobe para 48 kHz (interpolacao linear) */
    {
        int n = i + 1 >= LFR ? 0 : i + 1;
        float l0 = L[i] * g, r0 = R[i] * g, dl = (L[n] * g - l0) * q, dr = (R[n] * g - r0) * q;
        for (int j = 0; j < LDIV; j++, o += 2) { o[0] = (int16_t)(l0 + dl * j); o[1] = (int16_t)(r0 + dr * j); }
    }
    free(L); free(R);
    if (progress) progress(100, u);
}

/* Som de abertura modelado na analise do audio do boot antigo do PS3 (pre 3.00): grave profundo (A1/A2) que cresce em ~1,3 s,
 * escada de harmonicos de A (440/660/880/1320 Hz) com cintilacao (tremolo ~8-11 Hz), D4 entrando no meio, um segundo
 * pico grave perto de 4 s e cauda que some por volta de 6,5 s. */
void GenIntro(int16_t *out)
{
    InitTab();
    float *L = (float *)calloc(LFR, sizeof(float)), *R = (float *)calloc(LFR, sizeof(float));   /* so os primeiros 7 s sao usados */
    if (!L || !R) { free(L); free(R); memset(out, 0, INTRO_FRAMES * 4); return; }
    static const float drone[3] = { 1.0f, 0.45f, 0.22f }, pure[3] = { 1.0f, 0.18f, 0.05f }, hv[3] = { 1.0f, 0.4f, 0.15f };
    AddNote(L, R, 0.45f, 6.2f, 55.0f,  0.20f,  0.0f, 0.9f, 4.0f, 0.f, drone, 0.f, 0.f);       /* A1 */
    AddNote(L, R, 0.45f, 6.2f, 57.0f,  0.10f,  0.4f, 1.0f, 4.0f, 0.f, pure, 0.f, 0.f);        /* A1 desafinado: batimento = ronco */
    AddNote(L, R, 0.5f, 6.1f, 110.0f, 0.17f, -0.2f, 0.8f, 4.0f, 0.f, drone, 0.f, 0.f);       /* A2 */
    AddNote(L, R, 0.7f, 5.8f, 220.0f, 0.08f,  0.3f, 0.9f, 3.8f, 0.f, hv, 0.f, 0.f);          /* A3 */
    AddNote(L, R, 0.6f, 5.6f, 440.0f, 0.075f, -0.4f, 0.8f, 3.6f, 0.f, pure, 9.0f, 0.35f);    /* escada de harmonicos com cintilacao */
    AddNote(L, R, 1.0f, 5.0f, 660.0f, 0.045f, 0.5f, 0.9f, 3.2f, 0.f, pure, 7.5f, 0.40f);
    AddNote(L, R, 0.8f, 5.2f, 880.0f, 0.045f, -0.5f, 0.8f, 3.4f, 0.f, pure, 8.5f, 0.40f);
    AddNote(L, R, 1.2f, 4.6f, 1320.0f, 0.025f, 0.3f, 0.8f, 3.0f, 0.f, pure, 11.0f, 0.45f);
    AddNote(L, R, 2.6f, 4.0f, 293.66f, 0.06f, 0.0f, 1.2f, 2.8f, 0.f, hv, 0.f, 0.f);          /* D4: cor do acorde (A-D-E) */
    AddNote(L, R, 3.4f, 1.4f, 55.0f,  0.06f, 0.0f, 0.5f, 0.7f, 0.f, drone, 0.f, 0.f);        /* segundo pico grave (~4 s) */
    float pk = 1e-6f;
    for (int i = 0; i < INTRO_SECS * LRATE; i++) { float a = fabsf(L[i]), b = fabsf(R[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
    float g = 0.6f * 32767.f / pk, q = 1.f / LDIV;
    int16_t *o = out;
    for (int i = 0; i < INTRO_SECS * LRATE; i++)
    {
        int n = i + 1;
        float l0 = L[i] * g, r0 = R[i] * g, dl = (L[n] * g - l0) * q, dr = (R[n] * g - r0) * q;
        for (int j = 0; j < LDIV; j++, o += 2) { o[0] = (int16_t)(l0 + dl * j); o[1] = (int16_t)(r0 + dr * j); }
    }
    free(L); free(R);
}

/* ================= EFEITOS ================= */
static int Tone(int16_t *o, int at, float hz, float ms, float decay, float amp)
{
    int n = (int)(ms * 0.001f * MUS_RATE);
    for (int i = 0; i < n && at + i < SFX_MAX; i++)
    {
        float t = (float)i / MUS_RATE, e = expf(-t * decay) * Smooth(t * 800.f);
        float s = sinf(6.2831853f * hz * t) + 0.35f * sinf(6.2831853f * hz * 2.f * t);
        int v = o[at + i] + (int)(s * e * amp * 32767.f);
        o[at + i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    return at + n;
}
int GenSfx(int id, int16_t *o)
{
    memset(o, 0, SFX_MAX * sizeof(int16_t));
    switch (id)
    {
    case SFX_MOVE:   Tone(o, 0, 1250.f, 70.f, 55.f, 0.16f); return 3400;
    case SFX_TICK:   Tone(o, 0, 1800.f, 45.f, 80.f, 0.10f); return 2200;
    case SFX_SELECT: Tone(o, 0, 880.f, 90.f, 22.f, 0.18f); Tone(o, 2400, 1320.f, 140.f, 20.f, 0.18f); return 9500;
    case SFX_BACK:   Tone(o, 0, 660.f, 90.f, 24.f, 0.16f); Tone(o, 2400, 440.f, 130.f, 22.f, 0.16f); return 8800;
    default:         Tone(o, 0, 170.f, 160.f, 14.f, 0.22f); return 8000;
    }
}
