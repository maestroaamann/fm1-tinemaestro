/* SPDX-License-Identifier: MPL-2.0 */
/* TineMaestro — 56 Iconic Electromechanical Presets (P00..P55).
 * P00..P15: Hohner Clavinet D6 (16 authentic funk, wah, phaser, muted & dry studio voices)
 * P16..P29: Fender Rhodes Mk I Suitcase & Stage 73
 * P30..P39: Rhodes Mk II & Dyno-My-Piano Studio
 * P40..P49: Wurlitzer 200A Electrostatic Reed
 * P50..P55: Yamaha CP-80 Electric Grand */
#pragma once
#include "tm_dsp.h"

/* TM_P(name, cat, mod, pk, rk, brk, tin, mut, dec, ham, clk, stf, vel, bas, trb,
 *      wamt, wsns, wrso, pmix, prt, tmod, tdep, trt, drv, cmod, cmix, rmod, rmix, rsiz, st, det, vol, tr) */
#define TM_P(nm, ca, md, pk, rk, bk, ti, mu, dc, hm, ck, sf, vl, bs, tb, wa, ws, wr, pm, pr, tm, td, trt, dr, cm, cx, rm, rx, rs, st, dt, vo, tr) \
    { nm, ca, md, pk, rk, bk, ti, mu, dc, hm, ck, sf, vl, bs, tb, wa, ws, wr, pm, pr, tm, td, trt, dr, cm, cx, rm, rx, rs, st, dt, vo, tr, {0,0,0,0} }

