/* SPDX-License-Identifier: MPL-2.0 */
/* TineMaestro: Hohner Clavinet D6, Fender Rhodes Mk I/II, Wurlitzer 200A & CP-80 for M-VAVE FM-1.
 *
 * Refined Vintage Tolex, Warm Cream Silkscreen & Amber-Copper Faceplate UI:
 *   - Context-aware live Chamber: Clavinet D6 String + A/B Pickup Coils + Yarn Mute Bar,
 *     or Rhodes/Wurli/CP-80 Live Vibration Scope + Bark & Suitcase Auto-Pan Indicator
 *   - 56 Studio Electromechanical Presets (P00..P55, led by 16 Hohner Clavinet D6 patches)
 *   - 64 Saveable User Slots (U00..U63) + Full USB/TRS/BLE MIDI + Velocity & Poly Aftertouch */

#include "fastmath.h"
#include "tm_dsp.h"
#include "tm_presets.h"

/* --------------- Restrained Vintage Black Tolex, Cream & Amber Palette ------- */
#define TM_BG       RGB(14, 13, 13)      /* matte black vintage tolex */
#define TM_WELL     RGB(8, 8, 9)         /* recessed pickup & string chamber */
#define TM_CARD     RGB(24, 22, 21)      /* brushed bronze-black anodized card */
#define TM_CARD_HI  RGB(35, 31, 28)      /* active turned card */
#define TM_LINE     RGB(48, 44, 41)      /* hairline faceplate rule */
#define TM_DIM      RGB(78, 73, 68)      /* quiet legend / idle marker */
#define TM_MUTED    RGB(142, 134, 124)   /* warm etched steel text */
#define TM_CREAM    RGB(240, 232, 218)   /* classic Hohner/Rhodes cream silkscreen */

/* Primary Vintage Amber-Copper Accent + Subtle Pilot Ruby */
#define TM_AMBER    RGB(223, 155, 70)    /* #DF9B46 warm vintage amber-copper */
#define TM_AMBER_LO RGB(94, 65, 30)      /* dim bronze fill / resting tick */
#define TM_AMBER_HI RGB(250, 216, 154)   /* luminous amber highlight */
#define TM_PILOT    RGB(204, 76, 58)     /* subtle vintage pilot lamp (A-B phase / clack) */

/* -------------------------------------------------------- flash persistence --- */
#define TM_SET_MAGIC   0x544D3031u       /* "TM01" */
#define TM_USER_MAGIC  0x544D5531u       /* "TMU1" */
#define TM_USER_HALF   32u
#define TM_TOTAL_SLOTS (TM_NFACTORY + TM_NUSER) /* 120 slots (0..55=P00..P55, 56..119=U00..U63) */

typedef struct {
    uint32_t magic;
    int8_t   octave;
    uint8_t  slot;
    uint8_t  midi_ch;
    uint8_t  vel_curve;
    uint8_t  bend_range;
    uint8_t  prs_dest;                   /* 0=OFF, 1=WAH, 2=BARK, 3=TREM */
    uint8_t  ble_off;
    uint8_t  rsv;
} tm_settings_t;

typedef struct {
    uint32_t    magic;
    uint32_t    version;
    uint32_t    count;
    uint32_t    rsv;
    tm_preset_t p[TM_USER_HALF];
} tm_user_bank_t;

_Static_assert(sizeof(tm_user_bank_t) <= PLAT_STORE_MAX, "tm_user_bank_t fits in store object");

static tm_settings_t  set;
static tm_user_bank_t user_a PLAT_POOL;
static tm_user_bank_t user_b PLAT_POOL;

static tm_preset_t edit_p;
static tm_preset_t saved_copy;
static uint8_t dirty;
static uint8_t comparing;
static uint8_t save_mode;
static uint8_t save_slot;
static uint8_t save_name_idx;

/* -------------------------------------------------------------- UI pages --- */
enum {
    PG_HOME = 0,                         /* HOME    : Bark, Mute/Tine, Auto-Wah, Phaser/Trem */
    PG_MECH,                             /* EDIT 1/2: Model, Pickup (A-B..B), Rocker EQ, Key Clack */
    PG_BODY,                             /* EDIT 2/2: Yarn Mute, Decay, Hammer, Stiffness */
    PG_TONE,                             /* SEL  1/2: Bark, Bell/Tine, Bass EQ, Treble EQ */
    PG_WAH,                              /* SEL  2/2: Auto-Wah, Wah Sens, Wah Reso, Amp Drive */
    PG_MOD,                              /* ENV/LFO : Trem Mode, Trem Depth, Trem Rate, Phaser */
    PG_FX1,                              /* FX   1/2: Phaser Rate, Chorus Mode, Chorus Mix, Stereo */
    PG_FX2,                              /* FX   2/2: Reverb Mode, Rev Mix, Rev Size, Volume */
    PG_GLO,                              /* GLO     : MIDI Ch, Vel Curve, Bend, Pressure Dest */
    PG_COUNT
};

static const char *const PG_NAME[PG_COUNT] = {
    "HOME", "CLAV/MECH", "STRING", "TONE/EQ", "WAH/AMP",
    "TREM/PHS", "MOD FX", "SPACE", "GLOBAL"
};

static const char *const MOD_STR[TM_NMODELS] = {
    "CLAV D6", "RHODES I", "RHODES II", "WURLI 200", "CP-80"
};
static const char *const PK_STR[TM_NPICKUPS] = {
    "A-B OUT", "A+B IN", "A BRG", "B NECK"
};
static const char *const PK_SHORT[TM_NPICKUPS] = {
    "A-B", "A+B", "A", "B"
};
static const char *const RK_STR[TM_NROCKERS] = {
    "BRILL", "TREB", "MED", "SOFT", "DYNO", "FLAT"
};
static const char *const TR_STR[TM_NTREM] = {
    "OFF", "SUITCS", "WURLI", "DEEP"
};
static const char *const CHR_STR[TM_NCHR] = {
    "OFF", "CE-1", "DYNO", "WIDE"
};
static const char *const REV_STR[TM_NREV] = {
    "OFF", "SPRING", "ROOM", "HALL"
};
static const char *const CAT_STR[4] = {
    "CLAV", "RHODES", "WURLI", "GRAND"
};
static const char *const VCURVE_STR[3] = {
    "SOFT", "NORM", "HARD"
};
static const char *const PRS_STR[4] = {
    "OFF", "WAH", "BARK", "TREM"
};

static const char *const USER_NAMES[13] = {
    "(KEEP)", "USER CLAV", "FUNK D6", "WAH CLAV", "USER RHODES",
    "SUITCASE", "DYNO EP", "USER WURLI", "WURLI 200A", "USER CP-80",
    "DRY TINE", "BARK EP", "VINTAGE EP"
};

static struct {
    uint8_t  page;
    uint8_t  redraw;
    uint32_t keys, btn;
    uint8_t  vel[NKEYS], prs[NKEYS];
    int32_t  key_note[NKEYS];
    uint32_t rec_t;
    uint32_t turned_at[4];
    char     msg[2][24];
    uint32_t msg_until;
    uint32_t cpu_pct;
} ui;

/* Built-in Funk Clavinet / Soul EP Demo Player */
static struct {
    uint8_t  on;
    uint8_t  step;
    int8_t   cur_note;
    uint32_t next_ms;
    uint32_t off_ms;
} demo;

/* Syncopated Stevie-inspired funk clavinet riff in Eb/E minor */
static const uint8_t CLAV_DEMO_NOTES[16] = {
    52, 55, 59, 62, 64, 62, 59, 55,
    52, 64, 62, 59, 57, 55, 57, 59
};
static const uint8_t CLAV_DEMO_VELS[16] = {
    114, 84, 96, 118, 122, 86, 104, 80,
    116, 112, 92, 108, 118, 88, 96, 110
};

static volatile uint32_t midi_rx_cnt;
static volatile uint8_t  midi_pc_pending;
static volatile uint8_t  midi_pc_val;
static volatile uint8_t  midi_cc_dirty;

