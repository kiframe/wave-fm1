/* SPDX-License-Identifier: GPL-3.0-only */
/* HOME of the WAVE engine: one thin-line screen for each world, drawn from the part's own wavetable.
 * SCROLL: the sound against a sine, as an oscilloscope in XY, with its trail. GALPON: dotted columns the wave
 * crosses. LATEX: the same figure as a ribbon of parallel threads. The LCD takes 12 MHz (a whole screen: 77 ms),
 * so the figure goes alone each time (32 to 40 ms) and the head and the four knobs only when they change. */
#define WC_HU RGB(222, 219, 240)
#define WC_BG RGB(19, 19, 23)
static const uint16_t WC_AC[3] = {RGB(206, 104, 255), RGB(247, 150, 34), RGB(120, 224, 160)};
static const uint16_t WC_OR = RGB(247, 150, 34);
static const char *const WV_WORLD_N[3] = {"SCROLL", "GALPON", "LATEX"};
#define WV_KIND(pre) ((uint32_t)"PLB"[WV_PRE[(pre) % WV_NPRE][1]])   /* (the table: wx.h) */
static const char *const WV_GLY['Z' - 35 + 1] = {
    ['A' - 35] = "0602204246 0444",
    ['B' - 35] = "06003041423303 3344453606",
    ['C' - 35] = "4130100105163645",
    ['D' - 35] = "06002042442606",
    ['E' - 35] = "40000646 0333",
    ['F' - 35] = "400006 0333",
    ['G' - 35] = "41301001051636454323",
    ['H' - 35] = "0006 4046 0343",
    ['I' - 35] = "2026",
    ['J' - 35] = "4045361605",
    ['K' - 35] = "0006 4003 1246",
    ['L' - 35] = "000646",
    ['M' - 35] = "0600234046",
    ['N' - 35] = "06004640",
    ['O' - 35] = "103041453616050110",
    ['P' - 35] = "06003041423303",
    ['Q' - 35] = "103041453616050110 3446",
    ['R' - 35] = "06003041423303 2346",
    ['S' - 35] = "413010010213334445361605",
    ['T' - 35] = "0040 2026",
    ['U' - 35] = "000516364540",
    ['V' - 35] = "002640",
    ['W' - 35] = "0016233640",
    ['X' - 35] = "0046 4006",
    ['Y' - 35] = "002340 2326",
    ['Z' - 35] = "00400646",
    ['0' - 35] = "103041453616050110",
    ['1' - 35] = "112026",
    ['2' - 35] = "01103041420646",
    ['3' - 35] = "01103041423313 334445361605",
    ['4' - 35] = "300444 3036",
    ['5' - 35] = "400002324345361605",
    ['6' - 35] = "4130100105163645443303",
    ['7' - 35] = "004016",
    ['8' - 35] = "103041423313020110 1304051636454433",
    ['9' - 35] = "423313020110304145361605",
    ['-' - 35] = "0343",
    ['#' - 35] = "1016 3036 0242 0444",
    ['.' - 35] = "2526",
};
static uint8_t wv_shown;
static uint32_t wv_pos;                                          /* POS: the sounding voice's, else the knob's */
static int32_t wv_ox;                                            /* the canvas stands at wv_ox, -cv_oy */

