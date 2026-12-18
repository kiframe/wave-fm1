/* SPDX-License-Identifier: GPL-3.0-only */
/* The WAVE drum kits: kick, snare and hat made from the wavetables. Each is a piece out of six (wx.d WD_PICK: the kit's
 * own or another one's), with its knobs. One oscillator over the frames of a table with a pitch that falls, noise, a
 * resonant filter with its own envelope, a drive. The envelopes run at the control rate and are ramped. The other
 * lanes of the kit are a SLOOP synthesised kit's (WD_BASE). */
#include "felucca_wdrum.h"                         /* WD_TAB (tools/gen_wave_drums.py) */
#define WD_KITS 6u
enum { WT_NEON, WT_METAL, WT_PLIEGUE, WT_LATA, WT_ORGANO };
typedef struct {
    char name[8];
    uint8_t tab, mode;                             /* mode 1: claps, 2: a soft start (the shaker) */
    uint16_t f, s;                                 /* Hz: where the pitch ends, what it falls from above it */
    uint8_t r, d10x;                               /* how fast it falls; the decay (1/s x 2) */
    uint8_t noise, color, warp, cut, move, drive;  /* 0..127 */
    uint8_t world, img;                            /* the screen: its colour */
} wpiece_t;
static const wpiece_t WD_PZ[3][WD_KITS] = {
    {{"SCROLL", WT_METAL, 0, 48, 200, 40, 14, 0, 44, 25, 102, 64, 38, 0, 0}, {"GALPON", WT_METAL, 0, 46, 170, 32, 12, 0, 38, 13, 108, 51, 38, 1, 0},
     {"LATEX", WT_LATA, 0, 44, 620, 24, 8, 0, 76, 38, 114, 102, 38, 2, 0}, {"HUMO", WT_ORGANO, 0, 41, 110, 20, 5, 0, 13, 0, 76, 38, 38, 0, 0},
     {"HIERRO", WT_PLIEGUE, 0, 50, 900, 58, 15, 0, 64, 25, 114, 89, 38, 1, 0}, {"SECO", WT_NEON, 0, 60, 260, 52, 26, 0, 38, 13, 89, 51, 38, 2, 0}},
    {{"SCROLL", WT_METAL, 0, 108, 90, 30, 30, 76, 44, 25, 102, 64, 38, 0, 0}, {"GALPON", WT_METAL, 0, 126, 50, 30, 34, 99, 38, 13, 108, 51, 51, 1, 0},
     {"LATEX", WT_LATA, 0, 540, 1500, 30, 26, 28, 76, 38, 114, 102, 25, 2, 0}, {"PALMAS", WT_METAL, 1, 700, 0, 1, 32, 123, 51, 25, 108, 25, 38, 0, 0},
     {"ARO", WT_LATA, 0, 820, 400, 90, 84, 10, 25, 13, 114, 76, 25, 1, 0}, {"GOLPE", WT_PLIEGUE, 0, 125, 130, 24, 18, 64, 64, 25, 95, 64, 76, 2, 0}},
    {{"SCROLL", WT_METAL, 0, 3100, 0, 1, 60, 95, 44, 25, 102, 64, 0, 0, 0}, {"GALPON", WT_METAL, 0, 3100, 0, 1, 60, 95, 38, 13, 108, 51, 0, 1, 0},
     {"LATEX", WT_LATA, 0, 3100, 0, 1, 60, 95, 76, 38, 114, 102, 0, 2, 0}, {"ABIERTO", WT_LATA, 0, 3400, 0, 1, 16, 89, 89, 25, 114, 38, 0, 0, 0},
     {"CHAPA", WT_LATA, 0, 5200, 0, 1, 34, 32, 114, 13, 121, 51, 0, 1, 0}, {"SHAKER", WT_METAL, 2, 2600, 0, 1, 48, 123, 38, 25, 108, 25, 0, 2, 0}},
};
static const uint8_t WD_BASE[WD_KITS] = {5, 1, 0, 0, 12, 1};                         /* DS_KITS: the rest of the sounds */
static const uint8_t WD_WORLD[WD_KITS] = {0, 1, 2, 0, 1, 2};
static uint8_t wd_hit[3];                                        /* the screen: a piece sounded (0..255, fading there) */
typedef struct {
    const int16_t (*tab)[496];
    uint32_t ph, inc, dinc;
    uint32_t k_r, k_d, k_f, k_m;                 /* per-block factors Q16: pitch, level, filter, colour */
    int32_t er, ea, ef, em;                      /* their envelopes, Q15 */
    uint32_t f0, fs;                             /* Hz Q4: the end, the fall */
    uint32_t t, att, hold;                       /* samples */
    int32_t a, a_to, gain;
    int32_t color, move, cut, fenv, s0, s1, rnd;
    uint8_t lane, mode, warp, noise, res, drive, cutmax;
} wdv_t;
static wdv_t wdv[NDRUM];
/* e^-(x x CTL / FS), x in 1/16 per second: Q16 */
static uint32_t wd_k(uint32_t x16)
{
    uint32_t x = (uint32_t)(((uint64_t)x16 * CTL * 4096u) / FS), y = (x * x) >> 17, z = (y * x) / (3u * 65536u);      /* Q16: x, x^2/2, x^3/6 */
    return x > 58000u ? 1000u : 65536u - x + y - z;
}
static uint32_t wd_pow(int32_t p192) { return pow2_q16(clamp(p192, -1536, 2047)); }  /* 2^(p / 192), Q16 */
static int wd_lane(uint32_t note)                                /* 0 kick, 1 snare, 2 hat, -1 another sound */
{
    return note == 35u || note == 36u ? 0 : note == 38u || note == 40u ? 1 : note == 42u || note == 44u || note == 46u ? 2 : -1;
}
static const wpiece_t *wd_piece(uint32_t kit, uint32_t l)
{
    uint32_t k = wx.d[l][WD_PICK];
    return &WD_PZ[l][k && k <= WD_KITS ? k - 1u : kit % WD_KITS];
}
static void wd_on(wdv_t *s, uint32_t kit, uint32_t l, uint32_t note, uint32_t vel, int32_t tune16, int32_t dec)
{
    const wpiece_t *z = wd_piece(kit, l);
    const uint8_t *k = wx.d[l];
    uint32_t mf = wd_pow(((int32_t)k[WD_TUNE] - 64) * 3 + tune16), d;
    static const uint16_t LV[3] = {23000, 22000, 22000};
    memset(s, 0, sizeof *s);
    s->tab = WD_TAB[z->tab], s->lane = (uint8_t)l, s->mode = z->mode;
    s->f0 = (uint32_t)(((uint64_t)z->f * 16u * mf) >> 16);
    s->fs = (uint32_t)(((((uint64_t)z->s * 16u * mf) >> 16) * wd_pow(((int32_t)k[WD_FALL] - 64) * 6)) >> 16);
    s->k_r = wd_k(z->r * 16u);
    d = (uint32_t)(((uint64_t)z->d10x * 8u * wd_pow((64 - (int32_t)k[WD_DEC]) * 6 - dec * 72)) >> 16);
    if (note == 46u)
        d /= 4u;
    s->k_d = wd_k(d ? d : 1u);
    s->k_f = wv_fk(k[WD_FDEC]);
    s->k_m = wd_k(16u * 16u);
    s->er = s->ef = s->em = 32767;
    s->att = 44u + (uint32_t)k[WD_ATK] * k[WD_ATK] * 5292u / 16129u;                 /* 1 .. 121 ms */
    s->hold = (uint32_t)k[WD_HOLD] * k[WD_HOLD] * 15435u / 16129u;                   /* .. 350 ms */
    s->ea = 32767;
    s->gain = (int32_t)((uint32_t)LV[l] * vel / 127u * k[WD_LEVEL] / 102u);
    s->color = clamp((int32_t)z->color + k[WD_COLOR] - 64, 0, 127), s->move = z->move;
    s->cut = clamp(14 + ((int32_t)z->cut + ((int32_t)k[WD_CUT] - 64) * 2) * 115 / 127, 8, 127), s->cutmax = l ? 127 : 89;
    s->fenv = k[WD_FENV], s->res = k[WD_RES];
    s->warp = z->warp, s->noise = z->noise, s->drive = z->drive;
    s->rnd = (int32_t)(0x9E3779B9u ^ (note * 2654435761u) ^ (uint32_t)drums_age());
    s->inc = (s->f0 + s->fs) * 6087u;
    wd_hit[l] = 255;
}
/* n (<= CTL) samples; 0 when it ended */
static int wd_render(wdv_t *s, int32_t *out, uint32_t n)
{
    uint32_t inc1, l = 0, i, sh, mask, w = 32768u + (uint32_t)s->warp * 220u, k0, k1, ph = s->ph, inc, f0, f1, fx, o = 0, x;
    int32_t pos, cut, a, da, a1, nz = s->noise * 258, dry = 32767 - nz, s0 = s->s0, s1 = s->s1, dr;
    const int16_t *A, *B;
    tsvf_t c;
    s->er = (int32_t)(((uint32_t)s->er * s->k_r) >> 16);
    inc1 = s->f0 + ((s->fs * (uint32_t)(s->er >> 3)) >> 12);
    inc1 = inc1 > 320000u ? 320000u * 6087u : inc1 * 6087u;
    inc = s->inc;
    /* the level at the end of the block */
    if (s->mode == 1u && s->t < 1323u)                           /* the claps: three bursts of 10 ms */
        s->ea = s->t % 441u < CTL ? 32767 : (int32_t)(((uint32_t)s->ea * 55860u) >> 16);
    else if (s->t >= s->hold + (s->mode == 1u ? 1323u : 0u))
        s->ea = (int32_t)(((uint32_t)(s->t < 1323u + CTL && s->mode == 1u ? 32767 : s->ea) * s->k_d) >> 16);
    a1 = s->ea;
    if (s->mode == 2u && s->t < 800u)
        a1 = a1 * (int32_t)(s->t + CTL) / 832;
    if (s->t < s->att)
        a1 = a1 * (int32_t)(s->t + n) / (int32_t)(s->att + CTL);       /* (att <= 5336: in 32 bits) */
    a1 = mulq15(a1, s->gain);
    a = s->a, da = (a1 - a) >> CTL_LOG2;
    s->em = (int32_t)(((uint32_t)s->em * s->k_m) >> 16);
    pos = clamp((s->color << 8) + mulq15(s->em, s->move * 205), 0, 127 << 8);
    x = (uint32_t)s->fenv * (uint32_t)(s->ef >> 7) * 8u / 127u + 256u;
    while (x >= 512u)
        x >>= 1, o++;
    cut = clamp((s->cut << 8) + (int32_t)(o * 3590u + (x - 256u) * 14u), 0, (int32_t)s->cutmax << 8);
    s->ef = (int32_t)(((uint32_t)s->ef * s->k_f) >> 16);
    tsvf_coef(&c, cut, s->res);
    x = (uint32_t)pos * 4u / 127u, f0 = x >> 8, fx = x & 255u, f1 = f0 < 4u ? f0 + 1u : 4u;
    while (l < 4u && (inc > inc1 ? inc : inc1) > (0x73333333u >> (6u - l)))
        l++;
    A = s->tab[f0] + WV_OFF[l], B = s->tab[f1] + WV_OFF[l];
    sh = 8u + l, mask = (256u >> l) - 1u;
    k0 = (32768u << 15) / w, k1 = (32768u << 15) / (65536u - w);
    dr = s->lane ? 16 + s->drive * 48 / 127 : 35;                /* x16: 1 + 3 DRIVE, the kick 2.2 */
    for (i = 0; i < n; i++) {
        uint32_t u = ph >> 16, j, r;
        int32_t y0, y1, y;
        u = u < w ? (u * k0) >> 15 : 32768u + (((u - w) * k1) >> 15);
        j = (u >> sh) & mask, r = (u << (16u - sh)) & 0xFFFFu;
        y0 = A[j] + (int32_t)(((A[(j + 1u) & mask] - A[j]) * (int32_t)(r >> 2)) >> 14);
        y1 = B[j] + (int32_t)(((B[(j + 1u) & mask] - B[j]) * (int32_t)(r >> 2)) >> 14);
        y = y0 + (((y1 - y0) * (int32_t)fx) >> 8);
        ph += inc + (uint32_t)(((int32_t)(inc1 - inc) >> CTL_LOG2) * (int32_t)i);
        if (nz)
            y = mulq15(y, dry) + mulq15(((int32_t)noise32(&s->rnd) >> 17) * 17 / 32, nz);
        y1 = clamp(tsvf_lp(&c, y, &s0, &s1), -60000, 60000);
        y = s->lane == 2u ? y - y1 * 5 / 8 : softclip((y1 * dr) >> 3);
        out[i] = mulq15(clamp(y, -32767, 32767), a) * 2;
        a += da;
    }
    s->ph = ph, s->inc = inc1, s->a = a1, s->s0 = s0, s->s1 = s1;
    s->t += n;
    return s->t < s->hold + 2000u || s->ea > 12;
}