/* --------------------------------------------------------- string helpers --- */
static void s_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}

static void s_copy(char *d, const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; i + 1u < max && s && s[i]; i++) d[i] = s[i];
    d[i] = 0;
}

static void s_int(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

static void s_signed(int32_t v, char *b)
{
    if (v > 0) { *b++ = '+'; s_int(v, b); }
    else s_int(v, b);
}

static void s_slot_tag(uint32_t slot, char *b)
{
    uint32_t n = (slot < TM_NFACTORY) ? slot : (slot - TM_NFACTORY);
    b[0] = (slot < TM_NFACTORY) ? 'P' : 'U';
    b[1] = (char)('0' + (n / 10u) % 10u);
    b[2] = (char)('0' + n % 10u);
    b[3] = 0;
}

/* ------------------------------------------------------ preset persistence --- */
static tm_preset_t *user_ptr(uint32_t uidx)
{
    uidx &= 63u;
    if (uidx < TM_USER_HALF) return &user_a.p[uidx];
    return &user_b.p[uidx - TM_USER_HALF];
}

static const tm_preset_t *slot_ptr(uint32_t slot)
{
    if (slot < TM_NFACTORY) return &TM_FACTORY[slot];
    return user_ptr(slot - TM_NFACTORY);
}

static void init_user_slot(tm_preset_t *dst, uint32_t uidx)
{
    *dst = TM_FACTORY[0];
    dst->name[0] = 'U'; dst->name[1] = 'S'; dst->name[2] = 'E'; dst->name[3] = 'R';
    dst->name[4] = ' ';
    dst->name[5] = (char)('0' + (uidx / 10u) % 10u);
    dst->name[6] = (char)('0' + uidx % 10u);
    dst->name[7] = 0;
}

static void user_banks_default(void)
{
    uint32_t i;
    user_a.magic = TM_USER_MAGIC; user_a.version = 1u; user_a.count = TM_USER_HALF; user_a.rsv = 0u;
    user_b.magic = TM_USER_MAGIC; user_b.version = 1u; user_b.count = TM_USER_HALF; user_b.rsv = 0u;
    for (i = 0; i < TM_NUSER; i++) init_user_slot(user_ptr(i), i);
}

static void settings_defaults(void)
{
    set.magic = TM_SET_MAGIC;
    set.octave = 0;
    set.slot = 0u;
    set.midi_ch = 0u;
    set.vel_curve = 1u;
    set.bend_range = 2u;
    set.prs_dest = 1u;
    set.ble_off = 0u;
    set.rsv = 0u;
}

static void sanitize_preset(tm_preset_t *p)
{
    p->name[15] = 0;
    if (p->cat > 3u) p->cat = 0u;
    if (p->model >= TM_NMODELS) p->model = 0u;
    if (p->pickup >= TM_NPICKUPS) p->pickup = 0u;
    if (p->rocker >= TM_NROCKERS) p->rocker = 0u;
    if (p->bark > 127u) p->bark = 60u;
    if (p->tine > 127u) p->tine = 80u;
    if (p->mute > 127u) p->mute = 20u;
    if (p->decay > 127u) p->decay = 70u;
    if (p->hammer > 127u) p->hammer = 70u;
    if (p->rel_clack > 127u) p->rel_clack = 60u;
    if (p->stiffness > 127u) p->stiffness = 44u;
    if (p->vel_sens > 127u) p->vel_sens = 92u;
    if (p->bass_eq > 127u) p->bass_eq = 64u;
    if (p->treb_eq > 127u) p->treb_eq = 64u;
    if (p->wah_amt > 127u) p->wah_amt = 0u;
    if (p->wah_sens > 127u) p->wah_sens = 74u;
    if (p->wah_reso > 127u) p->wah_reso = 68u;
    if (p->phaser_mix > 127u) p->phaser_mix = 0u;
    if (p->phaser_rate > 127u) p->phaser_rate = 30u;
    if (p->trem_mode >= TM_NTREM) p->trem_mode = TM_TR_OFF;
    if (p->trem_depth > 127u) p->trem_depth = 0u;
    if (p->trem_rate > 127u) p->trem_rate = 42u;
    if (p->amp_drive > 127u) p->amp_drive = 20u;
    if (p->chr_mode >= TM_NCHR) p->chr_mode = TM_CHR_OFF;
    if (p->chr_mix > 127u) p->chr_mix = 0u;
    if (p->rev_mode >= TM_NREV) p->rev_mode = TM_REV_OFF;
    if (p->rev_mix > 127u) p->rev_mix = 0u;
    if (p->rev_size > 127u) p->rev_size = 30u;
    if (p->stereo > 127u) p->stereo = 56u;
    if (p->detune > 127u) p->detune = 14u;
    if (p->volume > 127u) p->volume = 108u;
    if (p->transpose < 40u || p->transpose > 88u) p->transpose = 64u;
}

static void load_slot(uint32_t slot)
{
    if (slot >= TM_TOTAL_SLOTS) slot = 0u;
    set.slot = (uint8_t)slot;
    edit_p = *slot_ptr(slot);
    sanitize_preset(&edit_p);
    saved_copy = edit_p;
    dirty = 0u;
    comparing = 0u;
    save_mode = 0u;
    tm_load_preset(&edit_p);
    ui.redraw = 1u;
}

static void store_load_all(void)
{
    uint32_t i;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != TM_SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.slot >= TM_TOTAL_SLOTS || set.midi_ch > 16u
        || set.vel_curve > 2u || set.bend_range < 1u || set.bend_range > 12u
        || set.prs_dest > 3u || set.ble_off > 1u) {
        settings_defaults();
    }
    user_banks_default();
    if (plat_store_load(OBJ_USER_A, &user_a, sizeof user_a) != (int)sizeof user_a
        || user_a.magic != TM_USER_MAGIC || user_a.count != TM_USER_HALF) {
        user_a.magic = TM_USER_MAGIC; user_a.version = 1u; user_a.count = TM_USER_HALF; user_a.rsv = 0u;
        for (i = 0; i < TM_USER_HALF; i++) init_user_slot(&user_a.p[i], i);
    }
    if (plat_store_load(OBJ_USER_B, &user_b, sizeof user_b) != (int)sizeof user_b
        || user_b.magic != TM_USER_MAGIC || user_b.count != TM_USER_HALF) {
        user_b.magic = TM_USER_MAGIC; user_b.version = 1u; user_b.count = TM_USER_HALF; user_b.rsv = 0u;
        for (i = 0; i < TM_USER_HALF; i++) init_user_slot(&user_b.p[i], TM_USER_HALF + i);
    }
}

int tm_ble_off(void) { return set.ble_off; }

/* ------------------------------------------------------------- MIDI input --- */
static void midi_in_poll(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        uint32_t cmd = st & 0xF0u;
        uint32_t ch = (st & 0x0Fu) + 1u;
        (void)port;

        if (st >= 0xF8u) continue;
        if (set.midi_ch != 0u && ch != set.midi_ch) continue;
        midi_rx_cnt++;

        if (cmd == 0x90u && d2 > 0u) {
            tm_note_on((uint8_t)d1, (uint8_t)d2);
        } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) {
            tm_note_off((uint8_t)d1);
        } else if (cmd == 0xA0u) {
            tm_poly_pressure((uint8_t)d1, (uint8_t)d2);
        } else if (cmd == 0xD0u) {
            tm_pressure((uint8_t)d1);
        } else if (cmd == 0xE0u) {
            int16_t pb = (int16_t)((d1 | (d2 << 7)) - 8192);
            tm_pitch_bend(pb);
        } else if (cmd == 0xC0u) {
            midi_pc_val = (uint8_t)(d1 % TM_TOTAL_SLOTS);
            midi_pc_pending = 1u;
        } else if (cmd == 0xB0u) {
            if (d1 == 1u) {
                tm_mod_wheel((uint8_t)d2);
            } else if (d1 == 64u) {
                tm_sustain(d2 >= 64u ? 1u : 0u);
            } else if (d1 == 120u || d1 == 123u) {
                tm_all_notes_off();
            } else if (d1 == 74u) {
                edit_p.wah_amt = (uint8_t)d2;
                tm_load_preset(&edit_p);
                midi_cc_dirty = 1u;
            } else if (d1 == 71u) {
                edit_p.bark = (uint8_t)d2;
                tm_load_preset(&edit_p);
                midi_cc_dirty = 1u;
            } else if (d1 == 72u) {
                edit_p.mute = (uint8_t)d2;
                tm_load_preset(&edit_p);
                midi_cc_dirty = 1u;
            } else if (d1 == 91u) {
                edit_p.rev_mix = (uint8_t)d2;
                if (d2 > 0u && edit_p.rev_mode == TM_REV_OFF) edit_p.rev_mode = TM_REV_ROOM;
                tm_load_preset(&edit_p);
                midi_cc_dirty = 1u;
            }
        }
    }
}