static int32_t wv_z = 256;                                        /* the views come in from the middle: their size, 1/256 */
/* what an effect does to the picture (ui_wpage.c): amounts 0..127, t the time in ms */
static struct { int32_t eco, ex, cho, tw, sp, vb; uint32_t t; uint8_t on, gh; } wb;
static int32_t wtri(int32_t v) { v &= 2047; return v < 1024 ? v - 512 : 1535 - v; }              /* a triangle, +-512 */
static void wzoom(int32_t *x, int32_t *y)
{
    int32_t a = *x - 30720, b = *y - 30720, z = wv_z;
    if (wb.on) {
        if (wb.ex)
            z += wb.ex * (40 + (sine_i(wb.t * 1400000u) >> 10)) / 127;
        if (wb.tw) {                                             /* PHASER: turns more the farther out */
            int32_t r = (a < 0 ? -a : a) + (b < 0 ? -b : b), k = mulq15(sine_i(wb.t * 900000u), r * wb.tw / 127), q = a;
            a -= (b >> 4) * (k >> 4) >> 8, b += (q >> 4) * (k >> 4) >> 8;
        }
        if (wb.sp) {                                             /* SATURADOR: spikes */
            int32_t q = a;
            a += wtri(b / 2 + 300) * wb.sp / 110, b += wtri(q / 2) * wb.sp / 110;
        }
        if (wb.vb)                                               /* RING MOD: trembles */
            a += mulq15(sine_i((uint32_t)b * 900000u + wb.t * 30000000u), wb.vb * 8), b += mulq15(sine_i((uint32_t)a * 700000u - wb.t * 21000000u), wb.vb * 5);
        if (wb.gh) {                                             /* CHORUS: a copy aside; ECO: a bigger one behind */
            a += wb.cho * 12 + wb.eco * 2, b -= wb.cho * 5 - wb.eco;
            z += wb.eco * 70 / 127;
        }
    }
    *x = 30720 + a * z / 256, *y = 30720 + b * z / 256;
}
static void wpx(int32_t x, int32_t y, uint32_t fg, int32_t a)     /* a: 0..256; fg: spread 565 */
{
    uint32_t d, o;
    uint16_t *p;
    y += cv_oy, x -= wv_ox;
    a >>= 3;
    if (a <= 0 || (uint32_t)x >= cv_w || (uint32_t)y >= cv_h)
        return;
    p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    o = swap16(*p);
    d = (o | (o << 16)) & 0x07E0F81Fu;
    d = (d + (((fg - d) * (uint32_t)a) >> 5)) & 0x07E0F81Fu;
    *p = swap16((d | (d >> 16)) & 0xFFFFu);
}
static inline uint32_t wfg(uint16_t c) { return (c | ((uint32_t)c << 16)) & 0x07E0F81Fu; }
/* antialiased line, coordinates in 1/256 pixel (pixel centres at whole numbers) */
static void wl(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c, int32_t a)
{
    if (wb.on && !wb.gh && (wb.cho | wb.eco))
        wb.gh = 1, wl(x0, y0, x1, y1, c, a * (wb.cho | wb.eco) / 300), wb.gh = 0;
    int32_t dx = x1 - x0, dy = y1 - y0, st = (dx < 0 ? -dx : dx) < (dy < 0 ? -dy : dy), i, e, v, k, b = (int32_t)cv_h << 8;
    uint32_t f = wfg(c);
    if (wv_z != 256)
        wzoom(&x0, &y0), wzoom(&x1, &y1), dx = x1 - x0, dy = y1 - y0;
    if ((y0 + (cv_oy << 8) < -512 && y1 + (cv_oy << 8) < -512) || (y0 + (cv_oy << 8) > b + 256 && y1 + (cv_oy << 8) > b + 256))
        return;                                                  /* the other band's */
    if (st)
        i = x0, x0 = y0, y0 = i, i = x1, x1 = y1, y1 = i, i = dx, dx = dy, dy = i;
    if (x0 > x1)
        i = x0, x0 = x1, x1 = i, i = y0, y0 = y1, y1 = i, dx = -dx, dy = -dy;
    k = dx ? (dy << 8) / dx : 0;
    i = (x0 + 128) >> 8, e = (x1 + 128) >> 8;
    v = y0 + ((k * ((i << 8) - x0)) >> 8);
    if (i == e && dx < 8 && dy < 8)
        e++;                                                     /* a dot */
    for (; i < e; i++, v += k) {
        int32_t q = v >> 8, r = v & 255;
        if (st)
            wpx(q, i, f, (a * (256 - r)) >> 8), wpx(q + 1, i, f, (a * r) >> 8);
        else
            wpx(i, q, f, (a * (256 - r)) >> 8), wpx(i, q + 1, f, (a * r) >> 8);
    }
}
static void wh(int32_t x0, int32_t x1, int32_t y, uint16_t c, int32_t a) { for (; x0 < x1; x0++) wpx(x0, y, wfg(c), a); }
static void wv(int32_t x, int32_t y0, int32_t y1, uint16_t c, int32_t a) { for (; y0 < y1; y0++) wpx(x, y0, wfg(c), a); }
static void wdot(int32_t x, int32_t y, int32_t r, uint16_t c, int32_t a)                  /* r: 1/256 pixel, to 2 px */
{
    static const uint16_t D[3][3] = {{0, 256, 512}, {256, 362, 572}, {512, 572, 724}};
    int32_t i, j;
    for (j = -2; j <= 2; j++)
        for (i = -2; i <= 2; i++)
            wpx(x + i, y + j, wfg(c), (a * clamp(r + 128 - D[i < 0 ? -i : i][j < 0 ? -j : j], 0, 256)) >> 8);
}
static uint32_t wsqrt(uint32_t v)
{
    uint32_t q = 0, b = 1u << 30;
    while (b > v)
        b >>= 2;
    for (; b; b >>= 2) {
        if (v >= q + b)
            v -= q + b, q = (q >> 1) + b;
        else
            q >>= 1;
    }
    return q;
}
static void wring(int32_t x, int32_t y, int32_t r, uint16_t c, int32_t a)       /* whole centre, r in 1/256 pixel */
{
    uint32_t f = wfg(c);
    int32_t i, k, m, e;
    x >>= 8, y >>= 8;
    for (i = 0;; i++) {                                          /* an octant, mirrored */
        int32_t q = (int32_t)wsqrt((uint32_t)r * (uint32_t)r - (uint32_t)(i * i) * 65536u);
        if ((i << 8) > q)
            break;
        for (k = 0; k < 2; k++) {
            m = (q >> 8) + k, e = (a * (k ? q & 255 : 256 - (q & 255))) >> 8;
            wpx(x + i, y + m, f, e), wpx(x + i, y - m, f, e);
            if (i)
                wpx(x - i, y + m, f, e), wpx(x - i, y - m, f, e);
            if (i != m) {
                wpx(x + m, y + i, f, e), wpx(x - m, y + i, f, e);
                if (i)
                    wpx(x + m, y - i, f, e), wpx(x - m, y - i, f, e);
            }
        }
    }
}
UI_SMALL static void wtxt(const char *s, int32_t x, int32_t y, int32_t h, uint16_t c, int32_t a, int right)
{
    int32_t u = (h << 8) / 6;
    x <<= 8, y <<= 8;
    if (right)
        x -= (int32_t)str_len(s) * u * 6 - u * 2;
    for (; *s; s++, x += u * 6) {
        char ch = *s >= 'a' && *s <= 'z' ? (char)(*s - 32) : *s;
        const char *g = ch >= 35 && ch <= 'Z' ? WV_GLY[ch - 35] : 0;
        int32_t px = 0, py = 0, on = 0;
        for (; g && *g; g += on ? 2 : 1) {
            int32_t qx, qy;
            if (*g == ' ') {
                on = 0;
                continue;
            }
            qx = (x + (g[0] - '0') * u + 128) & ~255, qy = (y + (g[1] - '0') * u + 128) & ~255;
            if (on)
                wl(px, py, qx, qy, c, a);
            wpx(qx >> 8, qy >> 8, wfg(c), a);
            px = qx, py = qy, on = 1;
        }
    }
}
/* the sound's cycle at level l (2: 64 points, 3: 32), phase u Q16 -> about +-14000 */
static int32_t wv_at(const wv_part_t *p, uint32_t l, uint32_t u, int32_t warp, uint32_t pos)
{
    uint32_t w = 32768u + ((uint32_t)warp & 127u) * 220u, n = 256u >> l, f = (pos < 127u ? pos : 127u) * 1792u / 127u, f0 = f >> 8, f1 = f0 < 7u ? f0 + 1u : 7u, j, r;
    const int16_t *A = p->w[f0] + WV_OFF[l], *B = p->w[f1] + WV_OFF[l];
    int32_t a, b;
    u &= 0xFFFFu;
    u = u < w ? u * 32768u / w : 32768u + (u - w) * 32768u / (65536u - w);
    j = (u >> (8u + l)) & (n - 1u), r = (u << (8u - l)) & 0xFFFFu, r >>= 8;
    a = A[j] + (((A[(j + 1u) & (n - 1u)] - A[j]) * (int32_t)r) >> 8);
    b = B[j] + (((B[(j + 1u) & (n - 1u)] - B[j]) * (int32_t)r) >> 8);
    return a + (((b - a) * (int32_t)(f & 255u)) >> 8);
}
#define WN 240u
static int16_t wv_y[2][WN + 1u] __attribute__((section(".pool")));                                    /* the figure's heights, 1/256 pixel / 2 */
static struct { int16_t last[4]; uint32_t at[4]; const track_t *t; uint8_t pre; } wv_k;

