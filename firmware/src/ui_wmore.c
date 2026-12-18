/* SPDX-License-Identifier: GPL-3.0-only */
/* The rest of the WAVE screens, as the web prototype has them: SEQ (the sixteen white keys are the steps), ARP, ESCALA,
 * LFO, EDIT, LIVE (mutes, solos and repeats on the keys) and SAVE. Pages of ui_wpage.c from WPG_SEQ on: their knobs,
 * their keys and what they draw between the head and the knobs. They write SLOOP's own steps and parameters. */
static const char *const WM_NAME[WPG_ALL - WPG_SEQ] = {"SEQ", "ARP", "ESCALA", "LFO", "EDIT", "LIVE", "SAVE"};
static const char *const WM_LAB[WPG_ALL - WPG_SEQ][4] = {
    {"NOTA", "LARGO", "FUERZA", "REPITE"}, {"MODO", "VELOC", "OCTAVA", "LARGO"}, {"TONICA", "ESCALA", "ACORDE", "TRANSP"},
    {"VELOC", "CANT", "FORMA", "DESTINO"}, {"TABLA", "DRIVE", "ANCHO", "IMAGEN"}, {"FILT", "RESO", "ECO", "CRUSH"}, {"", "", "", ""}};
static const uint8_t WM_LANE[3] = {0, 2, 4};                      /* kick, snare, closed hat (drums.c LANE_NOTE) */
static const uint8_t WM_LV[4] = {LV_GHOST, LV_SOFT, LV_NORM, LV_HARD};
static const uint8_t WM_SCL[12] = {0, 1, 2, 3, 8, 9, 4, 7, 5, 6, 12, 13};              /* the prototype's scales in N_SCALE */
static const char *const WM_SCLN[12] = {"LIBRE", "MAYOR", "MENOR", "DORICA", "FRIGIA", "LIDIA", "MIXOLIDIA", "ARMONICA", "P.MAYOR", "P.MENOR", "BLUES", "TONOS"};
static const uint16_t WM_SCLB[12] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x9AD, 0x295, 0x4A9, 0x4E9, 0x555};
static const char *const WM_AM[5] = {"OFF", "SUBE", "BAJA", "VAIVEN", "AZAR"};
static const char *const WM_CH[6] = {"OFF", "TRIADA", "SEPTIMA", "NOVENA", "SUS4", "POWER"};
static const char *const WM_LW[5] = {"SENO", "TRIANG", "SIERRA", "CUADRADA", "AZAR"};
static const char *const WM_LD[4] = {"POS", "FILTRO", "TONO", "VOLUMEN"};
static const uint8_t WM_LDP[4] = {P_LD_SHP, P_LD_FLT, P_LD_PIT, P_LD_AMP};
static const char *const WM_IMG[3] = {"OBJETO", "CAMPO", "ORBITA"};
static struct { uint8_t sel, open, ldst[NPART], rep; uint32_t sig, lf; } wm;
static int wslot_used(uint32_t s);
static int wslot_save(uint32_t s);
static int wslot_load(uint32_t s);