/* ----------------------------------------------------- lifecycle callbacks --- */
void app_init(void)
{
    uint32_t i;
    tm_init();
    store_load_all();
    tm_set_bend_range(set.bend_range);
    tm_set_vel_curve(set.vel_curve);
    tm_set_prs_dest(set.prs_dest);
    load_slot(set.slot);
    for (i = 0; i < NKEYS; i++) ui.key_note[i] = -1;
    demo.on = 0u;
    demo.cur_note = -1;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    midi_in_poll();
    tm_render(lr, n, master_q12);
}

void app_panic(void)
{
    uint32_t i;
    demo.on = 0u;
    demo.cur_note = -1;
    for (i = 0; i < NKEYS; i++) ui.key_note[i] = -1;
    tm_panic();
}

/* ------------------------------------------------------ speech & toast --- */
void app_say(const char *a, const char *b)
{
    char t[48];
    s_copy(ui.msg[0], a ? a : "", 24u);
    s_copy(ui.msg[1], b ? b : "", 24u);
    ui.msg_until = plat_ms() + 1150u;
    ui.redraw = 1u;
    if (ann_on()) {
        t[0] = 0;
        s_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { s_cat(t, " "); s_cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}

static void speak(void)
{
    if (ann_on() && ann_where()) {
        char t[96], tag[6];
        s_slot_tag(set.slot, tag);
        t[0] = 0;
        s_cat(t, "TineMaestro "); s_cat(t, tag); s_cat(t, " ");
        s_cat(t, edit_p.name); s_cat(t, ". "); s_cat(t, PG_NAME[ui.page]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* ------------------------------------------------------ demo sequencer --- */
static void demo_toggle(int on)
{
    if (on) {
        demo.on = 1u;
        demo.step = 0u;
        demo.cur_note = -1;
        demo.next_ms = plat_ms();
        demo.off_ms = 0u;
    } else {
        if (demo.cur_note >= 0) {
            tm_note_off((uint8_t)demo.cur_note);
            demo.cur_note = -1;
        }
        demo.on = 0u;
    }
}

static void demo_tick(uint32_t now)
{
    if (!demo.on) return;
    if (demo.cur_note >= 0 && now >= demo.off_ms) {
        tm_note_off((uint8_t)demo.cur_note);
        demo.cur_note = -1;
    }
    if (now >= demo.next_ms) {
        uint8_t n = CLAV_DEMO_NOTES[demo.step & 15u];
        uint8_t v = CLAV_DEMO_VELS[demo.step & 15u];
        uint32_t step_ms = (edit_p.model == TM_MOD_CLAV) ? 185u : 320u;
        uint32_t hold_ms = (edit_p.model == TM_MOD_CLAV) ? 105u : 230u;
        if (demo.cur_note >= 0) tm_note_off((uint8_t)demo.cur_note);
        tm_note_on(n, v);
        demo.cur_note = (int8_t)n;
        demo.off_ms = now + hold_ms;
        demo.next_ms = now + step_ms;
        demo.step = (uint8_t)((demo.step + 1u) & 15u);
    }
}

/* ------------------------------------------------------ knob editing --- */
static int32_t adj_u8(uint8_t *p, int32_t d, int32_t lo, int32_t hi)
{
    int32_t v = clamp((int32_t)*p + d, lo, hi);
    *p = (uint8_t)v;
    return v;
}

static void apply_edit(const char *lbl, const char *val)
{
    dirty = 1u;
    comparing = 0u;
    tm_load_preset(&edit_p);
    app_say(lbl, val);
}

static void apply_edit_num(const char *lbl, int32_t val)
{
    char b[12];
    s_int(val, b);
    apply_edit(lbl, b);
}

static void turn_knob(uint32_t k, int32_t d)
{
    int32_t v;
    int32_t step = (d > 1 || d < -1) ? (d * 3) : (d * 2);
    ui.turned_at[k] = plat_ms();
    ui.redraw = 1u;

    if (save_mode) {
        if (k == 0u) {
            int32_t n = (int32_t)save_name_idx + d;
            while (n < 0) n += 13;
            while (n >= 13) n -= 13;
            save_name_idx = (uint8_t)n;
        }
        return;
    }

    switch (ui.page) {
    case PG_HOME:
        if (k == 0u) {
            v = adj_u8(&edit_p.bark, step, 0, 127);
            apply_edit_num("BARK", v);
        } else if (k == 1u) {
            if (edit_p.model == TM_MOD_CLAV) {
                v = adj_u8(&edit_p.mute, step, 0, 127);
                apply_edit_num("MUTE", v);
            } else {
                v = adj_u8(&edit_p.tine, step, 0, 127);
                apply_edit_num("TINE", v);
            }
        } else if (k == 2u) {
            v = adj_u8(&edit_p.wah_amt, step, 0, 127);
            apply_edit_num("AUTOWAH", v);
        } else {
            if (edit_p.model == TM_MOD_CLAV) {
                v = adj_u8(&edit_p.phaser_mix, step, 0, 127);
                apply_edit_num("PHASER", v);
            } else {
                v = adj_u8(&edit_p.trem_depth, step, 0, 127);
                if (v > 0 && edit_p.trem_mode == TM_TR_OFF)
                    edit_p.trem_mode = (edit_p.model == TM_MOD_WURLI) ? TM_TR_WURLI : TM_TR_SUITCASE;
                apply_edit_num("TREMOLO", v);
            }
        }
        break;

    case PG_MECH:
        if (k == 0u)      { v = adj_u8(&edit_p.model,     d, 0, (int32_t)TM_NMODELS - 1);  apply_edit("MODEL", MOD_STR[v]); }
        else if (k == 1u) { v = adj_u8(&edit_p.pickup,    d, 0, (int32_t)TM_NPICKUPS - 1); apply_edit("PICKUP", PK_STR[v]); }
        else if (k == 2u) { v = adj_u8(&edit_p.rocker,    d, 0, (int32_t)TM_NROCKERS - 1); apply_edit("ROCKER", RK_STR[v]); }
        else              { v = adj_u8(&edit_p.rel_clack, step, 0, 127);                   apply_edit_num("CLACK", v); }
        break;

    case PG_BODY:
        if (k == 0u)      { v = adj_u8(&edit_p.mute,      step, 0, 127); apply_edit_num("MUTE", v); }
        else if (k == 1u) { v = adj_u8(&edit_p.decay,     step, 0, 127); apply_edit_num("DECAY", v); }
        else if (k == 2u) { v = adj_u8(&edit_p.hammer,    step, 0, 127); apply_edit_num("HAMMER", v); }
        else              { v = adj_u8(&edit_p.stiffness, step, 0, 127); apply_edit_num("STIFF", v); }
        break;

    case PG_TONE:
        if (k == 0u)      { v = adj_u8(&edit_p.bark,    step, 0, 127); apply_edit_num("BARK", v); }
        else if (k == 1u) { v = adj_u8(&edit_p.tine,    step, 0, 127); apply_edit_num("TINE", v); }
        else if (k == 2u) { v = adj_u8(&edit_p.bass_eq, step, 0, 127); apply_edit_num("BASS", v - 64); }
        else              { v = adj_u8(&edit_p.treb_eq, step, 0, 127); apply_edit_num("TREBLE", v - 64); }
        break;

    case PG_WAH:
        if (k == 0u)      { v = adj_u8(&edit_p.wah_amt,   step, 0, 127); apply_edit_num("AUTOWAH", v); }
        else if (k == 1u) { v = adj_u8(&edit_p.wah_sens,  step, 0, 127); apply_edit_num("WAH SENS", v); }
        else if (k == 2u) { v = adj_u8(&edit_p.wah_reso,  step, 0, 127); apply_edit_num("WAH RESO", v); }
        else              { v = adj_u8(&edit_p.amp_drive, step, 0, 127); apply_edit_num("AMP DRV", v); }
        break;

    case PG_MOD:
        if (k == 0u)      { v = adj_u8(&edit_p.trem_mode,  d, 0, (int32_t)TM_NTREM - 1); apply_edit("TREMOLO", TR_STR[v]); }
        else if (k == 1u) { v = adj_u8(&edit_p.trem_depth, step, 0, 127);                apply_edit_num("TREM DEP", v); }
        else if (k == 2u) { v = adj_u8(&edit_p.trem_rate,  step, 0, 127);                apply_edit_num("TREM SPD", v); }
        else              { v = adj_u8(&edit_p.phaser_mix, step, 0, 127);                apply_edit_num("PHASER", v); }
        break;

    case PG_FX1:
        if (k == 0u)      { v = adj_u8(&edit_p.phaser_rate, step, 0, 127); apply_edit_num("PHS SPD", v); }
        else if (k == 1u) {
            v = adj_u8(&edit_p.chr_mode, d, 0, (int32_t)TM_NCHR - 1);
            if (v > 0 && edit_p.chr_mix == 0u) edit_p.chr_mix = 34u;
            apply_edit("CHORUS", CHR_STR[v]);
        }
        else if (k == 2u) { v = adj_u8(&edit_p.chr_mix, step, 0, 127); apply_edit_num("CHR MIX", v); }
        else              { v = adj_u8(&edit_p.stereo,  step, 0, 127); apply_edit_num("STEREO", v); }
        break;

    case PG_FX2:
        if (k == 0u)      { v = adj_u8(&edit_p.rev_mode, d, 0, (int32_t)TM_NREV - 1); apply_edit("REVERB", REV_STR[v]); }
        else if (k == 1u) { v = adj_u8(&edit_p.rev_mix,  step, 0, 127);               apply_edit_num("REV MIX", v); }
        else if (k == 2u) { v = adj_u8(&edit_p.rev_size, step, 0, 127);               apply_edit_num("REV SIZE", v); }
        else              { v = adj_u8(&edit_p.volume,   step, 0, 127);               apply_edit_num("VOLUME", v); }
        break;

    case PG_GLO:
        if (k == 0u) {
            char b[8];
            v = adj_u8(&set.midi_ch, d, 0, 16);
            if (v == 0) s_copy(b, "OMNI", 8u); else s_int(v, b);
            plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            app_say("MIDI CH", b);
        } else if (k == 1u) {
            v = adj_u8(&set.vel_curve, d, 0, 2);
            tm_set_vel_curve((uint8_t)v);
            plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            app_say("VELOCITY", VCURVE_STR[v]);
        } else if (k == 2u) {
            char b[8];
            v = adj_u8(&set.bend_range, d, 1, 12);
            tm_set_bend_range((uint8_t)v);
            s_int(v, b); s_cat(b, " ST");
            plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            app_say("BEND", b);
        } else {
            v = adj_u8(&set.prs_dest, d, 0, 3);
            tm_set_prs_dest((uint8_t)v);
            plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            app_say("PRESSURE", PRS_STR[v]);
        }
        break;

    default:
        break;
    }
}

static void save_confirm_write(void)
{
    int rc_p, rc_s;
    char tag[6];
    if (save_name_idx > 0u && save_name_idx < 13u)
        s_copy(edit_p.name, USER_NAMES[save_name_idx], 16u);

    *user_ptr(save_slot) = edit_p;
    set.slot = (uint8_t)(TM_NFACTORY + save_slot);
    saved_copy = edit_p;
    comparing = 0u;
    save_mode = 0u;

    tm_all_notes_off();
    if (save_slot < TM_USER_HALF)
        rc_p = plat_store_save(OBJ_USER_A, &user_a, sizeof user_a);
    else
        rc_p = plat_store_save(OBJ_USER_B, &user_b, sizeof user_b);
    rc_s = plat_store_save(OBJ_SETTINGS, &set, sizeof set);

    s_slot_tag(set.slot, tag);
    if (rc_p == 0 && rc_s == 0) {
        dirty = 0u;
        app_say("STORED", tag);
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* ----------------------------------------------------------- input handler --- */
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;

    if (midi_pc_pending) {
        uint8_t pc = midi_pc_val;
        midi_pc_pending = 0u;
        load_slot(pc);
        {
            char tag[6];
            s_slot_tag(pc, tag);
            app_say(tag, edit_p.name);
        }
    }
    if (midi_cc_dirty) {
        midi_cc_dirty = 0u;
        dirty = 1u;
        ui.redraw = 1u;
    }

    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            int32_t note = 53 + (int32_t)k + 12 * set.octave;
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0u;
            ui.key_note[k] = note;
            tm_note_on((uint8_t)note, (uint8_t)v);
            plat_midi_send(0x09u | (0x90u << 8) | ((uint32_t)note << 16) | (v << 24), TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = 0u;
            ui.key_note[k] = -1;
            if (note >= 0) {
                tm_note_off((uint8_t)note);
                plat_midi_send(0x08u | (0x80u << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
            }
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = touch_pressure(k);
            if (note >= 0) {
                tm_poly_pressure((uint8_t)note, ui.prs[k]);
                plat_midi_send(0x0Au | (0xA0u << 8) | ((uint32_t)note << 16) | ((uint32_t)ui.prs[k] << 24),
                               TO_USB | TO_BLE);
            }
            ui.redraw = 1u;
        }
    }

    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit)) continue;

        if (save_mode && k != B_SAVE) {
            save_mode = 0u;
            app_say("SAVE", "CANCEL");
            continue;
        }

        if (k == B_HOME) {
            ui.page = PG_HOME; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_EDIT) {
            ui.page = (ui.page == PG_MECH) ? PG_BODY : PG_MECH;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_SEL) {
            ui.page = (ui.page == PG_TONE) ? PG_WAH : PG_TONE;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_ENV || k == B_LFO) {
            ui.page = PG_MOD; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_FX) {
            ui.page = (ui.page == PG_FX1) ? PG_FX2 : PG_FX1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_GLO) {
            ui.page = PG_GLO; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_OCTDN || k == B_OCTUP) {
            int32_t o = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            if (o != set.octave) {
                char b[6];
                set.octave = (int8_t)o;
                s_signed(o, b);
                app_say("OCTAVE", b);
            }
        } else if (k == B_PLAY) {
            int on = !demo.on;
            demo_toggle(on);
            app_say("DEMO", on ? "PLAY" : "STOP");
        } else if (k == B_ARP) {
            tm_preset_t tmp = edit_p;
            edit_p = saved_copy;
            saved_copy = tmp;
            comparing = (uint8_t)!comparing;
            tm_load_preset(&edit_p);
            app_say("COMPARE", comparing ? "ORIG" : "EDIT");
        } else if (k == B_SEQ) {
            uint32_t next = (set.slot < TM_NFACTORY)
                          ? (TM_NFACTORY + (set.slot % TM_NUSER))
                          : ((set.slot - TM_NFACTORY) % TM_NFACTORY);
            char tag[6];
            load_slot(next);
            s_slot_tag(next, tag);
            app_say(next < TM_NFACTORY ? "PRESET" : "USER", tag);
        } else if (k == B_SAVE) {
            if (!save_mode) {
                save_mode = 1u;
                save_slot = (set.slot >= TM_NFACTORY) ? (uint8_t)(set.slot - TM_NFACTORY) : 0u;
                save_name_idx = 0u;
                ui.msg_until = 0u;
                ui.redraw = 1u;
            } else {
                save_confirm_write();
            }
        } else if (k == B_REC && FM1B_BLE) {
            ui.rec_t = plat_ms();
        }
    }

    if (FM1B_BLE && ui.rec_t) {
        if ((btn >> B_REC) & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0u;
                set.ble_off = (uint8_t)!set.ble_off;
                plat_ble_enable(!set.ble_off);
                plat_store_save(OBJ_SETTINGS, &set, sizeof set);
                app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
            }
        } else {
            ui.rec_t = 0u;
            tm_all_notes_off();
            app_say("VOICES", "MUTED");
        }
    }

    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (save_mode) {
            int32_t s = (int32_t)save_slot + e;
            while (s < 0) s += (int32_t)TM_NUSER;
            while (s >= (int32_t)TM_NUSER) s -= (int32_t)TM_NUSER;
            save_slot = (uint8_t)s;
            ui.redraw = 1u;
        } else {
            int32_t idx = (int32_t)set.slot + e;
            while (idx < 0) idx += (int32_t)TM_TOTAL_SLOTS;
            while (idx >= (int32_t)TM_TOTAL_SLOTS) idx -= (int32_t)TM_TOTAL_SLOTS;
            load_slot((uint32_t)idx);
            {
                char tag[6];
                s_slot_tag((uint32_t)idx, tag);
                app_say(tag, edit_p.name);
            }
        }
    }

    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (!save_mode) {
            int32_t pg = (int32_t)ui.page + e;
            while (pg < 0) pg += PG_COUNT;
            while (pg >= PG_COUNT) pg -= PG_COUNT;
            ui.page = (uint8_t)pg;
            ui.msg_until = 0u;
            ui.redraw = 1u;
        }
    }

    /* ALGO encoder: on Clavinet cycles D6 Pickup Combo (A-B / A+B / A / B);
     * on other models cycles the 5 Electromechanical Models (or in PG_MECH cycles Model)! */
    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (!save_mode) {
            if (edit_p.model == TM_MOD_CLAV && ui.page == PG_HOME) {
                int32_t pk = (int32_t)edit_p.pickup + e;
                while (pk < 0) pk += (int32_t)TM_NPICKUPS;
                while (pk >= (int32_t)TM_NPICKUPS) pk -= (int32_t)TM_NPICKUPS;
                edit_p.pickup = (uint8_t)pk;
                apply_edit("PICKUP", PK_STR[pk]);
            } else {
                int32_t m = (int32_t)edit_p.model + e;
                while (m < 0) m += (int32_t)TM_NMODELS;
                while (m >= (int32_t)TM_NMODELS) m -= (int32_t)TM_NMODELS;
                edit_p.model = (uint8_t)m;
                apply_edit("MODEL", MOD_STR[m]);
            }
        }
    }

    for (k = 0; k < 4u; k++) {
        if ((e = plat_enc((int)(EN_K1 + k))) != 0) turn_knob(k, e);
    }

    if (keys != ui.keys || btn != ui.btn) ui.redraw = 1u;
    ui.keys = keys;
    ui.btn = btn;

    {
        uint32_t bleds = 0u;
        if (ui.page == PG_HOME) bleds |= 1u << B_HOME;
        else if (ui.page == PG_MECH || ui.page == PG_BODY) bleds |= 1u << B_EDIT;
        else if (ui.page == PG_TONE || ui.page == PG_WAH)  bleds |= 1u << B_SEL;
        else if (ui.page == PG_MOD) bleds |= (1u << B_ENV) | (1u << B_LFO);
        else if (ui.page == PG_FX1 || ui.page == PG_FX2)   bleds |= 1u << B_FX;
        else if (ui.page == PG_GLO) bleds |= 1u << B_GLO;
        if (dirty || save_mode) bleds |= 1u << B_SAVE;
        if (comparing) bleds |= 1u << B_ARP;
        if (set.slot >= TM_NFACTORY) bleds |= 1u << B_SEQ;
        if (demo.on) bleds |= 1u << B_PLAY;
        plat_play_red(0);
        plat_glow(1);
        plat_leds(bleds | btn, keys);
    }
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------- UI drawing --- */

/* Clean Vintage Faceplate Parameter Card */
static void draw_card(int32_t x, int32_t y, int32_t w, int32_t h,
                      const char *ktag, const char *label, const char *val,
                      int32_t pct, int lit)
{
    uint16_t bg = lit ? TM_CARD_HI : TM_CARD;
    uint16_t br = lit ? TM_AMBER : TM_LINE;
    int32_t bw = w - 12;
    int32_t fill = (clamp(pct, 0, 100) * bw) / 100;
    int compact = (w < 80);

    cv_rect(x, y, w, h, br);
    cv_rect(x + 1, y + 1, w - 2, h - 2, bg);
    if (lit) cv_rect(x + 1, y + 1, w - 2, 2, TM_AMBER);

    if (compact) {
        cv_text(x + 5, y + 5, &FONT_T, ktag, TM_AMBER);
        cv_text(x + 14, y + 5, &FONT_T, label, lit ? TM_CREAM : TM_MUTED);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 22, &FONT_B, val,
                lit ? TM_AMBER_HI : TM_CREAM);
    } else {
        cv_text(x + 7, y + 5, &FONT_XS, ktag, TM_AMBER);
        cv_text(x + 26, y + 5, &FONT_XS, label, lit ? TM_CREAM : TM_MUTED);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 23, &FONT_B, val,
                lit ? TM_AMBER_HI : TM_CREAM);
    }

    cv_rect(x + 6, y + h - 7, bw, 3, TM_WELL);
    if (fill > 0) cv_rect(x + 6, y + h - 7, fill, 3, lit ? TM_AMBER_HI : TM_AMBER);
}

