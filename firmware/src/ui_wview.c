/* SPDX-License-Identifier: GPL-3.0-only */
/* The WAVE engine's three pictures, one for each sound (ui_wave.c wave_img); HOME goes from it to the wave and its knobs:
 *   OBJETO  the whole wavetable as a ring that turns: each hoop is a wave, the light ones the sounding POS
 *   CAMPO   a field of dots the wave crosses; a kick sends a ripple out
 *   ORBITA  the figure in a ring, the spectrum around it, a star for each note
 * Two bands of 120 rows, every other frame; only the rectangle that changed goes to the LCD. No cost to the audio. */
#define WR 683565276u                                            /* a radian of phase */
static struct {
    uint32_t giro, inc, fig, last;                               /* phases; the last frame's time */
    int32_t golpe;                                               /* a kick, fading: 0..65536 */
    int16_t h[96];                                               /* CAMPO: the height by distance, Q8 */
    uint8_t o[96];                                               /* ... and the ripples' share of it */
    uint8_t bar[48];                                             /* ORBITA: the spectrum, smoothed */
    uint32_t ola[5];                                             /* CAMPO: the kicks' times */
    struct { uint32_t at; uint32_t ang; uint8_t drum, kick; } est[20];
    uint8_t ola_n, est_n;
    uint8_t box[2][4];                                           /* what each band has on the LCD: x0 y0 x1 y1 */
} wo;

static int32_t wexp(uint32_t x)                                  /* 2^-(x / 256), Q15 */
{
    int32_t f = (int32_t)(x & 255u);
    return x >= 15u * 256u ? 0 : (32768 - 86 * f + ((22 * f * f) >> 8)) >> (x >> 8);
}
static uint32_t wdist(int32_t x, int32_t y) { return wsqrt((uint32_t)(x * x + y * y)); }
/* a dot of any centre and radius (1/256 pixel) */
static void wspot(int32_t x, int32_t y, int32_t r, uint16_t c, int32_t a)
{
    uint32_t f = wfg(c);
    int32_t i, j, x0, x1, y0, y1;
    if (wv_z != 256)
        wzoom(&x, &y), r = 64 + r * wv_z / 320;
    x0 = (x - r) >> 8, x1 = (x + r + 255) >> 8, y0 = (y - r) >> 8, y1 = (y + r + 255) >> 8;
    if (y1 + cv_oy < 0 || y0 + cv_oy >= (int32_t)cv_h)
        return;
    for (j = y0; j <= y1; j++)
        for (i = x0; i <= x1; i++) {
            int32_t u = (i << 8) - x, v = (j << 8) - y, d;
            u = u < 0 ? -u : u, v = v < 0 ? -v : v;
            d = u > v ? u + v * 3 / 8 : v + u * 3 / 8;           /* (to 7 %) */
            d = r + 128 - d;
            if (d > 0)
                wpx(i, j, f, d >= 256 ? a : (a * d) >> 8);
        }
}
UI_SMALL static void wstar(int32_t x, int32_t y, int32_t r, uint16_t c, int32_t a)      /* four points, the sides shorter */
{
    int32_t k, q = r * 5 / 8;
    wspot(x, y, 150 + r / 14, c, a);
    for (k = 0; k < 2; k++, r /= 2, q /= 2)
        wl(x, y - r, x, y + r, c, a / 2), wl(x - q, y, x + q, y, c, a / 2);
}

