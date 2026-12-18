/* SPDX-License-Identifier: GPL-3.0-only */
/* What the WAVE sounds have besides SLOOP's parameters (wave_fx.c, wave_drum.c, eng_phase.c, ui_wpage.c): a rack of
 * effects for each track, the filter's own envelope, and the three drum pieces. One byte each, 0..127, kept with the
 * project in the high bytes of its parameters (project.c wx_put): the project's size does not change */
enum { WX_SAT, WX_BOOST = 4, WX_RING = 8, WX_PHAS = 12, WX_FENV = 16, WX_FDEC, WX_NR };
enum { WD_PICK, WD_TUNE, WD_DEC, WD_COLOR, WD_LEVEL, WD_ATK, WD_HOLD, WD_FALL, WD_RES, WD_FENV, WD_FDEC, WD_CUT, WD_N };
typedef struct {
    uint8_t r[4][WX_NR];         /* each track: SATURADOR, DRUM BOOST, RING MOD, PHASER (4 knobs each), the filter's envelope */
    uint8_t width, locut;        /* the chorus' width and the reverb's lows (of all) */
    uint8_t d[3][WD_N];          /* BOMBO SNARE HAT: which piece and its knobs (COLOR, CUT: 64 the piece's own) */
} wx_t;
#define WX_BYTES ((uint32_t)sizeof(wx_t))
static const uint8_t WX_RACK[16] = {57, 95, 0, 0, 0, 0, 0, 64, 44, 25, 102, 0, 44, 76, 64, 0};
static const uint8_t WX_FE[4][2] = {{0, 51}, {16, 60}, {48, 42}, {0, 51}};            /* pad, lead, bass, drums */
static const uint8_t WX_PIECE[WD_N] = {0, 64, 64, 64, 102, 0, 0, 64, 20, 0, 51, 64};
static wx_t wx;
static volatile uint8_t wv_arp_drop;             /* PLAY stopped: the latched arps of every track let go (seq.c) */
static uint8_t wv_keys_off, wv_djq = 40;         /* the keys belong to a page (ui_wmore.c): none sounds; LIVE's RESO */
static void wx_rack(uint32_t trk, uint32_t kind)                 /* a sound loaded: its effects at rest */
{
    memcpy(wx.r[trk & 3u], WX_RACK, 16);
    wx.r[trk & 3u][WX_FENV] = WX_FE[kind & 3u][0], wx.r[trk & 3u][WX_FDEC] = WX_FE[kind & 3u][1];
}
static void wx_defaults(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        wx_rack(i, i == 3u ? 3u : 0u);
    wx.width = 127, wx.locut = 127;                   /* 127: SLOOP's own */
    for (i = 0; i < 3u; i++)
        memcpy(wx.d[i], WX_PIECE, WD_N);
}
/* the sounds by kind: preset -> world 0..2, kind 0 pad 1 lead 2 bass, picture 1..3 */
static const uint8_t WV_PRE[][3] = {{0, 0, 1}, {0, 1, 3}, {1, 2, 3}, {2, 2, 1}, {2, 1, 2}, {0, 2, 2}, {1, 0, 3}, {2, 0, 2}, {1, 1, 1},
    {0, 0, 2}, {1, 0, 1}, {2, 0, 3}, {0, 1, 1}, {1, 1, 3}, {2, 1, 2}, {0, 2, 1}, {1, 2, 2}, {2, 2, 3}};
static const uint8_t WV_ORD[3][6] = {{0, 6, 7, 9, 10, 11}, {1, 8, 4, 12, 13, 14}, {5, 2, 3, 15, 16, 17}};
#define WV_NPRE (sizeof(WV_PRE) / sizeof(WV_PRE[0]))