/* Context-Aware Electromechanical Chamber:
 *   - CLAV D6: Live vibrating physical string, A/B dual pickup coils (with out-of-phase pilot!),
 *              physical sliding Yarn Mute Bar, Rocker EQ badge, Clack flash, and 6 voice dots!
 *   - RHODES / WURLI / CP-80: Live tine/reed waveform scope + Bark meter + Suitcase Auto-Pan! */
static void draw_chamber(int32_t x, int32_t y, int32_t w, int32_t h,
                         const tm_telemetry_t *tel, int full)
{
    int32_t i;
    int32_t top_y = full ? (y + 16) : (y + 3);
    int32_t bot_y = y + h - (full ? 12 : 3);
    int32_t mid_y = (top_y + bot_y) / 2;
    int32_t amp   = (bot_y - top_y) / 2 - 2;
    int32_t px = x + 8, py = mid_y;

    /* Recessed obsidian well + hairline frame + warm copper corner brackets */
    cv_rect(x, y, w, h, TM_LINE);
    cv_rect(x + 1, y + 1, w - 2, h - 2, TM_WELL);
    cv_rect(x, y, 5, 1, TM_AMBER);             cv_rect(x, y, 1, 5, TM_AMBER);
    cv_rect(x + w - 5, y, 5, 1, TM_AMBER);     cv_rect(x + w - 1, y, 1, 5, TM_AMBER);
    cv_rect(x, y + h - 1, 5, 1, TM_AMBER);     cv_rect(x, y + h - 5, 1, 5, TM_AMBER);
    cv_rect(x + w - 5, y + h - 1, 5, 1, TM_AMBER); cv_rect(x + w - 1, y + h - 5, 1, 5, TM_AMBER);

    /* Subtle centerline */
    cv_rect(x + 8, mid_y, w - 16, 1, RGB(24, 22, 21));

    /* Clavinet D6 Physical Pickup Coils A (13.5%) & B (28.5%) + Sliding Yarn Mute Bar */
    if (edit_p.model == TM_MOD_CLAV) {
        int32_t ax = x + 12 + (int32_t)((w - 24) * 14 / 100);
        int32_t bx = x + 12 + (int32_t)((w - 24) * 30 / 100);
        int a_on = (edit_p.pickup != TM_PK_B_NECK);
        int b_on = (edit_p.pickup != TM_PK_A_BRG);
        int out_ph = (edit_p.pickup == TM_PK_AB_OUT);

        /* Coil A vertical pickup magnet */
        cv_rect(ax - 2, top_y + 1, 5, bot_y - top_y - 2, a_on ? TM_AMBER_LO : RGB(22, 20, 19));
        cv_rect(ax, top_y + 2, 1, bot_y - top_y - 4, a_on ? TM_AMBER : TM_DIM);

        /* Coil B vertical pickup magnet (subtle pilot ruby indicator when out-of-phase A-B!) */
        cv_rect(bx - 2, top_y + 1, 5, bot_y - top_y - 2, b_on ? (out_ph ? RGB(66, 28, 22) : TM_AMBER_LO) : RGB(22, 20, 19));
        cv_rect(bx, top_y + 2, 1, bot_y - top_y - 4, b_on ? (out_ph ? TM_PILOT : TM_AMBER) : TM_DIM);

        /* Physical sliding Yarn Mute Bar from right side */
        if (edit_p.mute > 4u) {
            int32_t mw = ((int32_t)edit_p.mute * 44) / 127;
            cv_rect(x + w - 8 - mw, mid_y - 4, mw, 9, RGB(42, 34, 24));
            cv_rect(x + w - 8 - mw, mid_y - 4, 2, 9, TM_AMBER);
        }
    }

    /* Live 48-point string / tine / reed vibration trace */
    for (i = 0; i < 48; i++) {
        int32_t nx = x + 8 + (i * (w - 16)) / 47;
        float sv = tel->scope[i] * 1.35f;
        if (sv > 1.0f) sv = 1.0f;
        if (sv < -1.0f) sv = -1.0f;
        int32_t ny = mid_y - (int32_t)(sv * (float)amp);
        if (ny < top_y) ny = top_y;
        if (ny > bot_y) ny = bot_y;
        if (i > 0) {
            cv_line(px, py, nx, ny, TM_AMBER);
            if (full) cv_line(px, py - 1, nx, ny - 1, TM_CREAM);
        }
        px = nx;
        py = ny;
    }

    if (full) {
        /* Top spec row: Model + Pickup/Rocker + 6 voice dots */
        cv_text(x + 7, y + 3, &FONT_T, MOD_STR[edit_p.model], TM_AMBER);
        if (edit_p.model == TM_MOD_CLAV) {
            uint16_t pc = (edit_p.pickup == TM_PK_AB_OUT) ? TM_PILOT : TM_CREAM;
            cv_text(x + 64, y + 3, &FONT_T, PK_SHORT[edit_p.pickup], pc);
            cv_text(x + 92, y + 3, &FONT_T, RK_STR[edit_p.rocker], TM_MUTED);
        } else {
            cv_text(x + 72, y + 3, &FONT_T, RK_STR[edit_p.rocker], TM_MUTED);
        }

        /* 6 minimal voice LEDs */
        for (i = 0; i < (int32_t)TM_VOICES; i++) {
            int32_t dx = x + w - 50 + i * 7;
            int on = (tel->voice_mask >> i) & 1u;
            cv_rect(dx, y + 6, 4, 4, on ? TM_AMBER_HI : TM_LINE);
        }

        /* Bottom chamber telemetry strip: Bark/Wah meter + Clack / Suitcase Pan */
        cv_rect(x + 6, bot_y + 1, w - 12, 1, RGB(28, 26, 24));
        cv_text(x + 7, bot_y + 3, &FONT_T, "BRK", TM_DIM);
        {
            int32_t bw = (int32_t)(tel->bark_meter * 42.0f);
            cv_rect(x + 28, bot_y + 6, 44, 3, TM_LINE);
            if (bw > 0) cv_rect(x + 28, bot_y + 6, bw, 3, TM_AMBER);
        }

        if (edit_p.wah_amt > 0u) {
            int32_t ww = (int32_t)(tel->wah_env * 34.0f);
            cv_text(x + 80, bot_y + 3, &FONT_T, "WAH", TM_DIM);
            cv_rect(x + 104, bot_y + 6, 36, 3, TM_LINE);
            if (ww > 0) cv_rect(x + 104, bot_y + 6, ww, 3, TM_AMBER_HI);
        } else if (edit_p.model == TM_MOD_CLAV) {
            cv_text(x + 82, bot_y + 3, &FONT_T, "CLK", tel->clack_flash > 0.25f ? TM_PILOT : TM_DIM);
            cv_text(x + 114, bot_y + 3, &FONT_T, edit_p.mute > 45u ? "MUTE" : "OPEN", TM_DIM);
        }

        /* Right: Suitcase stereo pan dot or Reverb tag */
        if (edit_p.trem_mode != TM_TR_OFF && edit_p.trem_depth > 0u) {
            int32_t cx = x + w - 34;
            int32_t pxp = cx + (int32_t)(tel->pan_pos * 14.0f);
            cv_rect(cx - 16, bot_y + 7, 32, 1, TM_LINE);
            cv_rect(pxp - 2, bot_y + 5, 5, 5, TM_AMBER_HI);
        } else {
            const char *rt = (edit_p.rev_mode == TM_REV_OFF || edit_p.rev_mix == 0u)
                           ? "DRY" : REV_STR[edit_p.rev_mode];
            cv_text(x + w - 7 - text_w(&FONT_T, rt), bot_y + 3, &FONT_T, rt, TM_DIM);
        }
    }
}