UI_SMALL static void view_objeto(const track_t *t, const wv_part_t *a, uint16_t c, int32_t env)
{
    enum { M = 44, L = 40 };
    uint8_t ord[M];
    int32_t zc[M], ca = sine_i(wo.inc + 0x40000000u), sa = sine_i(wo.inc), i, k, n, warp = t->p[P_E2], pos = (int32_t)wv_pos;
    for (k = 0; k < M; k++) {                                    /* far to near */
        zc[k] = mulq15(sine_i((uint32_t)k * (0xFFFFFFFFu / M) + wo.giro), sa);
        for (i = k; i > 0 && zc[ord[i - 1]] < zc[k]; i--)
            ord[i] = ord[i - 1];
        ord[i] = (uint8_t)k;
    }
    for (n = 0; n < M; n++) {
        uint32_t ph, z;
        int32_t cp, sp, px = 0, py = 0, d, al, yc;
        k = ord[n];
        ph = (uint32_t)k * (0xFFFFFFFFu / M) + wo.giro;
        cp = sine_i(ph + 0x40000000u), sp = sine_i(ph);
        yc = 120 + ((mulq15(sp, ca) * 19) >> 13) + cv_oy;        /* the hoop's middle: is it near this band? */
        if (yc < -62 || yc > (int32_t)cv_h + 62)
            continue;
        z = (uint32_t)(k * 2 < M ? k * 254 / M : 254 - k * 254 / M);
        d = (int32_t)z - pos;
        d = 256 - (d < 0 ? -d : d) * 18;                         /* how near the sounding wave: 0..256 */
        al = clamp(128 - ((zc[k] * 108) >> 15), 0, 256);
        al = d > 12 ? 90 + d * 166 / 256 : 36 + al * 184 / 256;
        for (i = 0; i <= L; i++) {
            uint32_t b = (uint32_t)(i % L) * (0xFFFFFFFFu / L);
            int32_t v = mulq15(wv_at(a, 3, b >> 16, warp, z), sine_i(b >> 1));
            int32_t w = 11141 + v * 3 / 10 + env * 9 + (wo.golpe >> 5) * 4 / 5;
            int32_t rr = 32768 + mulq15(w, sine_i(b + 0x40000000u)), q = mulq15(w, sine_i(b)) * 147 / 128;
            int32_t x1 = (int32_t)(((int64_t)rr * cp) >> 15), y1 = (int32_t)(((int64_t)rr * sp) >> 15);
            int32_t y2 = mulq15(y1 >> 1, ca) * 2 - mulq15(q, sa), z2 = mulq15(y1 >> 1, sa) * 2 + mulq15(q, ca);
            int32_t s = (76 << 8) * 3700 / (3700 + ((z2 * 125) >> 12));        /* the perspective: pixels Q8 */
            int32_t X = (120 << 8) + (((x1 >> 2) * s) >> 13), Y = (120 << 8) + (((y2 >> 2) * s) >> 13);
            if (i) {
                wl(px, py, X, Y, d > 12 ? WC_HU : c, al);
                if (d > 110)
                    wl(px + 120, py + 120, X + 120, Y + 120, WC_HU, al / 2);
            }
            px = X, py = Y;
        }
    }
}

UI_SMALL static void campo_heights(const track_t *t, const wv_part_t *a, int32_t env, uint32_t now)
{
    uint32_t i, k;
    for (i = 0; i < 96u; i++) {                                  /* i: the distance, 1/50 */
        int32_t h = wv_at(a, 3, i * 1049u - now * 14u, t->p[P_E2], wv_pos), o = 0;
        h = mulq15(h, 9175 + env * 96) * 2;                      /* +-1 = 28000 */
        h = mulq15(h, wexp(i * i * 133u / 1000u));
        for (k = 0; k < 5u; k++) {
            uint32_t ms = now - wo.ola[k];
            int32_t w = (int32_t)i - (int32_t)(ms * 85u / 1000u);
            if (wo.ola[k] && ms < 2000u && w > -20 && w < 20)
                o += mulq15(wexp((uint32_t)(w * w) * 591u / 100u), wexp(ms * 776u / 1000u));
        }
        o = o * 9 / 10;
        wo.h[i] = (int16_t)clamp(h / 110 + o * 3 / 512, -900, 900);
        wo.o[i] = (uint8_t)(o > 32700 ? 255 : o >> 7);
    }
}
UI_SMALL static void view_campo(uint16_t c)
{
    int32_t i, j, s;
    for (j = 0; j < 27; j++) {
        int32_t z = j * 10, pz = 128 + z * 243 / 256, yb = 62 * 256 + (z * z * 96 >> 8) + z * 62, dz = (z - 109) * 19 / 10;   /* Q8 */
        if ((yb >> 8) + cv_oy < -62 || (yb >> 8) + cv_oy > (int32_t)cv_h + 62)
            continue;
        for (i = 0; i <= 18; i++) {
            int32_t dx = i * 256 / 18 * pz * 150 >> 8, h, o, u, m, al, y, r;
            uint32_t d;
            if (dx > 117 * 256)
                break;
            d = wdist(i * 384 / 18, dz) * 50u >> 8;
            d = d < 95u ? d : 95u;
            h = wo.h[d], o = wo.o[d];
            y = yb - ((h * pz) >> 8) * 40;
            u = clamp(h * 147 / 128, 0, 256), m = clamp(o * 8 / 5, 0, 256);
            r = ((128 + u * 5 / 4) * pz) >> 8;
            r = r < 140 ? 140 : r;
            al = u > m ? u : m;
            al = m > 158 && u > 153 ? 256 : u > 18 || m > 31 ? 115 + al * 141 / 256 : 31 + z * 67 / 256;
            for (s = i ? -1 : 1; s <= 1; s += 2)
                wspot((120 << 8) + s * dx, y, r, m > 158 && u > 153 ? WC_HU : u > 18 || m > 31 ? c : WC_HU, al);
        }
    }
}

