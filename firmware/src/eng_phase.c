/* SPDX-License-Identifier: GPL-3.0-only */
/* WAVE (prototype, in PHASE's slot): 8 frames a table, band-limited copies per octave (256/64 harmonics ... 16/4)
 * built in the part's engine arena by the main loop (wv_service), POS sweeps them, WARP bends the phase,
 * a second oscillator (DTN), a resonant low-pass, drive. */
#include "felucca_wt.h"
#include "wx.h"
#define WV_NF 8u
#define WV_PTS 496u                              /* 256 + 128 + 64 + 32 + 16 */
static const uint16_t WV_OFF[5] = {0, 256, 384, 448, 480};
typedef struct { uint8_t have, frame, tab, pos;   /* pos: where the last voice read, 0..127 (the screen) */
                 int16_t w[WV_NF][WV_PTS]; } wv_part_t;
static void *eng_arena_of(const track_t *t, uint32_t eng);
#define WV_ENG 2u
static void wv_frame(wv_part_t *a, uint32_t tab, uint32_t f)      /* one frame, every octave: additive */
{
    const int8_t (*sp)[2] = WV_SPEC[tab][f];
    uint32_t l, i, h;
    int32_t pk = 1;
    for (l = 0; l < 5u; l++) {
        uint32_t len = 256u >> l, nh = 64u >> l;
        int16_t *d = a->w[f] + WV_OFF[l];
        for (i = 0; i < len; i++) {
            int32_t s = 0;
            for (h = 0; h < nh; h++) {
                int32_t g = sp[h][0];
                if (!g)
                    continue;
                g = g < 0 ? -g * g : g * g;
                s += (g * (sine_i(((i * (h + 1u)) << (24u + l)) + ((uint32_t)(uint8_t)sp[h][1] << 24)) >> 3)) >> 14;
            }
            if (!l && (s > pk || -s > pk))
                pk = s < 0 ? -s : s;
            d[i] = (int16_t)clamp(s, -32767, 32767);
        }
    }
    for (i = 0; i < WV_PTS; i++)
        a->w[f][i] = (int16_t)clamp(a->w[f][i] * 14000 / pk, -32767, 32767);
}
static void wv_service(track_t *t)               /* main loop: a frame at a time */
{
    wv_part_t *a = eng_arena_of(t, WV_ENG);
    uint32_t tab = (uint32_t)t->p[P_E0] % WV_NT;
    if (!a || a->have == tab + 1u)
        return;
    if (a->tab != tab)                           /* changed half way: from the first frame again */
        a->tab = (uint8_t)tab, a->frame = 0, a->have = 0;
    wv_frame(a, tab, a->frame);
    if (++a->frame >= WV_NF)
        a->frame = 0, a->have = (uint8_t)(tab + 1u);
}
static void wv_block(track_t *t) { (void)eng_arena_of(t, WV_ENG); }   /* the arena is its own before a note */
static void phase_note_on(track_t *t, voice_t *v)
{
    (void)t;
    v->s[0] = v->s[1] = 0;
    v->s[2] = 32767;                             /* the filter's own envelope (ENV, page 2) */
}
/* the envelope's factor a block: e^(-0.726 ms / T), T = 16.7 ms .. 2.1 s (2^(7 DECAY)) */
static uint32_t wv_fk(uint32_t d)
{
    static const uint16_t K[9] = {62744, 63999, 64693, 65075, 65284, 65399, 65461, 65495, 65514};
    uint32_t i = d >> 4;
    return K[i] + (((uint32_t)(K[i + 1u] - K[i]) * (d & 15u)) >> 4);
}
static void phase_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    wv_part_t *a = eng_arena_of(t, WV_ENG);
    int32_t pos = clamp((p[P_E1] << 8) + m->shape - (64 << 8) + mulq15(m->envq15, p[P_E4] * 256), 0, 127 << 8);
    int32_t cut = clamp((p[P_E5] << 8) + m->cutoff, 0, 127 << 8), drv = 4096 + p[P_E7] * 160, det = p[P_E3];
    uint32_t fp = (uint32_t)pos * 7u / 127u, f0 = fp >> 8, fx = fp & 255u, f1 = f0 < 7u ? f0 + 1u : 7u, l = 0, i;
    uint32_t inc = m->inc, inc2, ph0 = v->ph[0], ph1 = v->ph[1], sh, mask, w = 32768u + (uint32_t)p[P_E2] * 220u, k0, k1;
    const int16_t *A, *B;
    int32_t s0 = v->s[0], s1 = v->s[1];
    tsvf_t c;
    {                                            /* cutoff x (1 + 8 AMOUNT e^-t): in CUT's steps, 14 an octave */
        const uint8_t *fe = &wx.r[(uint32_t)(t - trk) & 3u][WX_FENV];
        uint32_t x = (uint32_t)fe[0] * (uint32_t)(v->s[2] >> 7) * 8u / 127u + 256u, o = 0;      /* Q8: 1 .. 9 */
        while (x >= 512u)
            x >>= 1, o++;
        cut = clamp(cut + (int32_t)(o * 3590u + (x - 256u) * 14u), 0, 127 << 8);
        v->s[2] = (int32_t)(((uint32_t)v->s[2] * wv_fk(fe[1])) >> 16);
    }
    if (!a)
        return;
