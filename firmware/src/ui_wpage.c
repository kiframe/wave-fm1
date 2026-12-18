/* SPDX-License-Identifier: GPL-3.0-only */
/* The pages of the WAVE sounds. FX tapped: one effect a page, four knobs (ECO REVERB CHORUS PHASER SATURADOR DRUM BOOST
 * RING MOD), the sound's picture bent by it. ENV tapped: the envelope, then the filter. The drum track on a WAVE kit:
 * its three pieces. The figure goes alone, the head and the knobs only when they change (as ui_wave.c). */
enum { WPG_FX = 1, WPG_ENV = 8, WPG_N = 10, WPG_SEQ = 10, WPG_ARP, WPG_SCL, WPG_LFO, WPG_EDIT, WPG_LIVE, WPG_SAVE, WPG_ALL };
static int32_t wm_val(uint32_t pg, uint32_t i);
static void wm_text(uint32_t pg, uint32_t i, char *b);
static int wm_turn(uint32_t pg, uint32_t i, int32_t s);
static const char *wm_label(uint32_t pg, uint32_t i);
static void wm_body(const track_t *t, uint32_t pg, uint16_t c, uint32_t now);
static const char *const WM_NAME[WPG_ALL - WPG_SEQ];
static const char *const WPG_NAME[WPG_N - 1] = {"ECO", "REVERB", "CHORUS", "PHASER", "SATURADOR", "DRUM BOOST", "RING MOD", "ENVOLVENTE", "FILTRO"};
static const char *const WPG_LAB[WPG_N - 1][4] = {
    {"TIEMPO", "REPITE", "TONO", "CANT"}, {"SIZE", "BRILLO", "GRAVES", "CANT"}, {"VELOC", "PROF", "ANCHO", "CANT"},
    {"VELOC", "PROF", "RESO", "CANT"}, {"DRIVE", "TONO", "FORMA", "MEZCLA"}, {"DRIVE", "CRUNCH", "BOOM", "ATAQUE"},
    {"FREC", "BAILE", "TONO", "MEZCLA"}, {"ATAQUE", "DECAY", "SUST", "RELEASE"}, {"CORTE", "RESO", "ENV", "DECAY"}};