UI_SMALL static void view_orbita(uint16_t c, uint32_t kd, int32_t env, uint32_t now)
{
    static const uint8_t RA[3] = {3, 2, 1};
    int32_t R = (52 << 8) + (wo.golpe >> 6) * 5 / 4 + env * 4, i, k, e;
    for (i = 0; i < 96; i++) {                                   /* the spectrum, from below up both sides */
        uint32_t an = (uint32_t)i * (0xFFFFFFFFu / 96u) + 0x40000000u;
        int32_t m = i < 48 ? i : 95 - i, v = wo.bar[m] - 30, l, co = sine_i(an + 0x40000000u), si = sine_i(an);
        l = (4 << 8) + (v > 0 ? v * 46 * (40 + m) / 40 : 0);
        l = l < (64 << 8) ? l : 64 << 8;
        for (e = 5 << 8; e <= l; e += 922)
            wspot((120 << 8) + mulq15(co, R + e), (120 << 8) + mulq15(si, R + e), 192, c, 256 - e / 75);
    }
    wring(120 << 8, 120 << 8, (R + 358) * wv_z / 256, WC_HU, 256), wring(120 << 8, 120 << 8, (R - 460) * wv_z / 256, WC_HU, 90);
    for (k = 4; k >= 0; k--) {
        int32_t px = 0, py = 0;
        uint32_t f = wo.fig * 6u - (uint32_t)k * (WR / 10u);
        for (i = 0; i <= (int32_t)WN; i += 2) {
            int32_t x = (120 << 8) + mulq15(sine_i((uint32_t)i * RA[kd] * (0xFFFFFFFFu / WN) + f), R * 5 / 8);
            int32_t y = (120 << 8) - wv_y[0][i] * 2;
            if (i)
                wl(px, py, x, y, c, k ? 128 - k * 23 : 256);
            px = x, py = y;
        }
    }
    for (i = 0; i < 20; i++) {                                   /* the notes, flying out */
        uint32_t ms = now - wo.est[i].at, q = ms * 256u / 1500u;
        int32_t d, r, fade;
        if (!wo.est[i].at || ms >= 1500u)
            continue;
        d = R + 1024 + (int32_t)(wsqrt(q << 8) * 62u);           /* (the prototype's power .55) */
        fade = 256 - (int32_t)q;
        r = (wo.est[i].drum ? 1640 : 2950) * fade / 256 + 256;
        wstar((120 << 8) + mulq15(sine_i(wo.est[i].ang), d), (120 << 8) - mulq15(sine_i(wo.est[i].ang + 0x40000000u), d), r,
              wo.est[i].kick ? c : WC_HU, (int32_t)wsqrt((uint32_t)fade << 8));
    }
}