static uint32_t wm_len(const track_t *t, uint32_t i)
{
    uint32_t n = 1;
    while (i + n < 16u && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
static void wm_setlen(track_t *t, uint32_t i, uint32_t L)
{
    uint32_t j;
    for (j = 1; i + j < 16u; j++) {
        step_t *s = &t->step[i + j];
        if (j < L) {
            if (s->time == ST_NOTE && s->n)
                break;
            s->time = ST_TIE, s->n = 0;
        } else {
            if (s->time != ST_TIE)
                break;
            s->time = ST_REST, s->n = 0;
        }
    }
}
static uint32_t wm_scl(void)                                     /* the song's scale as the prototype numbers it */
{
    uint32_t i;
    for (i = 0; i < 12u; i++)
        if (WM_SCL[i] == (uint32_t)TSEL->p[P_SCALE])
            return i;
    return 0;
}
static uint32_t wm_ldst(const track_t *t)                        /* where the LFO goes: the first destination that is on */
{
    uint32_t i, k = (uint32_t)(t - trk) % NPART;
    for (i = 0; i < 4u; i++)
        if (t->p[WM_LDP[i]])
            return wm.ldst[k] = (uint8_t)i;
    return wm.ldst[k] & 3u;
}
static int32_t wm_lamt(const track_t *t) { int32_t v = t->p[WM_LDP[wm_ldst(t)]]; return v < 0 ? -v : v; }
static void wm_lput(track_t *t, uint32_t d, int32_t a)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        t->p[WM_LDP[i]] = 0;
    wm.ldst[(uint32_t)(t - trk) % NPART] = (uint8_t)d;
    t->p[WM_LDP[d]] = (int16_t)(d == 3u ? a : a > 63 ? 63 : a);
}
static const char *wm_label(uint32_t pg, uint32_t i)
{
    static const char *const D[4] = {"TABLA", "DRIVE", "RUIDO", "WARP"};
    return pg == WPG_EDIT && is_drum(TSEL) ? D[i] : WM_LAB[pg - WPG_SEQ][i];
}
/* knob i of page pg, 0..127 on the rail */
UI_SMALL static int32_t wm_val(uint32_t pg, uint32_t i)
{
    track_t *t = TSEL;
    int dr = is_drum(t);
    uint32_t k = (uint32_t)(t - trk) % NPART;
    switch (pg) {
    case WPG_SEQ:
        if (dr) {
            const dstep_t *d = &t->dstep[wm.sel];
            uint32_t l = WM_LANE[wv_dp], j;
            if (!i)
                return wv_dp * 63;
            if (!dstep_has(d, l) || i == 1u)
                return 0;
            if (i == 3u)
                return (int32_t)dstep_rat(d, l) * 127 / 3;
            for (j = 0; j < 3u && WM_LV[j] != dstep_lvl(d, l); j++) {}
            return (int32_t)j * 127 / 3;
        } else {
            const step_t *s = &t->step[wm.sel];
            if (!step_on(s))
                return 0;
            return !i ? (clamp(s->note[0], 24, 96) - 24) * 127 / 72 : i == 1u ? ((int32_t)wm_len(t, wm.sel) - 1) * 127 / 15 : i == 2u ? s->vel : (s->rat & 3) * 127 / 3;
        }
    case WPG_ARP:
        return !i ? clamp(t->p[P_AMODE], 0, 4) * 127 / 4 : i == 1u ? t->p[P_ARATE] * 127 / 5 : i == 2u ? (t->p[P_AOCT] - 1) * 127 / 3 : t->p[P_AGATE];
    case WPG_SCL:
        return !i ? t->p[P_ROOT] * 127 / 11 : i == 1u ? (int32_t)wm_scl() * 127 / 11 : dr ? 0 : i == 2u ? t->p[P_CHORD] * 127 / 5 : (clamp(t->p[P_TRANS], -12, 12) + 12) * 127 / 24;
    case WPG_LFO:
        return dr ? 0 : !i ? t->p[P_LRATE] : i == 1u ? wm_lamt(t) * (wm_ldst(t) == 3u ? 1 : 2) : i == 2u ? t->p[P_LWAVE] * 127 / 4 : (int32_t)wm_ldst(t) * 127 / 3;
    case WPG_EDIT:
        if (dr)
            return !i ? 0 : wx.d[wv_dp][i == 1u ? WD_COLOR : i == 2u ? WD_RES : WD_FALL];
        return !i ? t->p[P_E0] * 127 / (WV_NT - 1) : i == 1u ? t->p[P_DIST] : i == 2u ? t->p[P_DETUNE] : ((int32_t)wave_img() - 1) * 127 / 2;
    case WPG_LIVE:
        return !i ? song.g[G_FILT] + 64 : i == 1u ? (wv_djq - 8) * 127 / 112 : i == 2u ? song.g[G_DMIX] : song.g[G_DUST];
    default:
        (void)k;
        return 0;
    }
}
UI_SMALL static void wm_text(uint32_t pg, uint32_t i, char *b)
{
    track_t *t = TSEL;
    int dr = is_drum(t);
    int32_t v = wm_val(pg, i);
    b[0] = '-', b[1] = '-', b[2] = 0;
    switch (pg) {
    case WPG_SEQ:
        if (dr) {
            if (!i)
                str_cpy(b, WDR_N[wv_dp], 12);
            else if (dstep_has(&t->dstep[wm.sel], WM_LANE[wv_dp]) && i > 1u) {
                if (i == 2u)
                    fmt_int(b, v);
                else
                    b[0] = 'X', fmt_int(b + 1, v * 3 / 127 + 1);
            }
        } else if (step_on(&t->step[wm.sel])) {
            if (!i)
                note_name(b, t->step[wm.sel].note[0]);
            else if (i == 3u)
                b[0] = 'X', fmt_int(b + 1, (t->step[wm.sel].rat & 3) + 1);
            else
                fmt_int(b, i == 1u ? (int32_t)wm_len(t, wm.sel) : v);
        }
        break;
    case WPG_ARP:
        if (!i)
            str_cpy(b, WM_AM[clamp(t->p[P_AMODE], 0, 4)], 12);
        else if (i == 1u)
            str_cpy(b, N_DIV[(uint32_t)t->p[P_ARATE] % 6u], 12);
        else
            fmt_int(b, i == 2u ? t->p[P_AOCT] : v);
        break;
    case WPG_SCL:
        if (!i)
            note_name(b, 60u + (uint32_t)t->p[P_ROOT]), b[b[1] == '#' ? 2 : 1] = 0;
        else if (i == 1u)
            str_cpy(b, WM_SCLN[wm_scl()], 12);
        else if (!dr) {
            if (i == 2u)
                str_cpy(b, WM_CH[(uint32_t)t->p[P_CHORD] % 6u], 12);
            else
                fmt_int(b, t->p[P_TRANS]);
        }
        break;
    case WPG_LFO:
        if (dr)
            break;
        if (i == 2u)
            str_cpy(b, WM_LW[(uint32_t)t->p[P_LWAVE] % 5u], 12);
        else if (i == 3u)
            str_cpy(b, WM_LD[wm_ldst(t)], 12);
        else
            fmt_int(b, v);
        break;
    case WPG_EDIT:
        if (!dr && !i)
            str_cpy(b, N_WV_TAB[(uint32_t)t->p[P_E0] % WV_NT], 12);
        else if (!dr && i == 3u)
            str_cpy(b, WM_IMG[(wave_img() + 2u) % 3u], 12);
        else if (!dr || i)
            fmt_int(b, v);
        break;
    case WPG_LIVE:
        if (!i && song.g[G_FILT])
            b[0] = song.g[G_FILT] < 0 ? 'L' : 'H', fmt_int(b + 1, (song.g[G_FILT] < 0 ? -song.g[G_FILT] : song.g[G_FILT]) * 2);
        else if (!i)
            str_cpy(b, "OFF", 12);
        else
            fmt_int(b, v);
        break;
    default:
        b[0] = 0;
        break;
    }
}
/* a knob turned by s detents: 1 when the page took it */
UI_SMALL static int wm_turn(uint32_t pg, uint32_t i, int32_t s)
{
    track_t *t = TSEL;
    int dr = is_drum(t);
    int32_t f = accel(EN_K1 + i, s, 127);
    uint32_t p;
    switch (pg) {
    case WPG_SEQ:
        if (dr) {
            dstep_t *d = &t->dstep[wm.sel];
            uint32_t l = WM_LANE[wv_dp], lv, j;
            if (!i) {
                wv_dp = (uint8_t)clamp((int32_t)wv_dp + s, 0, 2);
                break;
            }
            if (!dstep_has(d, l) || i == 1u)
                break;
            for (j = 0; j < 3u && WM_LV[j] != dstep_lvl(d, l); j++) {}
            lv = i == 2u ? WM_LV[clamp((int32_t)j + s, 0, 3)] : dstep_lvl(d, l);
            dstep_set(d, l, lv, i == 3u ? (uint32_t)clamp((int32_t)dstep_rat(d, l) + s, 0, 3) : dstep_rat(d, l));
        } else {
            step_t *st = &t->step[wm.sel];
            if (!step_on(st))
                break;
            if (!i) {
                int32_t d = clamp(st->note[0] + s, 24, 96) - st->note[0];
                for (p = 0; p < st->n && p < 4u; p++)
                    st->note[p] = (uint8_t)clamp(st->note[p] + d, 0, 127);
            } else if (i == 1u)
                wm_setlen(t, wm.sel, (uint32_t)clamp((int32_t)wm_len(t, wm.sel) + s, 1, 16));
            else if (i == 2u)
                st->vel = (uint8_t)clamp(st->vel + f, 1, 127);
            else
                st->rat = (uint8_t)(clamp((st->rat & 3) + s, 0, 3) * 0x55);
        }
        break;
    case WPG_ARP:
        if (!i) {
            t->p[P_AMODE] = (int16_t)clamp(clamp(t->p[P_AMODE], 0, 4) + s, 0, 4);
            t->p[P_AHOLD] = t->p[P_AMODE] != 0;                 /* the keys stay on, as in the prototype */
        } else if (i == 1u)
            t->p[P_ARATE] = (int16_t)clamp(t->p[P_ARATE] + s, 0, 5);
        else if (i == 2u)
            t->p[P_AOCT] = (int16_t)clamp(t->p[P_AOCT] + s, 1, 4);
        else
            t->p[P_AGATE] = (int16_t)clamp(t->p[P_AGATE] + f, 1, 127);
        break;
    case WPG_SCL:
        if (i < 2u) {                                           /* the key is the song's: every part */
            int32_t nv = !i ? clamp(t->p[P_ROOT] + s, 0, 11) : WM_SCL[clamp((int32_t)wm_scl() + s, 0, 11)];
            for (p = 0; p < NTRK; p++)
                trk[p].p[!i ? P_ROOT : P_SCALE] = (int16_t)nv;
        }
        else if (!dr && i == 2u)
            t->p[P_CHORD] = (int16_t)clamp(t->p[P_CHORD] + s, 0, 5);
        else if (!dr)
            t->p[P_TRANS] = (int16_t)clamp(t->p[P_TRANS] + s, -12, 12);
        break;
    case WPG_LFO:
        if (dr)
            break;
        if (!i)
            t->p[P_LRATE] = (int16_t)clamp(t->p[P_LRATE] + f, 0, 127);
        else if (i == 1u)
            wm_lput(t, wm_ldst(t), clamp(wm_lamt(t) + (wm_ldst(t) == 3u ? f : (f + (f > 0 ? 1 : 0)) / 2 ? (f + (f > 0 ? 1 : -1)) / 2 : s), 0, 127));
        else if (i == 2u)
            t->p[P_LWAVE] = (int16_t)clamp(t->p[P_LWAVE] + s, 0, 4);
        else
            wm_lput(t, (uint32_t)clamp((int32_t)wm_ldst(t) + s, 0, 3), wm_lamt(t));
        break;
    case WPG_EDIT:
        if (dr) {
            if (i) {
                uint8_t *b = &wx.d[wv_dp][i == 1u ? WD_COLOR : i == 2u ? WD_RES : WD_FALL];
                *b = (uint8_t)clamp(*b + f, 0, 127);
            } else
                wx.d[wv_dp][WD_PICK] = (uint8_t)clamp((int32_t)(wx.d[wv_dp][WD_PICK] ? wx.d[wv_dp][WD_PICK] : 1) + s, 1, WD_KITS);
        } else if (!i)
            t->p[P_E0] = (int16_t)clamp(t->p[P_E0] + s, 0, WV_NT - 1);
        else if (i == 1u)
            t->p[P_DIST] = (int16_t)clamp(t->p[P_DIST] + f, 0, 127);
        else if (i == 2u)
            t->p[P_DETUNE] = (int16_t)clamp(t->p[P_DETUNE] + f, 0, 127);
        else
            wv_img[song.sel % NPART] = (uint8_t)clamp((int32_t)wave_img() + s, 1, 3), wv_img_of[song.sel % NPART] = (uint8_t)(t->preset + 1u);
        break;
    case WPG_LIVE:
        if (!i)
            song.g[G_FILT] = (int16_t)clamp(song.g[G_FILT] + f, -64, 63);
        else if (i == 1u)
            wv_djq = (uint8_t)clamp(wv_djq + f, 8, 120);
        else
            song.g[i == 2u ? G_DMIX : G_DUST] = (int16_t)clamp(song.g[i == 2u ? G_DMIX : G_DUST] + f, 0, 127);
        break;
    default:
        break;
    }
    return 1;
}
/* the keys on a page that takes them: e the keys just pressed, held the keys down */
UI_SMALL static void wm_keys(uint32_t pg, uint32_t e, uint32_t held)
{
    static const int8_t RP[4] = {PX_LOOP4, PX_LOOP8, PX_LOOP16, PX_LOOP32}, HL[3] = {PX_HPF, PX_ECHO, PX_STOP};
    track_t *t = TSEL;
    uint32_t k;
    int32_t want = -1;
    for (k = 0; k < 27u; k++) {
        int32_t w = punch_key(k);
        int on = (e >> k) & 1u;
        if (pg == WPG_LIVE && w >= 8 && w < 15 && ((held >> k) & 1u))
            want = w < 12 ? RP[w - 8] : HL[w - 12];
        if (!on)
            continue;
        if (pg == WPG_SAVE) {
            if (w < 0 || w > 15)
                continue;
            if (song.playing || transport_req)
                ui_message("PRIMERO STOP");
            else if (wm.open)
                ui_message(!wslot_used((uint32_t)w) ? "VACIO" : wslot_load((uint32_t)w) ? "ABIERTO" : "NO SE PUDO");
            else
                ui_message(wslot_save((uint32_t)w) ? "GUARDADO" : "NO SE PUDO");
            wm.sig = 0;
        } else if (pg == WPG_LIVE) {
            if (w >= 0 && w < 4)
                trk[w].p[P_MUTE] = !trk[w].p[P_MUTE];
            else if (w >= 4 && w < 8)
                song.solo ^= (uint8_t)(1u << (w - 4));
        } else if (w < 0) {                                      /* SEQ, a black key: the drum piece */
            int32_t b = drum_black_of(k);
            if (is_drum(t) && b >= 0 && b < 3)
                wv_dp = (uint8_t)b;
        } else if (w < 16) {
            undo_mark(t, (undo_sess += 4u) | 3u);
            if (is_drum(t)) {
                dstep_t *d = &t->dstep[w], *u = &t->dstep[wm.sel];
                uint32_t l = WM_LANE[wv_dp];
                if (!dstep_has(d, l))
                    dstep_set(d, l, dstep_has(u, l) ? dstep_lvl(u, l) : LV_NORM, dstep_has(u, l) ? dstep_rat(u, l) : 0u);
                else if (wm.sel == (uint32_t)w)
                    dstep_clr(d, l);
            } else {
                step_t *s = &t->step[w], *u = &t->step[wm.sel];
                if (!step_on(s)) {
                    uint32_t L = step_on(u) ? wm_len(t, wm.sel) : WV_PRE[t->preset % WV_NPRE][1] == 2u ? 2u : 1u;
                    if (step_on(u))
                        *s = *u;
                    else {
                        memset(s, 0, sizeof *s);
                        s->n = 1, s->note[0] = WV_PRE[t->preset % WV_NPRE][1] == 2u ? 36 : 60, s->vel = 102;
                    }
                    s->time = ST_NOTE, s->flags = 0;
                    wm_setlen(t, (uint32_t)w, L);
                } else if (wm.sel == (uint32_t)w) {
                    wm_setlen(t, (uint32_t)w, 1);
                    s->time = ST_REST, s->n = 0;
                }
            }
            wm.sel = (uint8_t)w;
        }
        wm.sig = 0;
    }
    if (pg == WPG_LIVE) {
        punch.keybit = 0;
        if (want >= 0 || wm.rep)
            punch.req = (int8_t)want;
        wm.rep = want >= 0;
    }
}
static void wbox(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t a, int fill)
{
    int32_t j;
    if (fill)
        for (j = 0; j < h; j++)
            wh(x, x + w, y + j, c, a);
    else
        wh(x, x + w, y, c, a), wh(x, x + w, y + h - 1, c, a), wv(x, y + 1, y + h - 1, c, a), wv(x + w - 1, y + 1, y + h - 1, c, a);
}
static int32_t wm_lfo(uint32_t w, uint32_t p)                    /* p: Q8 cycles; +-256 */
{
    uint32_t q = p >> 8, f = p & 255u;
    return w == 0u ? (f < 128u ? 1 : -1) * (int32_t)((f & 127u) * (128u - (f & 127u)) / 16u)
         : w == 1u ? 256 - (int32_t)(f < 128u ? 128u - f : f - 128u) * 4 : w == 2u ? 256 - (int32_t)f * 2 : w == 3u ? (f < 128u ? 256 : -256)
         : (int32_t)((q * 2654435761u) >> 23) - 256;
}
/* what the page draws between the head and the knobs (y 44..196) */
UI_SMALL static void wm_body(const track_t *t, uint32_t pg, uint16_t c, uint32_t now)
{
    int dr = is_drum(t);
    uint32_t i, v, h = pg * 7919u + song.sel * 31u + wv_dp * 97u + wm.sel * 131u + wm.open * 17u + (song.playing ? t->seq_idx + 1u : 0u) * 1009u + ui.msg_t;
    char b[12];
    if (pg == WPG_SEQ || pg == WPG_SAVE) {                       /* still: only when something changed */
        for (i = 0; i < 16u; i++)
            h = h * 33u + (dr ? dstep_mask(&t->dstep[i]) + t->dstep[i].lvl[0] * 3u + t->dstep[i].lvl[1] * 5u + t->dstep[i].rat[0] * 7u + t->dstep[i].rat[1] * 11u
                              : t->step[i].time * 3u + t->step[i].n + t->step[i].note[0] * 5u + t->step[i].vel * 7u + t->step[i].rat * 11u);
        if ((h | 1u) == wm.sig)
            return;
        wm.sig = h | 1u;
    }
    if (pg == WPG_SEQ) {
        uint32_t ph = song.playing ? t->seq_idx % 16u : 99u, any = 0;
        wcan(8, 46, 224, 120);
        if (ph < 16u)
            wbox(11 + (int32_t)ph * 27 / 2, 50, 13, 116, WC_HU, 26, 1);
        if (dr)
            for (v = 0; v < 3u; v++) {
                int32_t y = 65 + (int32_t)v * 39, a = v == wv_dp ? 256 : 128;
                uint32_t l = WM_LANE[v];
                wtxt(WDR_N[v], 12, y - 9, 6, WC_HU, a, 0);
                for (i = 0; i < 16u; i++) {
                    const dstep_t *d = &t->dstep[i];
                    int32_t x = 12 + (int32_t)i * 27 / 2;
                    if (dstep_has(d, l)) {
                        static const uint8_t HV[4] = {13, 8, 11, 19};
                        int32_t hh = HV[dstep_lvl(d, l)];
                        uint32_t r;
                        any = 1;
                        wbox(x, y + 19 - hh, 11, hh, ph == i ? WC_HU : WC_AC[wd_piece(drum_kit() - DRUM_WV, v)->world], a, 1);
                        for (r = 1; r <= dstep_rat(d, l); r++)
                            wbox(x, y + 19 - (int32_t)r * 5, 11, 1, WC_BG, 256, 1);
                    } else
                        wbox(x, y, 11, 19, WC_HU, (i % 4u ? 41 : 108) * a >> 8, 0);
                    if (v == wv_dp && i == wm.sel)
                        wbox(x - 2, y - 2, 15, 23, WC_HU, 256, 0);
                }
            }
        else
            for (i = 0; i < 16u; i++) {
                const step_t *s = &t->step[i];
                int32_t x = 12 + (int32_t)i * 27 / 2;
                if (step_on(s)) {
                    int32_t L = (int32_t)wm_len(t, i), y = 144 - clamp((s->note[0] - 24) * 78 / 72, 0, 78), w = L * 27 / 2 - 3;
                    uint32_t r, n = (s->rat & 3u) + 1u;
                    any = 1;
                    wbox(x, y, w, 7, ph == i ? WC_HU : c, 115 + s->vel * 141 / 127, 1);
                    for (r = 1; r < n; r++)
                        wbox(x + w * (int32_t)r / (int32_t)n, y, 1, 7, WC_BG, 256, 1);
                    if (i == wm.sel)
                        note_name(b, s->note[0]), wtxt(b, x > 200 ? 200 : x, y - 11, 7, WC_HU, 256, 0);
                }
            }
        if (!any)
            wcent("TOCA UNA TECLA", 120, 104, 9, WC_HU, 256);
        wput();
        wcan(8, 154, 224, 40);
        for (i = 0; i < 16u; i++) {
            int32_t x = 12 + (int32_t)i * 27 / 2;
            if (!dr) {
                int on = step_on(&t->step[i]);
                wbox(x, 158, 11, 14, on ? c : WC_HU, on ? 256 : i % 4u ? 41 : 108, on);
                if (i == wm.sel)
                    wbox(x - 2, 156, 15, 18, WC_HU, 256, 0);
            }
            if (!(i % 4u))
                fmt_int(b, (int32_t)i + 1), wtxt(b, x + 1, 184, 6, WC_HU, 154, 0);
        }
        wput();
        return;
    }
    if (pg == WPG_SAVE) {
        for (v = 0; v < 2u; v++) {
            wcan(8, 48 + (int32_t)v * 68, 224, 68);
            for (i = v * 8u; i < v * 8u + 8u; i++) {
                int32_t x = 14 + (int32_t)(i % 4u) * 53, y = 52 + (int32_t)(i >> 2) * 34;
                int on = wslot_used(i);
                wbox(x, y, 49, 30, WC_HU, on ? 205 : 51, 0);
                fmt_int(b, (int32_t)i + 1), wtxt(b, x + 5, y + 5, 6, WC_HU, on ? 230 : 90, 0);
                if (on) {
                    uint32_t k;
                    for (k = 0; k < 4u; k++)
                        wspot((x + 21 + (int32_t)k * 7) << 8, (y + 9) << 8, 486, WC_AC[k % 3u], 256), wbox(x + 5 + (int32_t)k * 10, y + 20, 6, 4, WC_HU, 190, 1);
                }
            }
            wput();
        }
        wcan(8, 198, 224, 34);
        wcent(wm.open ? "ABRIR: TECLA BLANCA" : "GUARDAR: TECLA BLANCA", 120, 202, 7, wm.open ? WC_OR : WC_HU, 256);
        wcent(wm.open ? "SAVE: GUARDAR" : "SAVE: ABRIR", 120, 218, 7, WC_HU, 154);
        wput();
        return;
    }
    wcan(12, 46, 216, 120);
    if (pg == WPG_ARP) {
        static const uint8_t M[3] = {0, 4, 7};
        int32_t Q[24], n = 0, m = clamp(t->p[P_AMODE], 0, 4), oc = dr ? 1 : t->p[P_AOCT], k, j, hi = 1;
        for (k = 0; k < oc; k++)
            for (j = 0; j < 3; j++)
                Q[n++] = M[j] + 12 * k;
        if (m == 2)
            for (k = 0; k < n / 2; k++)
                j = Q[k], Q[k] = Q[n - 1 - k], Q[n - 1 - k] = j;
        if (m == 3 && n > 2)
            for (k = n - 2, j = n; k > 0 && j < 24; k--)
                Q[j++] = Q[k], n = j;
        for (k = 0; k < n; k++)
            hi = Q[k] > hi ? Q[k] : hi;
        for (i = 0; i < 16u; i++) {
            int32_t q = m == 4 ? Q[(i * 7u + (i * i) % 5u) % (uint32_t)n] : Q[i % (uint32_t)n], y = 160 - q * 84 / hi, x = 14 + (int32_t)i * 27 / 2, w = 2 + t->p[P_AGATE] * 10 / 127;
            wbox(x, y - 1, w + 2, 3, i % (uint32_t)n ? c : WC_HU, m ? 256 : 120, 1);
        }
        wcent(!m ? "KNOB1 LO PRENDE" : fm1_in.notes ? "" : "TOCA VARIAS TECLAS", 120, 54, 6, WC_HU, 154);
    } else if (pg == WPG_SCL) {
        static const int16_t CX[12] = {0, 128, 222, 256, 222, 128, 0, -128, -222, -256, -222, -128};
        uint32_t e = WM_SCLB[wm_scl()], root = (uint32_t)t->p[P_ROOT], pk = 99;
        int32_t px = 0, py = 0, fx = 0, fy = 0;
        for (i = 0; i < 12u; i++) {
            int en = (e >> i) & 1u;
            int32_t x = 120 + CX[i] * 44 / 256, y = 106 - CX[(i + 3u) % 12u] * 44 / 256, u = 120 + CX[i] * 56 / 256, w = 106 - CX[(i + 3u) % 12u] * 56 / 256;
            if (en && wm_scl()) {
                if (pk != 99u)
                    wl(px << 8, py << 8, x << 8, y << 8, c, 205);
                else
                    fx = x, fy = y;
                px = x, py = y, pk = i;
            }
            wspot(x << 8, y << 8, en ? 920 : 410, en ? c : WC_HU, en ? 256 : 64);
            if (!i)
                wring(x << 8, y << 8, 7 << 8, WC_HU, 256);
            note_name(b, 60u + (root + i) % 12u), b[b[1] == '#' ? 2 : 1] = 0;
            wcent(b, u, w - 3, 6, WC_HU, en ? 243 : 77);
        }
        if (pk != 99u && wm_scl())
            wl(px << 8, py << 8, fx << 8, fy << 8, c, 205);
    } else if (pg == WPG_LFO) {
        uint32_t w = (uint32_t)t->p[P_LWAVE] % 5u;
        int32_t A = dr ? 0 : 8 + wm_lamt(t) * (wm_ldst(t) == 3u ? 1 : 2) * 44 / 127, y0 = 0, y;
        wm.lf += 1u + (uint32_t)t->p[P_LRATE] / 8u;
        wh(13, 227, 106, WC_HU, 51);
        for (i = 0; i <= 214u; i++) {
            y = (106 << 8) - wm_lfo(w, wm.lf + i * 256u / 107u) * A;
            if (i)
                wl((12 + (int32_t)i) << 8, y0, (13 + (int32_t)i) << 8, y, A > 8 ? WC_HU : c, A > 8 ? 256 : 115);
            y0 = y;
        }
        wspot(120 << 8, (106 << 8) - wm_lfo(w, wm.lf + 256u) * A, 870, WC_OR, 256);
        if (dr)
            wcent("NO EN BATERIA", 120, 150, 7, WC_HU, 205);
        else if (!wm_lamt(t))
            wcent("KNOB2 LO PRENDE", 120, 150, 7, WC_HU, 205);
    } else if (pg == WPG_LIVE) {
        static const char *const KN[3] = {"PAD", "LEAD", "BASS"};
        for (i = 0; i < 4u; i++) {
            const track_t *q = &trk[i];
            int32_t x = 36 + (int32_t)i * 56, y = 80, k;
            int mu = q->p[P_MUTE] != 0, so = (song.solo >> i) & 1u, on = !mu && (!song.solo || so);
            uint16_t cc = i < NPART && q->eng_req == WV_ENG ? WC_AC[WV_PRE[q->preset % WV_NPRE][0]] : WC_HU;
            wring(x << 8, y << 8, 22 << 8, cc, on ? 256 : 110);
            if (on)
                for (k = 0; k < 34; k++)
                    wspot((x - 17 + k) << 8, (y << 8) - wtri((int32_t)(now / 2u + i * 300u) + k * 60) * (k < 17 ? k : 34 - k) / 4, 256, cc, 205);
            if (so)
                wstar(x + 16, y - 16, 8, WC_OR, 256);
            wcent(mu ? "MUTE" : so ? "SOLO" : i < NPART ? KN[WV_PRE[q->preset % WV_NPRE][1] % 3u] : "DRUM", x, 111, 7, so && on ? WC_OR : WC_HU, on ? 230 : 115);
        }
        for (i = 0; i < 216u; i += 2u) {
            int32_t s = scope_buf[i * SCOPE_N / 216u % SCOPE_N] >> 9;
            wspot((12 + (int32_t)i) << 8, (146 << 8) - clamp(s, -18, 18) * 256, 256, WC_HU, 256);
        }
    }
    wput();
}

/* SEQ ARP SCL GLO SAVE EDIT LFO tapped on a sound of ours: its page; again, out (SAVE: save / open). 0: not for us */
UI_SMALL static int wave_more(uint32_t pg)
{
    if (!wave_mine() || ui.menu)
        return 0;
    if (ui.home && wv_pg == pg) {
        if (pg == WPG_SAVE)
            wm.open ^= 1;
        else
            wv_pg = 0;
    } else {
        wv_pg = (uint8_t)pg;
        wm.open = 0;
    }
    if (wm.sel > 15u)
        wm.sel = 0;
    memset(wp.at, 0, sizeof wp.at);
    wm.sig = 0, wv_view_at = fm1_ms;
    ui.home = 1, vis_on = 0, ui.entry_open = 0, ui.hot_t = 0, song.seq_mode = 0, ui.force = 1;
    return 1;
}
/* every frame: the keys of SEQ, LIVE and SAVE are the page's */
UI_SMALL static void wave_keys(uint32_t edges)
{
    int mine = ui.home && !ui.menu && wave_mine() && (wv_pg == WPG_SEQ || wv_pg == WPG_LIVE || wv_pg == WPG_SAVE);
    if (!mine && wm.rep)
        punch.req = -1, wm.rep = 0;
    wv_keys_off = (uint8_t)mine;
    if (mine)
        wm_keys(wv_pg, edges, fm1_in.notes);
}

static uint32_t key_of_white(uint32_t i);
/* the lights on our screens, as the prototype: the button of the page shown; the steps written (the chosen one and the
 * playhead blink), the drum piece's black key, the mutes, solos and repeats, the places that hold something. -1: not ours */
UI_SMALL static int32_t wave_led_btn(void)
{
    static const uint8_t B[WPG_ALL - WPG_SEQ] = {B_SEQ, B_ARP, B_SCL, B_LFO, B_EDIT, B_GLO, B_SAVE};
    if (!ui.home || ui.menu || !wave_mine() || ui.layer != LY_PLAY)
        return -1;
    return !wv_pg ? B_HOME : wv_pg < WPG_ENV ? B_FX : wv_pg < WPG_SEQ ? B_ENV : B[wv_pg - WPG_SEQ];
}
UI_SMALL static int wave_led_keys(uint32_t *out)
{
    const track_t *t = TSEL;
    uint32_t m = 0, i, blink = (fm1_ms / 125u) & 1u;
    if (wave_led_btn() < 0 || (wv_pg != WPG_SEQ && wv_pg != WPG_LIVE && wv_pg != WPG_SAVE))
        return 0;
    if (wv_pg == WPG_SEQ) {
        for (i = 0; i < 16u; i++)
            if (is_drum(t) ? dstep_has(&t->dstep[i], WM_LANE[wv_dp]) : step_on(&t->step[i]))
                m |= 1u << key_of_white(i);
        if (blink)
            m ^= 1u << key_of_white(wm.sel & 15u);
        if (song.playing && ((fm1_ms / 60u) & 1u))
            m ^= 1u << key_of_white(t->seq_idx % 16u);
        if (is_drum(t))
            m |= 1u << PUNCH_BLACK[wv_dp % 3u];
    } else if (wv_pg == WPG_LIVE) {
        for (i = 0; i < 4u; i++)
            m |= (trk[i].p[P_MUTE] ? 1u << key_of_white(i) : 0u) | ((song.solo >> i) & 1u ? 1u << key_of_white(4u + i) : 0u);
        m |= fm1_in.notes;
    } else
        for (i = 0; i < 16u; i++)
            if (wslot_used(i))
                m |= 1u << key_of_white(i);
    *out = m;
    return 1;
}
