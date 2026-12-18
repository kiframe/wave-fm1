/* SPDX-License-Identifier: GPL-3.0-only */
/* The WAVE sounds' rack (a synth part that plays WAVE, the drum track on a WAVE kit), on the mono track before SLOOP's
 * INSERT, SLICER, FILTER, pan and sends: SATURADOR -> DRUM BOOST -> RING MOD -> PHASER, four knobs each (wx.r). An
 * effect at rest costs nothing. State per track: a part may render on either core. */
typedef struct {
    int32_t m[6];                                  /* as it sounds now, Q15: sat mix, drive, crunch, boom, ring mix, phaser mix */
    int32_t lp, e0, e1, tr, bl, r0, r1, hs, rl;    /* tone; the two envelopes Q8, their gain Q12; the resonator; shelf; ring's tone */
    uint32_t rp, rl_ph, pp;                        /* ring's oscillator and its wobble, the phaser's sweep */
    int32_t ap[6], fb, pg;                         /* the all-passes, the feedback, their coefficient */
    uint8_t on;
} wfx_t;
static wfx_t wfx[NTRK];
static int32_t mx15(int32_t a, int32_t g) { return ((a >> 2) * g) >> 13; }          /* |a| to 260000 */
static int wfx_mine(const track_t *t) { return is_drum(t) ? drum_kit() >= DRUM_WV : t->engine == WV_ENG; }
static int wfx_on(const track_t *t)                              /* something to do, or still fading out */
{
    const uint8_t *r = wx.r[t - trk];
    return wfx[t - trk].on || (wfx_mine(t) && (r[3] || r[4] || r[5] || r[6] || r[7] != 64u || r[11] || r[15]));
}
static __attribute__((noinline)) void wfx_rest(track_t *t) { memset(&wfx[t - trk], 0, sizeof(wfx_t)); }
static int32_t wfx_tone(uint32_t p) { return 983 + (int32_t)(p * p * 31785u / 16129u); }          /* .03 .. 1, Q15 */
static __attribute__((noinline)) void wave_fx(track_t *t, int32_t *b, uint32_t n)
{
    wfx_t *s = &wfx[t - trk];
    const uint8_t *r = wx.r[t - trk];
    int32_t to[6], d[6], a[6], i, k, any = 0, mine = wfx_mine(t), N = (int32_t)n;
    to[0] = r[3], to[1] = r[4], to[2] = r[5], to[3] = r[6], to[4] = r[11], to[5] = r[15];
    for (i = 0; i < 6; i++) {                                    /* every amount glides: ~3 ms */
        int32_t q = mine ? to[i] * 258 : 0, e = q - s->m[i];
        a[i] = s->m[i], e = e > -8 && e < 8 ? e : e / 4;
        s->m[i] += e, d[i] = e, any |= a[i] | s->m[i];
    }
    k = mine ? (int32_t)r[7] - 64 : 0;                           /* ATAQUE: 64 as it is */
    if (!any && !k && s->tr == 4096) {
        s->on = 0;
        return;
    }
    if (!s->on)
        s->on = 1, s->tr = 4096;
    if (a[0] | d[0]) {                                           /* SATURADOR: soft, hard, folded */
        int32_t p = r[0], g = 16 + p * p * 544 / 16129, nn = 20316 * 127 / (127 + p * 3 / 4), lpk = wfx_tone(r[1]), f = r[2];
        for (i = 0; i < N; i++) {
            int32_t x = b[i], u = (clamp(x, -60000, 60000) * g) >> 4, h = clamp(u, -32767, 32767), y, m = a[0] + ((d[0] * i) >> CTL_LOG2);
            if (f < 64)
                y = softclip(u), y += ((h - y) * f) >> 6;
            else
                y = h + (((sine_i((uint32_t)u << 15) - h) * (f - 64)) >> 6);
            s->lp += mulq15(mulq15(y, nn) - s->lp, lpk);
            b[i] = x + mx15(s->lp - x, m);
        }
    }
    if (a[1] | a[2] | a[3] | d[1] | d[2] | d[3] | k | (s->tr != 4096)) {                 /* DRUM BOOST */
        int32_t q = clamp((s->e0 - s->e1) / ((s->e1 >> 8) + 655), -154, 563), tr, dt, t0 = s->tr;   /* the attack over the body, Q8 */
        tr = clamp(4096 + (k * q >> 2) * (k > 0 ? 4 : 3) / 4, 614, 13200);
        if (k)
            s->tr += (tr - s->tr) / 2;
        else
            s->tr = tr == s->tr || (s->tr > 4090 && s->tr < 4102) ? 4096 : s->tr + (4096 - s->tr) / 4;
        dt = s->tr - t0;
        for (i = 0; i < N; i++) {
            int32_t x = clamp(b[i], -120000, 120000), ab = (x < 0 ? -x : x) << 8, h;
            int32_t dr = a[1] + ((d[1] * i) >> CTL_LOG2), cr = a[2] + ((d[2] * i) >> CTL_LOG2), bo = a[3] + ((d[3] * i) >> CTL_LOG2);
            s->e0 += ab > s->e0 ? (ab - s->e0) >> 4 : -((s->e0 - ab) >> 10);
            s->e1 += ab > s->e1 ? (ab - s->e1) >> 9 : -((s->e1 - ab) >> 11);
            if (bo) {                                            /* BOOM: a resonator at 54 Hz */
                s->bl += x - (s->bl >> 6);
                s->r1 += s->r0 >> 7;
                s->r0 += ((mx15(s->bl >> 6, bo) * 9 - s->r1) >> 7) - ((s->r0 >> 7) * 5 >> 5);
            }
            x = (x >> 2) * (t0 + ((dt * i) >> CTL_LOG2)) >> 10;
            x = clamp(x, -200000, 200000);
            if (dr) {                                            /* x (1 + 7 p), less level, over the clean one */
                int32_t g = 8 + ((dr * 7) >> 12), w = softclip(clamp(x, -120000, 120000) * g >> 3);
                w = mulq15(w, 40959 / (8 + ((dr * 21) >> 15)) * 8);
                x += mx15(w - x, dr);
            }
            s->hs += (x - s->hs) >> 3;
            if (cr) {                                            /* CRUNCH: the highs, driven */
                h = clamp(x - s->hs, -60000, 60000);
                h = softclip(h * (4 + (cr >> 10)) >> 1) / 2 - h * 2 / 5;
                x += mx15(h, cr);
            }
            if (bo)
                x += mx15(softclip(s->r0 * 8 / 5) * 9 / 16, bo);
            b[i] = x;
        }
    } else
        s->e0 = s->e1 = s->bl = s->r0 = s->r1 = 0;
    if (a[4] | d[4]) {                                           /* RING MOD: 18 Hz .. 3.7 kHz, BAILE moves it */
        int32_t w = mulq15(sine_i(s->rl_ph), r[9] * 269 / 127), lpk = wfx_tone(r[10]);
        uint32_t inc = (uint32_t)(((uint64_t)1753038u * pow2_q16(clamp(r[8] * 1478 / 127 + w, -1536, 2047))) >> 16);
        s->rl_ph += 1490000u + r[9] * 35150u;
        for (i = 0; i < N; i++) {
            int32_t x = b[i], y = mx15(clamp(x, -120000, 120000), sine_i(s->rp));
            s->rp += inc;
            s->rl += mx15(y + y / 3 - s->rl, lpk);
            b[i] = x + mx15(s->rl - x, a[4] + ((d[4] * i) >> CTL_LOG2));
        }
    }
    if (a[5] | d[5]) {                                           /* PHASER: six all-passes, RESO round them */
        int32_t f = (int32_t)((250u * (pow2_q16(clamp(422 + mulq15(sine_i(s->pp), r[13] * 705 / 127), -1536, 1200)) >> 8)) >> 8);
        int32_t w = f * 7 / 3, g = (32768 - w) * 1024 / (32768 + w) * 32, g0 = s->pg, dg, fbk = r[14] * 283;
        s->pp += (uint32_t)(((uint64_t)843000u * pow2_q16(clamp(((int32_t)r[12] - 44) * 9, -1536, 2047))) >> 16);
        if (!g0)
            g0 = g;
        dg = g - g0, s->pg = g;
        fbk = mulq15(fbk, a[5] < 28180 ? a[5] : 28180);
        for (i = 0; i < N; i++) {
            int32_t x = clamp(b[i], -120000, 120000) >> 1, y = clamp(x + mx15(s->fb, fbk), -90000, 90000), j, gi = g0 + ((dg * i) >> CTL_LOG2), o;
            int32_t m = a[5] + ((d[5] * i) >> CTL_LOG2);
            for (j = 0; j < 6; j++)
                o = s->ap[j] - mx15(y, gi), s->ap[j] = clamp(y + mx15(o, gi), -200000, 200000), y = o;
            s->fb = y;
            b[i] = mx15(x + mx15(y, m), 32768 - mulq15(m, 9800)) * 2;
        }
    }
}