UI_SMALL static void wave_figure(const wv_part_t *a, uint32_t world, char kind, int32_t env, uint32_t ph)
{
    static const uint8_t RA[4] = {3, 2, 1, 3};
    uint16_t c = WC_AC[world];
    uint32_t i, kd = kind == 'P' ? 0u : kind == 'L' ? 1u : 2u;
    int32_t k, S = (68 << 8) + env * 5, cy = 121 << 8;
    /* the figure */
    if (a && a->have && world != 1u) {
        int32_t lo = world ? -2 - (kd != 0) : 0, hi = world ? -lo : 6;
        for (k = hi; k >= lo; k--) {
            int32_t off = world ? k * 557 : 0, al = world ? (k == lo || k == hi ? 256 : 180) : k ? 128 - k * 15 : 256, px = 0, py = 0;
            uint32_t f = world ? ph - (ph >> 3) : ph - (uint32_t)k * (58000000u + (uint32_t)env * 260000u);
            for (i = 0; i <= WN; i++) {
                int32_t x = (120 << 8) + mulq15(sine_i((uint32_t)(((uint64_t)(i * RA[kd]) << 32) / WN) + f), S) + off;
                int32_t y = cy - wv_y[0][i] * 2 - off;
                if (i)
                    wl(px, py, x, y, c, al);
                px = x, py = y;
            }
        }
    } else if (a && a->have) {
        static const uint8_t X[] = {14, 22, 31, 42, 56, 74, 98, 126, 146, 162, 176, 188, 198, 207, 215, 222, 228};
        int32_t y, py = 0;
        for (i = 0; i < sizeof X; i++) {
            int32_t yy = cy - wv_y[0][X[i]] * 2;
            for (y = 55 << 8; y <= 185 << 8; y += 1434) {
                int32_t d = (y > yy ? y - yy : yy - y) / 34;
                d = d < 256 ? 256 - d : 0;
                wdot(X[i], y >> 8, 166 + d * 280 / 256, WC_HU, 72 + d * 184 / 256);
            }
        }
        for (i = 10; i <= 230u; i++) {
            y = cy - wv_y[0][i] * 2;
            if (i > 10u)
                wl((int32_t)(i - 1u) << 8, py, (int32_t)i << 8, y, c, 256), wl((int32_t)(i - 1u) << 8, py + 150, (int32_t)i << 8, y + 150, c, 150);
            py = y;
        }
    }
}
/* recording, as the prototype says it: REC in orange where the sound's name goes; the count-in's beat; 0: not recording */
static const char *wave_rec(void)
{
    static char b[8];
    if (ci_on) {
        b[0] = 'R', b[1] = 'E', b[2] = 'C', b[3] = ' ', b[4] = (char)('1' + ci_u / BEAT_U % 4u), b[5] = 0;
        return b;
    }
    return rec_wait ? "REC: TOCA" : song.rec || ft_on ? "REC" : 0;
}
/* the count-in: its beat, large over the figure, as the prototype's */
static void wave_count(void)
{
    char b[2];
    if (!ci_on)
        return;
    b[0] = (char)('1' + ci_u / BEAT_U % 4u), b[1] = 0;
    wtxt(b, 95, 84, 72, WC_OR, 150, 0), wtxt(b, 96, 84, 72, WC_OR, 150, 0), wtxt(b, 97, 84, 72, WC_OR, 150, 0);
}
UI_SMALL static void wave_head(const track_t *t, uint32_t world, char kind, uint32_t on4)
{
    uint16_t c = WC_AC[world];
    uint32_t i;
    int32_t k;
    char b[4];
    /* the sound's letter in its rings, the world, the table (or what SLOOP has to say) */
    wring(25 << 8, 25 << 8, 13 << 8, c, 256), wring(25 << 8, 25 << 8, 2714, c, 130);
    b[0] = kind, b[1] = 0;
    wtxt(b, 22, 20, 9, c, 256, 0);
    if (ui.msg_t) {
        wtxt(ui.msg, 48, 20, 9, WC_HU, 256, 0);
    } else {
        wtxt(WV_WORLD_N[world], 48, 20, 9, WC_HU, 256, 0);
        if (world)                                               /* the accents of GALPON and LATEX */
            k = (48 << 8) + (world == 1u ? 4 : 1) * 2304 + 384, wl(k + 256, (18 << 8), k + 640, (16 << 8), WC_HU, 256);
        if (wave_rec())
            wtxt(wave_rec(), 228, 20, 9, WC_OR, 256, 1);
        else
            wtxt(N_WV_TAB[(uint32_t)t->p[P_E0] % WV_NT], 228, 20, 9, WC_HU, 200, 1);
    }
    for (i = 0; i < NTRK; i++) {                                 /* the four tracks, in their world's colour */
        const track_t *q = &trk[i];
        uint16_t cc = !is_drum(q) && q->eng_req == WV_ENG ? WC_AC[WV_PRE[q->preset % WV_NPRE][0]] : WC_HU;
        int32_t x = 50 + (int32_t)i * 9;
        if (on4 >> i & 1u)
            wdot(x, 37, 480, cc, 256);
        else
            wring(x << 8, 37 << 8, 486, cc, i == song.sel ? 256 : 128);
        if (i == song.sel)
            wh(x - 2, x + 3, 42, cc, 256);
    }
}
/* a knob: a cross on its rail; the name, or the value while it turns */
UI_SMALL static void wave_knob(const track_t *t, uint32_t world, uint32_t i, int on, int32_t v)
{
    uint32_t id = ENG_PHASE.macro[i];
    int32_t x = 12 + (int32_t)i * 56, p = x + v * 47 / 127;
    uint16_t cc = on ? (world == 1u ? WC_HU : WC_OR) : world == 1u ? WC_AC[1] : WC_HU;
    char b[12];
    wh(x, x + 48, 208, cc, on ? 154 : 92);
    wh(x, p, 208, cc, on ? 256 : 205);
    wv(p, 200, 217, cc, 256);
    cv_rect(p - 2 - wv_ox, 206, 5, 5, WC_BG);
    wring(p << 8, 208 << 8, 614, cc, 256);
    if (on)
        fmt_int(b, t->p[id]);
    wtxt(on ? b : ENG_PHASE.edit[id - P_E0].label, x, 221, 8, on ? cc : WC_HU, on ? 256 : 210, 0);
}
static void wcan(int32_t x, int32_t y, uint32_t w, uint32_t h) { cv_begin(w, h, WC_BG), wv_ox = x, cv_oy = -y; }
static void wput(void) { uint32_t x = (uint32_t)wv_ox, y = (uint32_t)-cv_oy; wv_ox = 0, cv_oy = 0, cv_blit(x, y); }
static uint8_t wv_pg, wv_dp;                                     /* a page (ui_wpage.c), the drum piece in hand */
static uint8_t wv_world, wv_view;                                /* wv_view: 0 its screen, 1.. the views (ui_wview.c) */
static uint8_t wv_name;                                          /* the foot says the picture's name */
static uint32_t wv_view_at;                                      /* when it was opened */
static void wave_view(const track_t *t, const wv_part_t *a, uint32_t world, uint32_t kd, int32_t env, int fresh);
static void wave_page(const track_t *t, const wv_part_t *a, uint32_t world, uint32_t kn, int32_t env, int fresh);
static uint32_t wv_sig[5];                                       /* head, the four knobs: as last drawn */
static uint8_t wv_img[NPART];                                    /* each part's picture when SELECT chose one (1..3); 0: its sound's */
static uint8_t wv_img_of[NPART];                                 /* ... for this preset + 1 */
static uint32_t wave_img(void)                                   /* the pad is OBJETO, the lead ORBITA, the bass CAMPO */
{
    uint32_t p = song.sel < NPART ? song.sel : 0u;
    if (wv_img[p] && wv_img_of[p] == TSEL->preset + 1u)
        return wv_img[p];
    return WV_PRE[TSEL->preset % WV_NPRE][2];
}
static int wave_drum(void) { return is_drum(TSEL) && drum_kit() >= DRUM_WV; }
static int wave_part(void) { return (uint32_t)(TSEL - trk) < NPART && TSEL->eng_req == WV_ENG; }
static int wave_mine(void) { return wave_part() || wave_drum(); }
/* HOME tapped on a part that plays WAVE: the sound's picture, the wave with its knobs, SLOOP's TRACKS, round. 0: not for us */
UI_SMALL static int wave_home(void)
{
    if (!wave_mine())
        return 0;
    if (ui.home && wv_pg) {                                      /* out of a page: the sound's own screen */
        wv_pg = 0, wv_view_at = fm1_ms, ui.force = 1;
        return 1;
    }
    if (ui.home && wave_drum()) {                                /* the drums have one screen */
        wv_view_at = fm1_ms, ui.force = 1;
        return 1;
    }
    wv_pg = 0;
    {
        static uint8_t up;                                       /* at power-on: the wave with its knobs, not the picture */
        wv_view = !up || (ui.home && wv_view) ? 0u : (uint8_t)wave_img();
        up = 1;
    }     /* the picture, the wave with its knobs, round (never SLOOP's TRACKS) */
    wv_view_at = fm1_ms, wv_name = 0;
    ui.home = 1, vis_on = 0, ui.entry_open = 0, ui.hot_t = 0, song.seq_mode = 0, ui.force = 1;
    return 1;
}
/* SELECT on the picture: another one for this sound. 0: not for us */
UI_SMALL static int wave_select(int32_t s)
{
    uint32_t p = song.sel;
    if (!ui.home || wv_pg || !wv_view || !wave_part())
        return 0;
    wv_view = (uint8_t)((wv_view - 1u + (s > 0 ? 1u : 2u)) % 3u + 1u);
    wv_img[p] = wv_view, wv_img_of[p] = (uint8_t)(TSEL->preset + 1u);
    wv_view_at = fm1_ms, wv_name = 1, ui.force = 1;
    return 1;
}
/* HOME of a part that plays WAVE: 1 when drawn */
UI_SMALL static int wave_screen(void)
{
    const track_t *t = TSEL;
    uint32_t p = (uint32_t)(t - trk), i, k4, h, on4 = 0, world, kd, kn, vw, ph = fm1_ms * 902000u;
    const wv_part_t *a;
    int32_t env = 0;
    int fresh;
    if (!ui.home || ui.menu)
        return 0;
    if (!wave_mine()) {                    /* another track, another engine: SLOOP's TRACKS */
        go_home();
        return 0;
    }
    {
        static uint8_t was;                                      /* REC on or off, each beat of the count-in: the head again */
        uint8_t st = (uint8_t)(ci_on ? 4u + ci_u / BEAT_U % 4u : rec_wait ? 1u : song.rec || ft_on ? 2u : 0u);
        if (st != was)
            was = st, ui.force = 1;
    }
    fresh = !wv_shown || ui.force;
    if (fresh && !wv_view && !wv_pg && p < NPART) {
        lcd_fill(0, 0, 240, 240, WC_BG);
        for (i = 0; i < 5u; i++)
            wv_sig[i] = 0;
    }
    wv_shown = 1;
    if (!ui.force && (ui.frame & 1u))                            /* every other frame, as SLOOP's scope */
        return 1;
    for (i = 0; i < SCOPE_N; i += 4u)
        env = scope_buf[i] > env ? scope_buf[i] : env;
    env >>= 7;                                                   /* 0..255 */
    if (p >= NPART) {
        wave_page(t, 0, 0, 0, env, fresh);
        return 1;
    }
    a = t->engine == WV_ENG && eng_arena_own[p] == WV_ENG + 1u ? (const wv_part_t *)&eng_arena[p] : 0;
    if (wv_k.t != t || wv_k.pre != t->preset) {
        wv_k.t = t, wv_k.pre = t->preset;
        if (wv_view)                                             /* another sound: its picture comes in */
            wv_view = (uint8_t)wave_img(), wv_view_at = fm1_ms, wv_name = 0;
        for (i = 0; i < 4u; i++)
            wv_k.last[i] = t->p[ENG_PHASE.macro[i]], wv_k.at[i] = 0;
    }
    for (i = 0; i < 4u; i++)
        if (wv_k.last[i] != t->p[ENG_PHASE.macro[i]])
            wv_k.last[i] = t->p[ENG_PHASE.macro[i]], wv_k.at[i] = fm1_ms ? fm1_ms : 1u;
    world = WV_PRE[t->preset % WV_NPRE][0];
    kd = WV_KIND(t->preset);
    kn = kd == 'P' ? 0u : kd == 'L' ? 1u : 2u;
    wv_pos = (uint32_t)t->p[P_E1];
    for (i = 0; a && i < NVOICE; i++)
        if (t->v[i].active)
            wv_pos = a->pos;
    vw = wv_pg ? wave_img() : wv_view;
    if (a && a->have && vw != 1u && vw != 2u)
        for (i = 0; i <= WN; i++) {
            if (world == 1u && !vw)
                wv_y[0][i] = (int16_t)(wv_at(a, 2, i < 10u ? 0 : (i - 10u) * 65536u / 220u, t->p[P_E2], wv_pos) * (44 + env * 22 / 256) / 110);
            else {
                uint32_t u = i * (kd == 'P' ? 4u : kd == 'L' ? 3u : 2u) * 65536u / WN;
                int32_t q = (wv_at(a, 3, u - 2048u, t->p[P_E2], wv_pos) + 2 * wv_at(a, 3, u, t->p[P_E2], wv_pos) + wv_at(a, 3, u + 2048u, t->p[P_E2], wv_pos)) / 4;
                q = q * 33 / 28 + mulq15(sine_i(u << 16), 18350);
                wv_y[0][i] = (int16_t)(mulq15(q, vw ? 39 << 8 : (68 << 8) + env * 5) * 23 / 50);
            }
        }
    if (world != 1u || vw)                                             /* the figure rounded: its crossings read */
        for (i = 0; i < 2u; i++) {
            int32_t w = kd == 'P' ? 4 : kd == 'L' ? 5 : 7, sum = 0, k;
            for (k = -w; k <= w; k++)
                sum += wv_y[i][(k + (int32_t)WN) % (int32_t)WN];
            for (k = 0; k <= (int32_t)WN; k++) {
                wv_y[i ^ 1u][k] = (int16_t)(sum / (2 * w + 1));
                sum += wv_y[i][(k + w + 1) % (int32_t)WN] - wv_y[i][(k - w + (int32_t)WN) % (int32_t)WN];
            }
        }
    if (wv_pg) {
        wave_page(t, a, world, kn, env, fresh);
        return 1;
    }
    if (wv_view) {
        wave_view(t, a, world, kn, env, fresh);
        return 1;
    }
    for (i = 0; i < NTRK; i++)
        for (k4 = 0; k4 < (is_drum(&trk[i]) ? (uint32_t)NDRUM : (uint32_t)NVOICE); k4++)
            if (is_drum(&trk[i]) ? drums.v[k4].active : trk[i].v[k4].active)
                on4 |= 1u << i;
    h = str_hash(2166136261u ^ (on4 + song.sel * 16u + t->preset * 64u + (uint32_t)t->p[P_E0] * 4096u), ui.msg_t ? ui.msg : "");
    for (i = 0; i < NPART; i++)
        h = h * 31u + trk[i].eng_req * 64u + trk[i].preset;
    if ((h | 1u) != wv_sig[0]) {
        if (wv_sig[0] && world != wv_world)                      /* another world: its figure has another size */
            lcd_fill(0, 47, 240, 149, WC_BG);
        wv_world = (uint8_t)world;
        wv_sig[0] = h | 1u;
        wcan(0, 0, 240, 47);
        wave_head(t, world, (char)kd, on4);
        wput();
    }
    for (i = 0; i < 4u; i++) {
        int on = wv_k.at[i] && fm1_ms - wv_k.at[i] < 1400u;
        int32_t v = !i && !on ? (int32_t)wv_pos : t->p[ENG_PHASE.macro[i]];
        h = 1u + (uint32_t)v * 2u + (uint32_t)on * 1024u + world * 4096u;
        if (h == wv_sig[1u + i])
            continue;
        wv_sig[1u + i] = h;
        wcan(8 + (int32_t)i * 56, 198, 56, 33);
        wave_knob(t, world, i, on, v);
        wput();
    }
    if (world == 1u)
        wcan(9, 54, 223, 133);
    else
        wcan(39, 47, 163, 149);
    wave_figure(a, world, (char)kd, env, ph);
    wave_count();
    wput();
    return 1;
}