static const char *const WDR_LAB[2][4] = {{"TUNE", "DECAY", "COLOR", "NIVEL"}, {"ATAQUE", "HOLD", "DECAY", "CAIDA"}};
static const char *const WDR_N[3] = {"BOMBO", "SNARE", "HAT"};
static uint8_t wpg_last[2] = {WPG_FX, WPG_ENV};
static struct { uint32_t sig[5], at[4]; uint8_t pg, sel; uint8_t hit[3]; } wp;
/* knob i of the page pg (0: the drum screen): where its value lives. b: a byte of wx, v: SLOOP's own; inv: turned round */
typedef struct { uint8_t *b; int16_t *v; int16_t lo, hi; uint8_t inv; } wknob_t;
UI_SMALL static wknob_t wpage_knob(uint32_t pg, uint32_t i)
{
    static const uint8_t GL[3][3] = {{G_DTIME, G_DFDBK, G_DCOLOR}, {G_RSIZE, G_RDAMP, 0}, {G_CRATE, G_CDEPTH, 0}};
    static const uint8_t SEND[3] = {P_DLY, P_REV, P_CHOR}, RK[4] = {WX_PHAS, WX_SAT, WX_BOOST, WX_RING};
    static const uint8_t DK[3][4] = {{WD_TUNE, WD_DEC, WD_COLOR, WD_LEVEL}, {WD_ATK, WD_HOLD, WD_DEC, WD_FALL}, {WD_CUT, WD_RES, WD_FENV, WD_FDEC}};
    static const uint8_t PE1[4] = {P_ATK, P_DEC, P_SUS, P_REL};
    track_t *t = TSEL;
    uint32_t k = (uint32_t)(t - trk);
    int dr = is_drum(t);
    wknob_t q = {0, 0, 0, 127, 0};
    if (pg >= 1u && pg <= 3u) {
        if (i == 3u) {
            if (dr && pg < 3u)
                q.v = &song.g[pg == 1u ? G_DRDLY : G_DRREV];
            else if (!dr)
                q.v = &t->p[SEND[pg - 1u]];                      /* (the drums have no chorus send in SLOOP) */
        } else if (i == 2u && pg > 1u)
            q.b = pg == 2u ? &wx.locut : &wx.width;
        else {
            uint32_t g = GL[pg - 1u][i];
            q.v = &song.g[g], q.lo = GP[g].min, q.hi = GP[g].max, q.inv = g == G_RDAMP;
        }
    } else if (pg >= 4u && pg <= 7u)
        q.b = &wx.r[k][RK[pg - 4u] + i];
    else if (dr)
        q.b = &wx.d[wv_dp][DK[!pg ? 0u : pg - 7u][i]];
    else if (pg == 8u)
        q.v = &t->p[PE1[i]];
    else if (i < 2u)
        q.v = &t->p[i ? P_E6 : P_E5];
    else
        q.b = &wx.r[k][i == 2u ? WX_FENV : WX_FDEC];
    return q;
}
static int32_t wknob_get(const wknob_t *q)                       /* 0 .. 127 on the rail */
{
    int32_t v = q->b ? *q->b : q->v ? (*q->v - q->lo) * 127 / (q->hi - q->lo) : 0;
    return q->inv ? 127 - v : v;
}
static const char *wpage_label(uint32_t pg, uint32_t i)
{
    if (is_drum(TSEL) && (!pg || pg == 8u))
        return WDR_LAB[pg ? 1 : 0][i];
    return WPG_LAB[(pg ? pg : 1u) - 1u][i];
}
/* a knob turned on one of our screens: 1 when it was ours */
UI_SMALL static int wave_turn(uint32_t i, int32_t s)
{
    uint32_t pg = wv_pg;
    wknob_t q;
    if (!ui.home || !wave_mine() || (!pg && !is_drum(TSEL)))
        return 0;
    if (pg >= WPG_SEQ) {
        wm_turn(pg, i, s);
        wp.at[i] = fm1_ms ? fm1_ms : 1u;
        return 1;
    }
    q = wpage_knob(pg, i);
    s = accel(EN_K1 + i, s, q.hi - q.lo);
    if (q.inv)
        s = -s;
    if (q.b)
        *q.b = (uint8_t)clamp(*q.b + s, 0, 127);
    else if (q.v)
        *q.v = (int16_t)clamp(*q.v + s, q.lo, q.hi);
    else
        ui_message("NO EN BATERIA");
    wp.at[i] = fm1_ms ? fm1_ms : 1u;
    return 1;
}
/* FX (fam 0) or ENV (1) tapped on a sound of ours: its page, the next one. 0: not for us */
UI_SMALL static int wave_open(uint32_t fam)
{
    uint32_t a = fam ? WPG_ENV : WPG_FX, b = fam ? WPG_N : WPG_ENV;
    if (!wave_mine() || ui.menu)
        return 0;
    if (ui.home && wv_pg >= a && wv_pg < b)
        wv_pg = (uint8_t)(wv_pg + 1u < b ? wv_pg + 1u : a);
    else
        wv_pg = wpg_last[fam];
    wpg_last[fam] = wv_pg;
    memset(wp.at, 0, sizeof wp.at);
    ui.home = 1, vis_on = 0, ui.entry_open = 0, ui.hot_t = 0, song.seq_mode = 0, ui.force = 1;
    return 1;
}
/* EDIT tapped on our screens: another picture, the next drum piece. 0: not for us */
UI_SMALL static int wave_edit(void)
{
    if (!ui.home || !wave_mine())
        return 0;
    if (is_drum(TSEL)) {
        wv_dp = (uint8_t)((wv_dp + 1u) % 3u);
        ui_message(WDR_N[wv_dp]), ui.force = 1;
        return 1;
    }
    if (!wv_pg)
        return wave_select(1);
    wv_img[song.sel] = (uint8_t)(wave_img() % 3u + 1u), wv_img_of[song.sel] = (uint8_t)(TSEL->preset + 1u);
    return 1;
}
/* PRESETS on our screens: the sounds of this kind; on the drums the chosen piece. 0: not for us */
UI_SMALL static int wave_preset(int32_t s)
{
    uint32_t i, k;
    if (!ui.home || !wave_mine())
        return 0;
    if (is_drum(TSEL)) {
        uint32_t own = (drum_kit() - DRUM_WV) % WD_KITS, p = wx.d[wv_dp][WD_PICK];
        p = p ? p - 1u : own;
        p = (uint32_t)(((int32_t)p + s % (int32_t)WD_KITS + (int32_t)WD_KITS) % (int32_t)WD_KITS);
        wx.d[wv_dp][WD_PICK] = (uint8_t)(p == own ? 0u : p + 1u);
        ui_message(WD_PZ[wv_dp][p].name);
        return 1;
    }
    k = WV_PRE[TSEL->preset % WV_NPRE][1];
    for (i = 0; i < 6u && WV_ORD[k][i] != TSEL->preset; i++) {}
    i = (uint32_t)(((int32_t)(i % 6u) + s % 6 + 6) % 6);
    fm1_irq_off();
    sound_change(TSEL);
    fm1_irq_on();
    apply_preset_to(TSEL, WV_ORD[k][i]);
    ui_message(PHASE_PRESETS[TSEL->preset % WV_NPRE].name);
    return 1;
}
static int32_t wd_wave(const wpiece_t *z, uint32_t u, int32_t pos)                  /* its cycle: 64 points, +-14000 */
{
    uint32_t w = 32768u + z->warp * 220u, f = (uint32_t)clamp(pos, 0, 127) * 4u * 256u / 127u, f0 = f >> 8, f1 = f0 < 4u ? f0 + 1u : 4u, j;
    const int16_t *A = WD_TAB[z->tab][f0] + WV_OFF[2], *B = WD_TAB[z->tab][f1] + WV_OFF[2];
    int32_t r, a, b;
    u &= 0xFFFFu;
    u = u < w ? u * 32768u / w : 32768u + (u - w) * 32768u / (65536u - w);
    j = u >> 10, r = (int32_t)((u >> 2) & 255u);
    a = A[j] + (((A[(j + 1u) & 63u] - A[j]) * r) >> 8), b = B[j] + (((B[(j + 1u) & 63u] - B[j]) * r) >> 8);
    return a + (((b - a) * (int32_t)(f & 255u)) >> 8);
}
/* a drum piece: its wave in a ring that jumps when it sounds */
UI_SMALL static void wpiece(uint32_t l, int32_t x, int32_t y, int32_t R, int on)
{
    const wpiece_t *z = wd_piece(drum_kit() - DRUM_WV, l);
    uint16_t c = WC_AC[z->world];
    int32_t i, h = wp.hit[l], px = 0, py = 0, a = on ? 256 : 140, pos = z->color + wx.d[l][WD_COLOR] - 64 + h * z->move / 320;
    R += h * 1024 / 255;
    wring(x << 8, y << 8, R, c, a);
    if (on)
        wring(x << 8, y << 8, R + 920, c, 115);
    for (i = 1; i <= 3 && h > 12; i++)
        wring(x << 8, y << 8, R + i * (768 + h * 5), c, h * (60 - i * 14) / 100);
    for (i = 0; i <= 60; i++) {
        int32_t xx = (x << 8) - R * 25 / 32 + R * 25 / 16 * i / 60;
        int32_t yy = (y << 8) - mulq15(mulq15(wd_wave(z, (uint32_t)i * 65535u / 60u, pos), sine_i((uint32_t)i * 35791394u)) * 2, R * 48 / 100 * 2) / 2;
        if (i)
            wl(px, py, xx, yy, on ? WC_HU : c, on ? 256 : 190);
        px = xx, py = yy;
    }
}
UI_SMALL static void wcent(const char *s, int32_t x, int32_t y, int32_t h, uint16_t c, int32_t a)
{
    wtxt(s, x - (int32_t)str_len(s) * h / 2, y, h, c, a, 0);
}
static int32_t wlog2(uint64_t v)                                 /* Q8 */
{
    int32_t n = 0;
    while (v >> n > 1u)
        n++;
    return n * 256 + (int32_t)((n >= 8 ? v >> (n - 8) : v << (8 - n)) & 255u);
}
/* the filter's curve at column i of 107, cutoff k (0..127), height in pixels over the foot */
UI_SMALL static int32_t wcurve(int32_t i, int32_t k, int32_t res, int hp)
{
    int32_t e = clamp(i * 1574 / 107 - k * 1574 / 127, -768, 700), db;
    uint32_t w2 = pow2_q16(2 * e) >> 4;                          /* (f / fc)^2, Q12 */
    uint32_t q = (2000u - (uint32_t)res * 1850u / 127u) * 4096u / 1000u / 10u * 7u;         /* damping Q12 */
    int64_t d = 4096 - (int64_t)w2;
    uint64_t m = (uint64_t)(d * d) + (((uint64_t)q * q >> 12) * w2);                        /* Q24 */
    db = 24 * 256 - wlog2(m + 1u);                               /* -2 log2 |H| */
    if (hp)
        db += 2 * (wlog2(w2 + 1u) - 12 * 256);
    return clamp((30 * 256 + db * 3) * 23 / 2560, 0, 122);
}
UI_SMALL static void wpage_env(const track_t *t, uint32_t pg, uint16_t c)
{
    int32_t y0 = 178 << 8, H = 108, px = 0, py = 0, i, k, x[5], y[5], n = 0;
    int dr = is_drum(t);
    wh(13, 227, 178, WC_HU, 64);
    if (pg == 8u && !dr) {
        int32_t s = t->p[P_SUS];
        x[0] = 14 + t->p[P_ATK] * 56 / 127, x[1] = x[0] + 6 + t->p[P_DEC] * 50 / 127, x[2] = x[1] + 34, x[3] = x[2] + 8 + t->p[P_REL] * 56 / 127;
        y[0] = 178 - H, y[1] = y[2] = 178 - H * s / 127, y[3] = 178;
        for (k = 0; k < 4; k++)
            for (i = k == 2 ? 12 : 0; i <= 12; i++) {
                int32_t xa = k ? x[k - 1] : 14, e = 32768 - wexp((uint32_t)i * (k ? 123u : 92u)), v, X, Y;
                v = !k ? e * 100 / 95 : k == 1 ? 32768 - e * (127 - s) / 127 : k == 2 ? s * 258 : s * (32768 - e) / 127;
                X = (xa << 8) + (x[k] - xa) * 256 * i / 12, Y = y0 - v * H / 128;
                if (n++)
                    wl(px, py, X, Y, WC_HU, 256);
                px = X, py = Y;
            }
        wl(px, py, x[3] << 8, y0, WC_HU, 256), n = 4;
        for (i = 0; i < n; i++)
            wv(x[i], y[i], 178, WC_HU, 56), wspot(x[i] << 8, y[i] << 8, 640, WC_HU, 256);
        return;
    }
    if (pg == 8u) {                                              /* a drum piece: 600 ms of its level */
        const uint8_t *w = wx.d[wv_dp];
        const wpiece_t *z = wd_piece(drum_kit() - DRUM_WV, wv_dp);
        uint32_t A = 1u + w[WD_ATK] * w[WD_ATK] * 120u / 16129u, h = w[WD_HOLD] * w[WD_HOLD] * 350u / 16129u;
        uint32_t D = (uint32_t)(((uint64_t)z->d10x * 128u * wd_pow((64 - (int32_t)w[WD_DEC]) * 6)) >> 16);                  /* 1/s Q8 */
        for (i = 0; i <= 107; i++) {
            uint32_t m = (uint32_t)i * 600u / 107u, v = m < A ? m * 32768u / A : m < A + h ? 32768u : (uint32_t)wexp((m - A - h) * D / 1000u * 369u >> 8);
            int32_t X = (13 + i * 2) << 8, Y = y0 - (int32_t)v * H / 128;
            if (i)
                wl(px, py, X, Y, WC_HU, 256);
            px = X, py = Y;
        }
        return;
    }
    {
        int32_t fc = dr ? clamp((int32_t)wd_piece(drum_kit() - DRUM_WV, wv_dp)->cut + (wx.d[wv_dp][WD_CUT] - 64) * 2, 0, 127) : clamp((t->p[P_E5] - 14) * 127 / 115, 0, 127);
        int32_t rs = dr ? wx.d[wv_dp][WD_RES] : t->p[P_E6], fe = dr ? wx.d[wv_dp][WD_FENV] : wx.r[t - trk][WX_FENV];
        int32_t op = clamp(fc + (wlog2(1016u + (uint32_t)fe * 64u) - wlog2(1016u)) * 127 / 2099, 0, 127);
        for (k = 1; k >= 0; k--)
            for (i = 0; i <= 107; i++) {                         /* where the envelope opens it, then where it rests */
                int32_t X = (13 + i * 2) << 8, Y = y0 - (wcurve(i, k ? op : fc, rs, dr && wv_dp == 2u) << 8);
                if (i && (!k || (i & 3) < 2))
                    wl(px, py, X, Y, k ? c : WC_HU, k ? 190 : 256);
                px = X, py = Y;
            }
    }
}
static void wpage_bend(uint32_t pg, int32_t env)                 /* how the effect bends the picture (ui_wave.c wbend) */
{
    const uint8_t *r = wx.r[song.sel];
    wknob_t q = wpage_knob(pg, 3);
    int32_t a = wknob_get(&q);
    memset(&wb, 0, sizeof wb);
    wb.on = 1, wb.t = fm1_ms;
    switch (pg) {
    case 1: wb.eco = a; break;
    case 2: wb.ex = a; break;
    case 3: wb.cho = a; break;
    case 4: wb.tw = a; break;
    case 5: wb.sp = a * (32 + r[WX_SAT]) / 127; break;
    case 6: wb.sp = r[WX_BOOST] > r[WX_BOOST + 1] ? r[WX_BOOST] : r[WX_BOOST + 1], wb.ex = (r[WX_BOOST + 2] * (wo.golpe >> 8)) >> 8; break;
    case 7: wb.vb = a; break;
    default: wb.on = 0; break;
    }
    (void)env;
}
/* the page or the drum screen; a, world, kd, env as wave_screen has them */
UI_SMALL static void wave_page(const track_t *t, const wv_part_t *a, uint32_t world, uint32_t kn, int32_t env, int fresh)
{
    uint32_t i, h, pg = wv_pg, now = fm1_ms ? fm1_ms : 1u;
    int dr = is_drum(t);
    const wpiece_t *z = dr ? wd_piece(drum_kit() - DRUM_WV, wv_dp) : 0;
    uint16_t c;
    char b[12];
    world = dr ? z->world : world, c = WC_AC[world];
    if (fresh) {
        lcd_fill(0, 0, 240, 240, WC_BG);
        memset(wp.sig, 0, sizeof wp.sig);
    }
    for (i = 0; i < 3u; i++) {                                   /* the hits, fading */
        if (wd_hit[i])
            wd_hit[i] = 0, wp.hit[i] = 255;
        wp.hit[i] = (uint8_t)(wp.hit[i] * 13u / 16u);
    }
    wview_step(t, a, env, wave_img());
    h = str_hash(2166136261u ^ (song.sel + pg * 8u + wv_dp * 256u + world * 1024u), ui.msg_t ? ui.msg : dr ? z->name : PHASE_PRESETS[t->preset % WV_NPRE].name) | 1u;
    if (h != wp.sig[0]) {
        wp.sig[0] = h;
        wcan(0, 0, 240, 43);
        wring(25 << 8, 25 << 8, 13 << 8, c, 256), wring(25 << 8, 25 << 8, 2714, c, 130);
        b[0] = dr ? 'D' : (char)WV_KIND(t->preset), b[1] = 0;
        wtxt(b, 22, 20, 9, c, 256, 0);
        if (ui.msg_t)
            wtxt(ui.msg, 48, 20, 9, WC_HU, 256, 0);
        else {
            wtxt(pg >= WPG_SEQ ? WM_NAME[pg - WPG_SEQ] : pg ? WPG_NAME[pg - 1u] : WDR_N[wv_dp], 48, 20, 9, WC_HU, 256, 0);
            if (wave_rec())
                wtxt(wave_rec(), 228, 20, 8, WC_OR, 256, 1);
            else
                wtxt(dr ? pg ? WDR_N[wv_dp] : z->name : PHASE_PRESETS[t->preset % WV_NPRE].name, 228, 20, pg == 6u || pg == 8u ? 6 : 8, WC_HU, 154, 1);
        }
        if (pg && pg < WPG_SEQ)
            for (i = 0; i < (pg < 8u ? 7u : 2u); i++) {
                int on = i == (pg < 8u ? pg - 1u : pg - 8u);
                wh(48 + (int32_t)i * 14, 57 + (int32_t)i * 14, 37, on ? WC_OR : WC_HU, on ? 256 : 77);
            }
        wput();
    }
    for (i = 0; i < 4u; i++) {
        wknob_t q = pg >= WPG_SEQ ? (wknob_t){0, 0, 0, 127, 0} : wpage_knob(pg, i);
        int on = wp.at[i] && now - wp.at[i] < 1400u;
        int32_t v = pg >= WPG_SEQ ? wm_val(pg, i) : wknob_get(&q), x = 12 + (int32_t)i * 56, p = x + v * 47 / 127;
        uint16_t cc = on ? (world == 1u ? WC_HU : WC_OR) : WC_HU;
        if (pg >= WPG_SEQ) {
            const char *lb = wm_label(pg, i);
            if (pg == WPG_SAVE)
                continue;
            h = v * 3u + on * 1024u + pg * 4096u + wv_dp * 65536u + song.sel * 262144u;
            wm_text(pg, i, b);
            h = str_hash(h, b) | 1u;
            if (h == wp.sig[1u + i])
                continue;
            wp.sig[1u + i] = h;
            wcan(8 + (int32_t)i * 56, 198, 56, 33);
            wh(x, x + 48, 208, cc, on ? 154 : 92), wh(x, p, 208, cc, on ? 256 : 205), wv(p, 200, 217, cc, 256);
            cv_rect(p - 2 - wv_ox, 206, 5, 5, WC_BG);
            wring(p << 8, 208 << 8, 614, cc, 256);
            wtxt(on || (pg == WPG_ARP && i < 3u) ? b : lb, x, 221, str_len(on ? b : lb) > 6u ? 6 : 8, cc, on ? 256 : 210, 0);
            wput();
            continue;
        }
        h = 1u + (uint32_t)v * 2u + (uint32_t)on * 512u + (pg + 16u * (uint32_t)dr + wv_dp * 32u) * 1024u + world * 262144u;
        if (h == wp.sig[1u + i])
            continue;
        wp.sig[1u + i] = h;
        wcan(8 + (int32_t)i * 56, 198, 56, 33);
        wh(x, x + 48, 208, cc, on ? 154 : 92), wh(x, p, 208, cc, on ? 256 : 205), wv(p, 200, 217, cc, 256);
        cv_rect(p - 2 - wv_ox, 206, 5, 5, WC_BG);
        wring(p << 8, 208 << 8, 614, cc, 256);
        if (on) {
            if (q.v && pg == 1u && !i)
                str_cpy(b, N_DLY[(uint32_t)*q.v % NELEM(N_DLY)], sizeof b);
            else if (dr && !pg && !i)
                fmt_int(b, (v - 64) * 12 / 64);
            else
                fmt_int(b, v);
        }
        h = str_len(wpage_label(pg, i));
        wtxt(on ? b : wpage_label(pg, i), x, 221, !on && h > 6u ? 6 : 8, cc, on ? 256 : 210, 0);
        wput();
    }
    if (pg >= WPG_SEQ && pg != WPG_EDIT) {
        wm_body(t, pg, c, now);
        return;
    }
    if (pg >= 8u) {
        wcan(12, 52, 217, 130);
        wpage_env(t, pg, c);
        wput();
        return;
    }
    if (dr && !pg) {                                             /* the three pieces, then the fall of the chosen one */
        const uint8_t *w = wx.d[wv_dp];
        uint32_t D = (uint32_t)(((uint64_t)z->d10x * 128u * wd_pow((64 - (int32_t)w[WD_DEC]) * 6)) >> 16), m;
        wcan(5, 46, 230, 101);
        for (i = 0; i < 3u; i++) {
            const wpiece_t *q = wd_piece(drum_kit() - DRUM_WV, i);
            wpiece(i, 44 + (int32_t)i * 76, 92, i == wv_dp ? 30 << 8 : 24 << 8, i == wv_dp);
            wcent(q->name, 45 + (int32_t)i * 76, 133, 7, WC_HU, i == wv_dp ? 256 : 128);
        }
        wh(35 + wv_dp * 76, 54 + wv_dp * 76, 144, WC_OR, 256);
        wput();
        wcan(12, 150, 216, 46);
        for (i = 0; i < 72u; i++) {
            int32_t e, r;
            m = i * 600u / 71u;
            e = wexp(m * D / 1000u * 369u >> 8) * (w[WD_LEVEL] * 21 / 127) >> 7;
            r = (int32_t)(((i * 2654435761u) >> 24) * z->noise >> 7);
            e = e * (256 - r) >> 8;
            wl((13 + (int32_t)i * 3) << 8, (174 << 8) - e, (13 + (int32_t)i * 3) << 8, (174 << 8) + e + 64, i % 6u ? c : WC_HU, 90 + (e > 2560 ? 2560 : e) * 166 / 2560);
        }
        wput();
        return;
    }
    wcan(32, 45, 176, 149);
    wv_z = 190;
    if (pg < WPG_SEQ)
        wpage_bend(pg, env);
    else
        wb.on = 0;
    if (dr)
        wpiece(wv_dp, 120, 120, (54 << 8) + wp.hit[wv_dp] * 12, 1);
    else if (a && a->have)
        wview_draw(t, a, world, kn, env, wave_img(), now);
    wb.on = 0;
    wv_z = 256;
    wave_count();
    wput();
}