static void draw(void)
{
    tm_telemetry_t tel;
    uint32_t i, now = plat_ms();
    char b0[16], b1[16], b2[16], b3[16];
    char tag[6];
    int lit[4];

    tm_get_telemetry(&tel);
    for (i = 0; i < 4u; i++)
        lit[i] = (ui.turned_at[i] && now - ui.turned_at[i] < 450u) ? 1 : 0;

    /* ===== TOP HEADER (240 x 52) ===== */
    cv_begin(240, 52, TM_BG);

    cv_text(6, 2, &FONT_XS, "TineMaestro", TM_CREAM);
    if (demo.on)
        cv_text(98, 3, &FONT_T, "DEMO", TM_AMBER_HI);
    else if (comparing)
        cv_text(98, 3, &FONT_T, "ORIG", TM_AMBER);
    else if (FM1B_BLE)
        cv_text(98, 3, &FONT_T, "BLE", plat_ble_connected() ? TM_AMBER : TM_DIM);

    {
        const char *pt = save_mode ? "SAVE" : PG_NAME[ui.page];
        int32_t pw = text_w(&FONT_T, pt) + 10;
        if (save_mode || ui.page != PG_HOME) {
            cv_rect(234 - pw, 2, pw, 13, TM_AMBER);
            cv_text(234 - pw + 5, 3, &FONT_T, pt, TM_BG);
        } else {
            cv_rect(234 - pw, 2, pw, 13, TM_LINE);
            cv_rect(235 - pw, 3, pw - 2, 11, TM_CARD);
            cv_text(234 - pw + 5, 3, &FONT_T, pt, TM_CREAM);
        }
    }

    /* Single hairline vintage copper trim rule */
    cv_rect(6, 17, 228, 1, TM_AMBER_LO);
    cv_rect(6, 17, 46, 1, TM_AMBER);

    /* Preset Banner (y=21..49) */
    cv_rect(6, 21, 228, 28, TM_LINE);
    cv_rect(7, 22, 226, 26, TM_CARD);
    if (now < ui.msg_until) {
        int32_t x = cv_text(12, 27, &FONT_B, ui.msg[0], TM_AMBER);
        cv_text(x + 8, 27, &FONT_B, ui.msg[1], TM_CREAM);
    } else {
        int is_user = (set.slot >= TM_NFACTORY);
        s_slot_tag(set.slot, tag);
        if (!is_user) {
            cv_rect(10, 25, 34, 20, TM_AMBER);
            cv_text(10 + (34 - text_w(&FONT_XS, tag)) / 2, 27, &FONT_XS, tag, TM_BG);
        } else {
            cv_rect(10, 25, 34, 20, TM_CREAM);
            cv_rect(11, 26, 32, 18, TM_WELL);
            cv_text(10 + (34 - text_w(&FONT_XS, tag)) / 2, 27, &FONT_XS, tag, TM_CREAM);
        }
        {
            int32_t x = cv_text(50, 27, &FONT_B, edit_p.name, TM_CREAM);
            if (dirty) cv_text(x + 3, 27, &FONT_B, "*", TM_AMBER);
        }
        {
            const char *ct = is_user ? "USER" : CAT_STR[edit_p.cat];
            int32_t cw = text_w(&FONT_T, ct);
            cv_text(228 - cw, 30, &FONT_T, ct, TM_MUTED);
        }
    }
    cv_blit(0, 0);

    /* ===== MAIN WORKSPACE (240 x 134, y=52) ===== */
    cv_begin(240, 134, TM_BG);

    if (save_mode) {
        char utag[6];
        s_slot_tag(TM_NFACTORY + save_slot, utag);
        cv_rect(8, 4, 224, 126, TM_AMBER);
        cv_rect(9, 5, 222, 124, TM_CARD);
        cv_text(18, 12, &FONT_B, "STORE TINE PATCH", TM_AMBER);
        cv_rect(18, 30, 204, 1, TM_LINE);
        cv_text(18, 36, &FONT_XS, "USER SLOT (PRESET):", TM_MUTED);
        cv_rect(18, 52, 46, 22, TM_CREAM);
        cv_rect(19, 53, 44, 20, TM_WELL);
        cv_text(27, 56, &FONT_B, utag, TM_CREAM);
        cv_text(72, 56, &FONT_B, user_ptr(save_slot)->name, TM_CREAM);
        cv_text(18, 82, &FONT_XS, "NAME (K1):", TM_MUTED);
        cv_text(86, 82, &FONT_XS, save_name_idx == 0u ? edit_p.name : USER_NAMES[save_name_idx], TM_AMBER_HI);
        cv_rect(18, 102, 204, 21, TM_AMBER);
        cv_text(18 + (204 - text_w(&FONT_XS, "PRESS SAVE TO STORE")) / 2, 106,
                &FONT_XS, "PRESS SAVE TO STORE", TM_BG);
    } else if (ui.page == PG_HOME) {
        draw_chamber(6, 2, 228, 69, &tel, 1);
        s_int(edit_p.bark, b0);
        s_int(edit_p.wah_amt, b2);
        if (edit_p.model == TM_MOD_CLAV) {
            s_int(edit_p.mute, b1);
            s_int(edit_p.phaser_mix, b3);
            draw_card(6,   75, 54, 55, "1", "BRK", b0, (int32_t)edit_p.bark       * 100 / 127, lit[0]);
            draw_card(64,  75, 54, 55, "2", "MUT", b1, (int32_t)edit_p.mute       * 100 / 127, lit[1]);
            draw_card(122, 75, 54, 55, "3", "WAH", b2, (int32_t)edit_p.wah_amt    * 100 / 127, lit[2]);
            draw_card(180, 75, 54, 55, "4", "PHS", b3, (int32_t)edit_p.phaser_mix * 100 / 127, lit[3]);
        } else {
            s_int(edit_p.tine, b1);
            s_int(edit_p.trem_depth, b3);
            draw_card(6,   75, 54, 55, "1", "BRK", b0, (int32_t)edit_p.bark       * 100 / 127, lit[0]);
            draw_card(64,  75, 54, 55, "2", "TIN", b1, (int32_t)edit_p.tine       * 100 / 127, lit[1]);
            draw_card(122, 75, 54, 55, "3", "WAH", b2, (int32_t)edit_p.wah_amt    * 100 / 127, lit[2]);
            draw_card(180, 75, 54, 55, "4", "TRM", b3, (int32_t)edit_p.trem_depth * 100 / 127, lit[3]);
        }
    } else if (ui.page == PG_MECH) {
        draw_chamber(6, 2, 228, 28, &tel, 0);
        s_int(edit_p.rel_clack, b3);
        draw_card(6,   34, 112, 47, "K1", "MODEL",  MOD_STR[edit_p.model],   (int32_t)edit_p.model  * 25, lit[0]);
        draw_card(122, 34, 112, 47, "K2", "PICKUP", PK_STR[edit_p.pickup],   (int32_t)edit_p.pickup * 33, lit[1]);
        draw_card(6,   85, 112, 47, "K3", "ROCKER", RK_STR[edit_p.rocker],   (int32_t)edit_p.rocker * 20, lit[2]);
        draw_card(122, 85, 112, 47, "K4", "CLACK",  b3, (int32_t)edit_p.rel_clack * 100 / 127, lit[3]);
    } else if (ui.page == PG_BODY) {
        draw_chamber(6, 2, 228, 28, &tel, 0);
        s_int(edit_p.mute, b0); s_int(edit_p.decay, b1);
        s_int(edit_p.hammer, b2); s_int(edit_p.stiffness, b3);
        draw_card(6,   34, 112, 47, "K1", "MUTE",   b0, (int32_t)edit_p.mute      * 100 / 127, lit[0]);
        draw_card(122, 34, 112, 47, "K2", "DECAY",  b1, (int32_t)edit_p.decay     * 100 / 127, lit[1]);
        draw_card(6,   85, 112, 47, "K3", "HAMMER", b2, (int32_t)edit_p.hammer    * 100 / 127, lit[2]);
        draw_card(122, 85, 112, 47, "K4", "STIFF",  b3, (int32_t)edit_p.stiffness * 100 / 127, lit[3]);
    } else if (ui.page == PG_TONE) {
        s_int(edit_p.bark, b0); s_int(edit_p.tine, b1);
        s_signed((int32_t)edit_p.bass_eq - 64, b2);
        s_signed((int32_t)edit_p.treb_eq - 64, b3);
        draw_card(6,   6, 112, 58, "K1", "BARK",    b0, (int32_t)edit_p.bark    * 100 / 127, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "TINE",    b1, (int32_t)edit_p.tine    * 100 / 127, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "BASS EQ", b2, (int32_t)edit_p.bass_eq * 100 / 127, lit[2]);
        draw_card(122,69, 112, 58, "K4", "TREB EQ", b3, (int32_t)edit_p.treb_eq * 100 / 127, lit[3]);
    } else if (ui.page == PG_WAH) {
        s_int(edit_p.wah_amt, b0); s_int(edit_p.wah_sens, b1);
        s_int(edit_p.wah_reso, b2); s_int(edit_p.amp_drive, b3);
        draw_card(6,   6, 112, 58, "K1", "AUTOWAH",  b0, (int32_t)edit_p.wah_amt   * 100 / 127, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "WAH SENS", b1, (int32_t)edit_p.wah_sens  * 100 / 127, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "WAH RESO", b2, (int32_t)edit_p.wah_reso  * 100 / 127, lit[2]);
        draw_card(122,69, 112, 58, "K4", "AMP DRV",  b3, (int32_t)edit_p.amp_drive * 100 / 127, lit[3]);
    } else if (ui.page == PG_MOD) {
        s_int(edit_p.trem_depth, b1); s_int(edit_p.trem_rate, b2); s_int(edit_p.phaser_mix, b3);
        draw_card(6,   6, 112, 58, "K1", "TREMOLO",  TR_STR[edit_p.trem_mode], (int32_t)edit_p.trem_mode * 33, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "TREM DEP", b1, (int32_t)edit_p.trem_depth * 100 / 127, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "TREM SPD", b2, (int32_t)edit_p.trem_rate  * 100 / 127, lit[2]);
        draw_card(122,69, 112, 58, "K4", "PHASER",   b3, (int32_t)edit_p.phaser_mix * 100 / 127, lit[3]);
    } else if (ui.page == PG_FX1) {
        s_int(edit_p.phaser_rate, b0); s_int(edit_p.chr_mix, b2); s_int(edit_p.stereo, b3);
        draw_card(6,   6, 112, 58, "K1", "PHS SPD", b0, (int32_t)edit_p.phaser_rate * 100 / 127, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "CHORUS",  CHR_STR[edit_p.chr_mode], (int32_t)edit_p.chr_mode * 33, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "CHR MIX", b2, (int32_t)edit_p.chr_mix * 100 / 127, lit[2]);
        draw_card(122,69, 112, 58, "K4", "STEREO",  b3, (int32_t)edit_p.stereo  * 100 / 127, lit[3]);
    } else if (ui.page == PG_FX2) {
        s_int(edit_p.rev_mix, b1); s_int(edit_p.rev_size, b2); s_int(edit_p.volume, b3);
        draw_card(6,   6, 112, 58, "K1", "REVERB",   REV_STR[edit_p.rev_mode], (int32_t)edit_p.rev_mode * 33, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "REV MIX",  b1, (int32_t)edit_p.rev_mix  * 100 / 127, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "REV SIZE", b2, (int32_t)edit_p.rev_size * 100 / 127, lit[2]);
        draw_card(122,69, 112, 58, "K4", "VOLUME",   b3, (int32_t)edit_p.volume   * 100 / 127, lit[3]);
    } else {
        if (set.midi_ch == 0u) s_copy(b0, "OMNI", 8u); else s_int(set.midi_ch, b0);
        s_int(set.bend_range, b2); s_cat(b2, " ST");
        draw_card(6,   6, 112, 58, "K1", "MIDI CH",  b0, (int32_t)set.midi_ch * 6, lit[0]);
        draw_card(122, 6, 112, 58, "K2", "VEL CRV",  VCURVE_STR[set.vel_curve], (int32_t)set.vel_curve * 50, lit[1]);
        draw_card(6,  69, 112, 58, "K3", "BEND RNG", b2, (int32_t)set.bend_range * 8, lit[2]);
        draw_card(122,69, 112, 58, "K4", "PRESSURE", PRS_STR[set.prs_dest], (int32_t)set.prs_dest * 33, lit[3]);
    }
    cv_blit(0, 52);

    /* ===== BOTTOM TAB BAR + TOUCHPLATE + TELEMETRY (240 x 54, y=186) ===== */
    cv_begin(240, 54, TM_BG);
    cv_rect(0, 0, 240, 1, TM_LINE);
    {
        static const char *const TABS[5] = { "HOME", "MECH", "WAH", "TREM", "FX" };
        int active_tab = (ui.page == PG_HOME) ? 0
                       : (ui.page == PG_MECH || ui.page == PG_BODY) ? 1
                       : (ui.page == PG_TONE || ui.page == PG_WAH)  ? 2
                       : (ui.page == PG_MOD) ? 3
                       : (ui.page == PG_FX1 || ui.page == PG_FX2) ? 4 : -1;
        for (i = 0; i < 5u; i++) {
            int32_t tx = 5 + (int32_t)i * 46;
            int on = ((int)i == active_tab);
            cv_rect(tx, 3, 44, 15, on ? TM_CARD_HI : TM_CARD);
            cv_rect(tx, 16, 44, 2, on ? TM_AMBER : TM_LINE);
            cv_text(tx + (44 - text_w(&FONT_T, TABS[i])) / 2, 5, &FONT_T, TABS[i],
                    on ? TM_AMBER_HI : TM_MUTED);
        }
    }

    /* 27-key vintage touchplate */
    {
        static const uint8_t WK[16] = PLAT_WHITE_KEYS;
        static const uint8_t BK[11] = PLAT_BLACK_KEYS;
        static const uint8_t AT[11] = { 0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14 };
        for (i = 0; i < 16u; i++) {
            int on = (ui.keys >> WK[i]) & 1u;
            cv_rect(8 + (int32_t)i * 14, 27, 12, 9, on ? TM_AMBER : RGB(46, 42, 39));
        }
        for (i = 0; i < 11u; i++) {
            int on = (ui.keys >> BK[i]) & 1u;
            cv_rect(8 + (int32_t)AT[i] * 14 + 8, 22, 10, 6, on ? TM_AMBER_HI : RGB(28, 25, 23));
        }
    }

    cv_text(6, 40, &FONT_XS, "OCT", TM_DIM);
    s_signed(set.octave, b0);
    cv_text(30, 40, &FONT_XS, b0, TM_CREAM);

    cv_text(58, 40, &FONT_XS, MOD_STR[edit_p.model], TM_AMBER);

    cv_text(124, 40, &FONT_XS, "CPU", TM_DIM);
    s_int((int32_t)ui.cpu_pct, b1); s_cat(b1, "%");
    cv_text(148, 40, &FONT_XS, b1, ui.cpu_pct > 75u ? TM_PILOT : TM_MUTED);

    cv_text(182, 40, &FONT_XS, "VOL", TM_DIM);
    s_int((int32_t)(plat_master() * 100u / 4096u), b2); s_cat(b2, "%");
    cv_text(206, 40, &FONT_XS, b2, TM_CREAM);
    cv_blit(0, 186);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, TM_BG);
    ui.redraw = 1u;
}