static const tm_preset_t TM_FACTORY[TM_NFACTORY] = {
    /* ======================== 00..15: HOHNER CLAVINET D6 (cat=0) ======================== */
    TM_P("Superstition D6", 0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_BRILL,  62, 92, 18, 62, 86, 82, 46, 94, 62, 74,   0, 74, 68,   0, 34, TM_TR_OFF,      0, 42,  26, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 48, 12, 108, 64),
    TM_P("Up On Cripple",   0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_TREB,   66, 88, 22, 58, 84, 78, 44, 92, 66, 70,  96, 88, 84,   0, 32, TM_TR_OFF,      0, 42,  32, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 46, 12, 108, 64),
    TM_P("Funky D6 Dry",    0, TM_MOD_CLAV, TM_PK_AB_IN,  TM_RK_MED,    58, 82, 20, 64, 80, 76, 42, 92, 70, 66,   0, 70, 64,   0, 30, TM_TR_OFF,      0, 40,  22, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 44, 10, 110, 64),
    TM_P("Hollow Quack CA", 0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_TREB,   72, 98, 16, 56, 92, 90, 52, 96, 56, 80,   0, 72, 66,   0, 30, TM_TR_OFF,      0, 40,  28, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 46, 12, 108, 64),
    TM_P("Muted Funk Bar",  0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_BRILL,  68, 84, 82, 42, 90, 96, 40, 96, 66, 72,   0, 74, 68,   0, 30, TM_TR_OFF,      0, 40,  24, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 42, 10, 112, 64),
    TM_P("Phased Clav 74",  0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_BRILL,  56, 90, 20, 64, 82, 74, 46, 90, 64, 72,   0, 70, 64,  88, 28, TM_TR_OFF,      0, 40,  22, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 28, 60, 14, 106, 64),
    TM_P("Overdrive Clav",  0, TM_MOD_CLAV, TM_PK_AB_IN,  TM_RK_TREB,   92, 86, 22, 66, 90, 80, 48, 94, 72, 70,   0, 70, 64,   0, 32, TM_TR_OFF,      0, 40,  86, TM_CHR_OFF,   0, TM_REV_SPRING,  8, 26, 44, 14, 104, 64),
    TM_P("Harpsi Clav D6",  0, TM_MOD_CLAV, TM_PK_A_BRG,  TM_RK_BRILL,  34,104,  0, 86, 76, 64, 58, 86, 54, 82,   0, 60, 60,   0, 26, TM_TR_OFF,      0, 36,   6, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 34, 58, 12, 104, 64),
    TM_P("Soft Woody DA",   0, TM_MOD_CLAV, TM_PK_AB_IN,  TM_RK_SOFT,   42, 64, 34, 60, 64, 62, 36, 88, 76, 52,   0, 66, 60,   0, 28, TM_TR_OFF,      0, 36,  14, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 48, 12, 110, 64),
    TM_P("Auto-Wah Funk",   0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_BRILL,  64, 92, 24, 58, 88, 82, 46, 94, 64, 74, 112, 98, 96,   0, 30, TM_TR_OFF,      0, 40,  34, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 50, 12, 108, 64),
    TM_P("Reggae Skank",    0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_TREB,   60, 90, 46, 48, 86, 88, 44, 94, 60, 74,   0, 72, 68,   0, 32, TM_TR_OFF,      0, 40,  22, TM_CHR_OFF,   0, TM_REV_SPRING, 14, 34, 48, 12, 108, 64),
    TM_P("Bass Clavinet",   0, TM_MOD_CLAV, TM_PK_AB_IN,  TM_RK_MED,    78, 78, 28, 56, 88, 84, 52, 94, 82, 64,   0, 72, 66,   0, 28, TM_TR_OFF,      0, 36,  42, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 36, 10, 112, 52),
    TM_P("Bridge Snap A",   0, TM_MOD_CLAV, TM_PK_A_BRG,  TM_RK_BRILL,  66,100, 18, 54, 96, 88, 50, 96, 58, 78,   0, 70, 64,   0, 30, TM_TR_OFF,      0, 40,  28, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 44, 12, 108, 64),
    TM_P("Slap Clack D6",   0, TM_MOD_CLAV, TM_PK_AB_OUT, TM_RK_BRILL,  74, 94, 60, 46,104,118, 48, 98, 64, 76,   0, 74, 68,   0, 30, TM_TR_OFF,      0, 40,  30, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 44, 10, 110, 64),
    TM_P("Disco Wah Clav",  0, TM_MOD_CLAV, TM_PK_AB_IN,  TM_RK_BRILL,  56, 88, 22, 62, 82, 72, 42, 90, 64, 76,  86, 86, 78,   0, 32, TM_TR_OFF,      0, 42,  24, TM_CHR_DYNO, 28, TM_REV_ROOM,    8, 28, 62, 14, 106, 64),
    TM_P("Clavinet Amp",    0, TM_MOD_CLAV, TM_PK_B_NECK, TM_RK_MED,    64, 76, 24, 66, 76, 74, 42, 90, 74, 62,   0, 68, 62,   0, 28, TM_TR_OFF,      0, 40,  46, TM_CHR_OFF,   0, TM_REV_SPRING, 12, 32, 48, 12, 108, 64),

    /* ======================== 16..29: FENDER RHODES MK I (cat=1) ======================== */
    TM_P("Suitcase 73",     1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 52, 64, 34, 88, 48, 26, 36, 94, 70, 66,   0, 64, 60,   0, 24, TM_TR_SUITCASE, 56, 44,  18, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 34, 68, 14, 108, 64),
    TM_P("Stage 73 Dry",    1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 56, 68, 38, 84, 52, 28, 36, 96, 68, 68,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,  14, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 60, 12, 110, 64),
    TM_P("Bark & Growl",    1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_MED,  98, 74, 36, 82, 68, 30, 42, 98, 72, 68,   0, 66, 62,   0, 26, TM_TR_SUITCASE, 32, 46,  42, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 30, 62, 14, 106, 64),
    TM_P("Herbie Funk 73",  1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_TREB, 82, 76, 40, 78, 64, 32, 40, 96, 68, 72,   0, 68, 64,  76, 26, TM_TR_OFF,       0, 42,  32, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 30, 66, 14, 106, 64),
    TM_P("Velvet Ballad",   1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_SOFT, 32, 46, 26, 98, 32, 18, 28, 88, 74, 56,   0, 60, 56,   0, 22, TM_TR_SUITCASE, 46, 30,  10, TM_CHR_DYNO, 22, TM_REV_ROOM,   14, 40, 72, 16, 108, 64),
    TM_P("Vintage Trem 73", 1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 58, 66, 32, 90, 50, 24, 36, 92, 70, 66,   0, 64, 60,   0, 24, TM_TR_DEEP,     82, 54,  20, TM_CHR_OFF,   0, TM_REV_SPRING, 12, 34, 76, 14, 108, 64),
    TM_P("Gospel Suitcase", 1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 60, 72, 30, 92, 54, 24, 38, 92, 72, 70,   0, 64, 60,   0, 24, TM_TR_SUITCASE, 38, 36,  22, TM_CHR_CE1,  30, TM_REV_ROOM,   14, 38, 74, 16, 106, 64),
    TM_P("Lo-Fi Dusty 73",  1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_SOFT, 64, 52, 42, 76, 58, 44, 48, 90, 76, 48,   0, 60, 58,   0, 20, TM_TR_SUITCASE, 44, 28,  36, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 52, 46, 108, 64),
    TM_P("Bell Tine Mk I",  1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 46, 98, 30, 90, 58, 24, 44, 92, 64, 76,   0, 64, 60,   0, 24, TM_TR_SUITCASE, 36, 40,  12, TM_CHR_OFF,   0, TM_REV_ROOM,   12, 36, 70, 14, 106, 64),
    TM_P("Rhodes Phased",   1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 54, 68, 32, 90, 48, 22, 36, 90, 68, 68,   0, 64, 60,  86, 22, TM_TR_OFF,       0, 38,  18, TM_CHR_OFF,   0, TM_REV_ROOM,   12, 38, 72, 16, 106, 64),
    TM_P("Crunchy Twin 73", 1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_MED,  92, 70, 38, 80, 68, 30, 40, 96, 72, 66,   0, 66, 62,   0, 26, TM_TR_SUITCASE, 40, 48,  78, TM_CHR_OFF,   0, TM_REV_SPRING, 14, 34, 58, 14, 104, 64),
    TM_P("Piano Bass 73",   1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_SOFT, 68, 44, 48, 72, 54, 28, 30, 92, 86, 52,   0, 60, 58,   0, 22, TM_TR_OFF,       0, 36,  24, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 32, 10, 114, 52),
    TM_P("Wah Rhodes",      1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_TREB, 74, 76, 38, 80, 62, 28, 38, 94, 66, 72,  92, 86, 80,   0, 28, TM_TR_OFF,       0, 40,  28, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 28, 62, 14, 106, 64),
    TM_P("Jazz Club 73",    1, TM_MOD_RHODES1, TM_PK_AB_IN, TM_RK_FLAT, 48, 60, 34, 86, 46, 24, 34, 94, 70, 62,   0, 62, 58,   0, 24, TM_TR_OFF,       0, 38,  14, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 32, 64, 14, 108, 64),

    /* ======================== 30..39: RHODES MK II & DYNO (cat=1) ======================== */
    TM_P("Dyno Studio 88",  1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 50, 96, 30, 92, 64, 24, 44, 92, 70, 78,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,  10, TM_CHR_DYNO, 34, TM_REV_ROOM,   12, 36, 74, 16, 106, 64),
    TM_P("Mk II Stage",     1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_FLAT, 58, 86, 36, 86, 66, 28, 42, 94, 66, 74,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,  14, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 64, 12, 108, 64),
    TM_P("Crystal Tines",   1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 38,112, 26, 96, 62, 20, 50, 88, 66, 84,   0, 62, 58,   0, 22, TM_TR_SUITCASE, 32, 34,   8, TM_CHR_DYNO, 28, TM_REV_HALL,   16, 42, 78, 16, 104, 64),
    TM_P("LA Session EP",   1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 44, 92, 28, 94, 56, 20, 42, 90, 72, 76,   0, 62, 58,   0, 22, TM_TR_SUITCASE, 42, 38,  10, TM_CHR_CE1,  36, TM_REV_ROOM,   14, 38, 76, 18, 106, 64),
    TM_P("Fusion Lead EP",  1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_TREB, 84, 94, 38, 80, 78, 30, 46, 96, 64, 78,   0, 68, 64,   0, 26, TM_TR_OFF,       0, 42,  34, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 28, 60, 14, 106, 64),
    TM_P("Wide Dyno Pan",   1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 48, 94, 30, 92, 60, 22, 44, 90, 70, 78,   0, 62, 58,   0, 24, TM_TR_DEEP,     74, 48,  12, TM_CHR_OFF,   0, TM_REV_ROOM,   12, 36, 80, 14, 106, 64),
    TM_P("Dry Bell Mk II",  1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 46,104, 34, 88, 68, 26, 46, 94, 66, 78,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,   8, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 64, 12, 108, 64),
    TM_P("Warm Dyno Jazz",  1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_FLAT, 52, 80, 32, 90, 54, 24, 40, 92, 72, 70,   0, 62, 58,   0, 24, TM_TR_SUITCASE, 34, 36,  14, TM_CHR_DYNO, 22, TM_REV_ROOM,   10, 34, 68, 14, 108, 64),
    TM_P("Phased Mk II",    1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_DYNO, 50, 90, 30, 90, 60, 22, 44, 90, 68, 76,   0, 64, 60,  82, 24, TM_TR_OFF,       0, 40,  14, TM_CHR_OFF,   0, TM_REV_ROOM,   12, 36, 72, 16, 106, 64),
    TM_P("Sparkling Tine",  1, TM_MOD_RHODES2, TM_PK_AB_IN, TM_RK_BRILL,42,118, 28, 86, 70, 22, 52, 92, 60, 86,   0, 62, 58,   0, 24, TM_TR_OFF,       0, 40,   8, TM_CHR_DYNO, 24, TM_REV_ROOM,   10, 32, 70, 14, 104, 64),

    /* ======================== 40..49: WURLITZER 200A (cat=2) ======================== */
    TM_P("Classic 200A",    2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_MED,    70, 74, 46, 68, 66, 30, 40, 96, 66, 68,   0, 66, 62,   0, 26, TM_TR_WURLI,    46, 68,  26, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 44, 12, 108, 64),
    TM_P("Dry 200A Bark",   2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_TREB,   92, 82, 50, 64, 74, 34, 44, 98, 66, 72,   0, 68, 64,   0, 26, TM_TR_OFF,       0, 66,  38, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 40, 12, 108, 64),
    TM_P("Soul Trem 200A",  2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_MED,    64, 68, 42, 74, 58, 26, 36, 92, 70, 64,   0, 64, 60,   0, 24, TM_TR_WURLI,    74, 64,  24, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 32, 48, 14, 108, 64),
    TM_P("Overdriven 200",  2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_TREB,  104, 84, 48, 66, 80, 36, 46, 96, 70, 70,   0, 68, 64,   0, 28, TM_TR_WURLI,    34, 68,  84, TM_CHR_OFF,   0, TM_REV_SPRING, 10, 28, 42, 14, 104, 64),
    TM_P("Mellow 140B",     2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_SOFT,   52, 54, 40, 76, 46, 26, 32, 90, 76, 52,   0, 62, 58,   0, 24, TM_TR_WURLI,    52, 58,  22, TM_CHR_OFF,   0, TM_REV_ROOM,    8, 28, 44, 16, 110, 64),
    TM_P("Phased Wurli",    2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_MED,    68, 72, 44, 72, 62, 28, 40, 92, 66, 68,   0, 64, 60,  86, 26, TM_TR_OFF,       0, 64,  24, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 32, 62, 14, 106, 64),
    TM_P("Funky Wah Wurli", 2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_TREB,   78, 80, 48, 64, 72, 32, 42, 94, 66, 72,  94, 86, 80,   0, 28, TM_TR_OFF,       0, 64,  32, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 48, 12, 108, 64),
    TM_P("Tight Pop 200A",  2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_BRILL,  74, 86, 56, 58, 76, 36, 42, 96, 62, 76,   0, 66, 62,   0, 26, TM_TR_WURLI,    28, 70,  28, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 46, 10, 108, 64),
    TM_P("Stereo Chorus W", 2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_MED,    62, 72, 44, 72, 60, 26, 38, 92, 68, 68,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 62,  20, TM_CHR_CE1,  36, TM_REV_ROOM,   10, 32, 66, 14, 106, 64),
    TM_P("Bass Reed 200",   2, TM_MOD_WURLI, TM_PK_AB_IN, TM_RK_MED,    88, 68, 52, 60, 74, 34, 38, 94, 84, 60,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 62,  40, TM_CHR_OFF,   0, TM_REV_OFF,     0, 18, 32, 10, 112, 52),

    /* ======================== 50..55: YAMAHA CP-80 ELECTRIC GRAND (cat=3) =============== */
    TM_P("CP-80 Grand",     3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_FLAT,    46, 86, 22, 84, 76, 34, 68, 94, 66, 72,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,  14, TM_CHR_OFF,   0, TM_REV_ROOM,   12, 36, 68, 22, 108, 64),
    TM_P("CP-70 Dry Stage", 3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_TREB,    52, 92, 26, 78, 84, 38, 72, 96, 64, 76,   0, 64, 60,   0, 24, TM_TR_OFF,       0, 40,  18, TM_CHR_OFF,   0, TM_REV_OFF,     0, 20, 62, 20, 110, 64),
    TM_P("CP-80 Chorus",    3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_DYNO,    44, 88, 20, 88, 72, 30, 68, 92, 68, 74,   0, 62, 58,   0, 24, TM_TR_OFF,       0, 40,  12, TM_CHR_CE1,  48, TM_REV_ROOM,   14, 38, 76, 26, 106, 64),
    TM_P("Hard Felt CP",    3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_BRILL,   58, 98, 24, 76, 96, 42, 76, 96, 62, 80,   0, 66, 62,   0, 24, TM_TR_OFF,       0, 40,  22, TM_CHR_OFF,   0, TM_REV_ROOM,   10, 32, 64, 22, 108, 64),
    TM_P("Mellow CP-80",    3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_SOFT,    34, 68, 28, 90, 56, 26, 60, 90, 74, 58,   0, 60, 56,   0, 22, TM_TR_OFF,       0, 38,  10, TM_CHR_DYNO, 26, TM_REV_ROOM,   14, 40, 70, 24, 108, 64),
    TM_P("Phased CP-80",    3, TM_MOD_CP80, TM_PK_AB_IN, TM_RK_FLAT,    46, 86, 22, 86, 74, 32, 68, 92, 66, 72,   0, 62, 58,  84, 22, TM_TR_OFF,       0, 38,  14, TM_CHR_OFF,   0, TM_REV_HALL,   16, 42, 74, 24, 106, 64)
};