#ifdef WV_HOST
    while (a->have != (uint32_t)p[P_E0] % WV_NT + 1u)
        wv_service(t);
#endif
    if (a->have != (uint32_t)p[P_E0] % WV_NT + 1u)
        return;
    while (l < 4u && inc > (0x73333333u >> (6u - l)))             /* top harmonic under 0.45 fs */
        l++;
    a->pos = (uint8_t)(pos >> 8);
    A = a->w[f0] + WV_OFF[l], B = a->w[f1] + WV_OFF[l];
    sh = 8u + l, mask = (256u >> l) - 1u;
    k0 = (32768u << 15) / w, k1 = (32768u << 15) / (65536u - w);  /* WARP: the two slopes */
    inc2 = pitch_inc((uint32_t)clamp(m->pitch16 + (det >> 4), 0, 2047));
    tsvf_coef(&c, cut, p[P_E6]);
    for (i = 0; i < n; i++) {
        int32_t s = 0, o;
        for (o = 0; o < (det ? 2 : 1); o++) {
            uint32_t x = (o ? ph1 : ph0) >> 16, j, r;
            int32_t y0, y1;
            x = x < w ? (x * k0) >> 15 : 32768u + (((x - w) * k1) >> 15);
            j = (x >> sh) & mask, r = (x << (16u - sh)) & 0xFFFFu;
            y0 = A[j] + (int32_t)(((A[(j + 1u) & mask] - A[j]) * (int32_t)(r >> 2)) >> 14);
            y1 = B[j] + (int32_t)(((B[(j + 1u) & mask] - B[j]) * (int32_t)(r >> 2)) >> 14);
            s += y0 + (((y1 - y0) * (int32_t)fx) >> 8);
        }
        if (det)
            s >>= 1;
        ph0 += inc, ph1 += inc2;
        s = softclip((clamp(tsvf_lp(&c, s, &s0, &s1), -60000, 60000) >> 2) * (drv >> 6) >> 4);
        out[i] += voice_amp(s, m, i);
    }
    v->ph[0] = ph0, v->ph[1] = ph1, v->s[0] = s0, v->s[1] = s1;
}
static void phase_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r, v->ph[1] += r;
}
static const preset_t PHASE_PRESETS[] = {
    /* {TABL, POS, WARP, DTN, ENV, CUT, RES, DRV} */
    {"SC PAD", {7, 45, 12, 40, 0, 80, 0, 10}, {60, 90, 110, 80}, 0, 0, FX(0, 40, 10, 50)},
    {"SC LEAD", {7, 95, 25, 30, 30, 100, 0, 50}, {0, 70, 90, 30}, 0, 0, FX(0, 10, 25, 20)},
    {"GP BASS", {3, 50, 45, 10, 80, 64, 30, 90}, {0, 50, 70, 15}, 0, 1, FX(10, 0, 0, 0)},
    {"LX BASS", {4, 25, 12, 0, 100, 84, 20, 110}, {0, 60, 90, 20}, 0, 1, FX(10, 0, 0, 0)},
    {"LX LEAD", {5, 45, 50, 20, 60, 108, 0, 40}, {0, 60, 60, 30}, 0, 0, FX(0, 0, 30, 20)},
    {"SC BASS", {0, 44, 25, 12, 50, 72, 20, 50}, {0, 54, 48, 40}, 0, 1, FX(0, 0, 0, 0)},
    {"GP PAD", {6, 57, 0, 11, 0, 81, 20, 15}, {58, 70, 127, 90}, 0, 0, FX(0, 20, 20, 51), XP(P_LD_SHP + 1, 15, P_LRATE + 1, 40)},
    {"LX PAD", {1, 70, 13, 28, 0, 95, 20, 10}, {58, 70, 127, 90}, 0, 0, FX(0, 20, 20, 51), XP(P_LD_SHP + 1, 35, P_LRATE + 1, 40)},
    {"GP LEAD", {3, 38, 38, 8, 62, 89, 20, 50}, {7, 63, 127, 70}, 0, 0, FX(0, 0, 45, 25)},
    {"NIEBLA", {1, 25, 0, 34, 0, 62, 20, 10}, {62, 70, 127, 96}, 0, 0, FX(0, 40, 20, 70), XP(P_LD_SHP + 1, 28, P_LRATE + 1, 36)},
    {"VIDRIO", {5, 19, 13, 18, 0, 95, 20, 10}, {40, 80, 110, 90}, 0, 0, FX(0, 20, 30, 60), XP(P_LD_SHP + 1, 18, P_LRATE + 1, 44)},
    {"CORO", {1, 102, 6, 46, 0, 83, 20, 15}, {50, 70, 127, 84}, 0, 0, FX(0, 50, 15, 55), XP(P_LD_SHP + 1, 40, P_LRATE + 1, 52)},
    {"LASER", {3, 76, 25, 9, 70, 106, 20, 40}, {0, 56, 80, 50}, 0, 0, FX(0, 0, 45, 25), XP(P_ED_PIT + 1, 63)},
    {"CAMPANA", {5, 13, 0, 6, 26, 118, 10, 10}, {0, 80, 0, 80}, 0, 0, FX(0, 10, 40, 50)},
    {"HILO", {0, 13, 76, 18, 44, 95, 20, 30}, {7, 63, 127, 60}, 0, 0, FX(0, 10, 45, 30)},
    {"SUB", {6, 0, 0, 0, 9, 51, 10, 20}, {0, 54, 90, 40}, 0, 1, FX(0, 0, 0, 0)},
    {"ACIDO", {7, 64, 13, 3, 88, 62, 80, 70}, {0, 54, 48, 40}, 0, 1, FX(0, 0, 15, 0)},
    {"DOBLE", {7, 38, 0, 54, 26, 66, 20, 35}, {0, 54, 48, 40}, 0, 1, FX(0, 10, 0, 0)},
};
static const engine_t ENG_PHASE = {
    "PHASE", {"WAVE", "TONE"},
    {
        {"TABL", F_ENUM, 0, WV_NT - 1, 0, N_WV_TAB, 0}, {"POS", F_PCT, 0, 127, 32, 0, 0}, {"WARP", F_PCT, 0, 127, 0, 0, 0},
        {"DTN", F_PCT, 0, 127, 0, 0, 0}, {"MOVE", F_PCT, 0, 127, 0, 0, 0}, {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0}, {"DRV", F_PCT, 0, 127, 0, 0, 0},
    },
    PHASE_PRESETS, sizeof(PHASE_PRESETS) / sizeof(PHASE_PRESETS[0]), 1, phase_note_on, phase_render,
    0x05DF, {P_E1, P_E2, P_E5, P_E4},
    .block = wv_block,
};