void app_frame(void)
{
    static uint32_t last_pct, last_ble, last_midi, last_anim_t;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    uint32_t ble_st = (uint32_t)plat_ble_connected();

    demo_tick(now);
    input();
    speak();

    for (i = 0; i < 4u; i++) {
        if (ui.turned_at[i] && now - ui.turned_at[i] >= 450u) {
            ui.turned_at[i] = 0u;
            ui.redraw = 1u;
        }
    }

    if (now - last_anim_t >= 55u) {
        last_anim_t = now;
        ui.cpu_pct = plat_cpu_pct();
        if (ui.page <= PG_BODY || demo.on)
            ui.redraw = 1u;
    }

    if (midi_rx_cnt != last_midi || pct != last_pct || ble_st != last_ble
        || (ui.msg_until && now >= ui.msg_until)) {
        last_midi = midi_rx_cnt;
        last_pct = pct;
        last_ble = ble_st;
        if (now >= ui.msg_until) ui.msg_until = 0u;
        ui.redraw = 1u;
    }

    if (ui.redraw) {
        ui.redraw = 0u;
        draw();
    }
}

int app_file_busy(void) { return demo.on; }

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS || obj == OBJ_USER_A || obj == OBJ_USER_B) {
        store_load_all();
        tm_set_bend_range(set.bend_range);
        tm_set_vel_curve(set.vel_curve);
        tm_set_prs_dest(set.prs_dest);
        load_slot(set.slot);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    tm_telemetry_t tel;
    tm_get_telemetry(&tel);
    if (!strcmp(what, "slot"))          *got = (int)set.slot;
    else if (!strcmp(what, "page"))     *got = (int)ui.page;
    else if (!strcmp(what, "voices"))   *got = (int)tel.active_count;
    else if (!strcmp(what, "model"))    *got = (int)edit_p.model;
    else if (!strcmp(what, "pickup"))   *got = (int)edit_p.pickup;
    else if (!strcmp(what, "rocker"))   *got = (int)edit_p.rocker;
    else if (!strcmp(what, "bark"))     *got = (int)edit_p.bark;
    else if (!strcmp(what, "mute"))     *got = (int)edit_p.mute;
    else if (!strcmp(what, "wah_amt"))  *got = (int)edit_p.wah_amt;
    else if (!strcmp(what, "dirty"))    *got = (int)dirty;
    else if (!strcmp(what, "demo"))     *got = (int)demo.on;
    else if (!strcmp(what, "savemode")) *got = (int)save_mode;
    else return 0;
    return 1;
}
#endif