/* the band to the LCD: the rectangle that has something, now or on the last frame */
static void wput_box(uint32_t b, int all)
{
    uint32_t x, y, x0 = 240, x1 = 0, y0 = 120, y1 = 0, bx0, bx1, by0, by1;
    uint16_t bg = swap16(WC_BG);
    for (y = 0; y < 120u; y++) {
        const uint16_t *p = &cv_px[y * 240u];
        for (x = 0; x < x0 && p[x] == bg; x++) {}
        if (x == 240u)
            continue;
        if (x >= x0) {                                           /* nothing left of x0: is the row empty? */
            for (; x < 240u && p[x] == bg; x++) {}
            if (x == 240u)
                continue;
        } else
            x0 = x;
        for (x = 240; x > x1 && p[x - 1u] == bg; x--) {}
        x1 = x > x1 ? x : x1;
        y0 = y < y0 ? y : y0, y1 = y + 1u;
    }
    bx0 = x0, bx1 = x1, by0 = y0, by1 = y1;
    if (all)
        bx0 = 0, bx1 = 240, by0 = 0, by1 = 120;
    else if (wo.box[b][2]) {
        bx0 = wo.box[b][0] < bx0 ? wo.box[b][0] : bx0, by0 = wo.box[b][1] < by0 ? wo.box[b][1] : by0;
        bx1 = wo.box[b][2] > bx1 ? wo.box[b][2] : bx1, by1 = wo.box[b][3] > by1 ? wo.box[b][3] : by1;
    }
    wo.box[b][0] = (uint8_t)x0, wo.box[b][1] = (uint8_t)y0, wo.box[b][2] = (uint8_t)x1, wo.box[b][3] = (uint8_t)y1;
    cv_oy = 0;
    if (bx1 <= bx0)
        return;
    if (bx1 - bx0 < 240u)                                        /* closed up in place (forward: never over what is to come) */
        for (y = by0; y < by1; y++)
            for (x = bx0; x < bx1; x++)
                cv_px[(y - by0) * (bx1 - bx0) + x - bx0] = cv_px[y * 240u + x];
    else if (by0)
        for (x = 0; x < (by1 - by0) * 240u; x++)
            cv_px[x] = cv_px[by0 * 240u + x];
    lcd_blit(bx0, b * 120u + by0, bx1 - bx0, by1 - by0, cv_px);
}

/* the pictures' movement, once a frame: the notes, the kicks, the turns; what picture v needs */
UI_SMALL static void wview_step(const track_t *t, const wv_part_t *a, int32_t env, uint32_t v)
{
    uint32_t i, hit, kick, now = fm1_ms ? fm1_ms : 1u, dt = now - wo.last;
    uint8_t note[NTRK];
    dt = dt > 60u ? 60u : dt;
    wo.last = now;
    fm1_irq_off();                                               /* the notes that started */
    hit = vis_hit, kick = vis_kick_hit;
    vis_hit = 0, vis_kick_hit = 0;
    for (i = 0; i < NTRK; i++)
        note[i] = vis_note[i];
    fm1_irq_on();
    wo.golpe -= (int32_t)((uint32_t)(wo.golpe >> 4) * dt * 11u / 125u);
    wo.golpe = wo.golpe < 64 ? 0 : wo.golpe;
    if (kick)
        wo.golpe = 65536, wo.ola[wo.ola_n] = now, wo.ola_n = (uint8_t)((wo.ola_n + 1u) % 5u);
    for (i = 0; i < NTRK; i++)
        if (hit >> i & 1u) {
            uint32_t n = wo.est_n, dr = is_drum(&trk[i]);
            wo.est[n].at = now, wo.est[n].drum = (uint8_t)dr, wo.est[n].kick = (uint8_t)(dr && (note[i] == 35u || note[i] == 36u));
            wo.est[n].ang = dr ? (now * 2654435761u) : (uint32_t)(note[i] % 12u) * (0xFFFFFFFFu / 12u) + (note[i] / 12u) * 239000000u;
            wo.est_n = (uint8_t)((n + 1u) % 20u);
        }
    i = dt * (191400u + (uint32_t)env * 1340u + (uint32_t)(wo.golpe >> 8) * 670u);
    wo.giro += i;
    wo.fig += dt * (150400u + (uint32_t)env * 1340u);
    wo.inc = (uint32_t)(669894000 + (int32_t)mulq15(sine_i(now * 300000u), 6258) * 32768);        /* .98 +- .3 rad */
    if (a && v == 2u)
        campo_heights(t, a, env, now);
    if (v == 3u) {                                               /* 48 steps of the spectrum */
        uint32_t w = scope_w, e0 = 2;
        for (i = 0; i < VIS_FFT; i++)
            vis_l[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        vis_fft();
        for (i = 0; i < 48u; i++) {
            uint32_t e1 = 2u + i * i * 88u / 1000u + i / 8u, k = e0, lg = 0;
            int32_t m = 0, x;
            for (e1 = e1 > 250u ? 250u : e1; k <= e1 || k == e0; k++) {
                int32_t p = vis_re[k] < 0 ? -vis_re[k] : vis_re[k], q = vis_im[k] < 0 ? -vis_im[k] : vis_im[k];
                p = p > q ? p + q / 2 : q + p / 2;
                m = p > m ? p : m;
            }
            e0 = e1;
            while ((m >> lg) > 1)
                lg++;
            x = m < 2 ? 0 : clamp(((int32_t)lg * 8 + (((m << 3) >> lg) & 7) - 6) * 255 / 70, 0, 255);
            wo.bar[i] = (uint8_t)(x > wo.bar[i] ? (x + wo.bar[i]) / 2 : wo.bar[i] - (wo.bar[i] - x) / 5 - (wo.bar[i] > x));
        }
    }
}
UI_SMALL static void wview_draw(const track_t *t, const wv_part_t *a, uint32_t world, uint32_t kd, int32_t env, uint32_t v, uint32_t now)
{
    uint16_t c = WC_AC[world];
    if (v == 1u)
        view_objeto(t, a, c, env);
    else if (v == 2u)
        view_campo(c);
    else
        view_orbita(c, kd, env, now);
}
UI_SMALL static void wave_view(const track_t *t, const wv_part_t *a, uint32_t world, uint32_t kd, int32_t env, int fresh)
{
    static const char *const N[3] = {"OBJETO", "CAMPO", "ORBITA"};
    uint32_t i, now = fm1_ms ? fm1_ms : 1u, v = wv_view;
    wview_step(t, a, env, v);
    for (i = 0; i < 2u; i++) {
        uint32_t k, n = 4;
        cv_begin(240, 120, WC_BG);
        cv_oy = -(int32_t)i * 120;
        wv_z = now - wv_view_at;                                 /* 650 ms, easing out */
        wv_z = wv_z < 650 ? (650 - wv_z) * 256 / 650 : 0;
        wv_z = 256 - (wv_z * wv_z >> 8) * wv_z / 366;
        if (a && a->have)
            wview_draw(t, a, world, kd, env, v, now);
        wv_z = 256;
        wave_count();
        if (!i && wave_rec())                                    /* recording: said in the corner */
            wtxt(wave_rec(), 228, 9, 7, WC_OR, 256, 1);
        if (i) {                                                 /* the foot: a message, the view's name, the knob that turns */
            for (k = 0; k < 4u; k++)
                if (wv_k.at[k] && now - wv_k.at[k] < 1400u && (n == 4u || wv_k.at[k] > wv_k.at[n]))
                    n = k;
            if (ui.msg_t || (wv_name && now - wv_view_at < 1300u)) {
                const char *s = ui.msg_t ? ui.msg : N[v - 1u];
                int32_t x = 120 - ((int32_t)str_len(s) * 9 - 3) / 2, al = ui.msg_t ? 256 : clamp((int32_t)(1300u - (now - wv_view_at)) * 5 / 8, 0, 256);
                wtxt(s, x, 214, 9, WC_HU, al, 0);
                if (v == 3u && !ui.msg_t)                        /* ORBITA's accent */
                    wl((x << 8) + 640, 212 << 8, (x << 8) + 1024, 210 << 8, WC_HU, al);
            } else if (n < 4u) {
                char b[12];
                int32_t x = t->p[ENG_PHASE.macro[n]];
                uint16_t cc = world == 1u ? WC_HU : WC_OR;
                fmt_int(b, x);
                wtxt(ENG_PHASE.edit[ENG_PHASE.macro[n] - P_E0].label, 12, 221, 8, WC_HU, 210, 0);
                wtxt(b, 228, 221, 8, cc, 256, 1);
                wh(60, 196, 225, WC_HU, 77), wh(60, 60 + x * 136 / 127, 225, cc, 256);
            }
        }
        wput_box(i, fresh);
    }
}
