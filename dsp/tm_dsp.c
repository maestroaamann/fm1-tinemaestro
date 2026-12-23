/* SPDX-License-Identifier: MPL-2.0 */
/* TineMaestro DSP — Authentic Physical-Modeling Electromechanical Engine for M-VAVE FM-1.
 *
 * Five dedicated physical models:
 *   0. CLAV D6   : True fractional-delay waveguide string with dual magnetic pickup standing-wave
 *                  comb filtering (A-B out-of-phase D6 hollow quack, A+B fat punch, A, B),
 *                  velocity-sculpted tangent-on-anvil strike, physical yarn mute bar,
 *                  1st-order string dispersion, and authentic mechanical key-off clack.
 *   1. RHODES I  : Fender Rhodes Mk I Suitcase 73 — singing tonebar + velocity-driven asymmetric
 *                  magnetic-pickup bark + cantilevered 6.27x/11.55x bell tine modal pair + felt knock.
 *   2. RHODES II : Rhodes Mk II / Dyno-My-Piano — crisp neoprene hammer tip, crystalline bell tines,
 *                  and classic Dyno presence clarity.
 *   3. WURLI 200 : Wurlitzer 200A — nonlinear inverse-gap electrostatic steel reed bark
 *                  (V ~ x + a*x^2 + a^2*x^3), punchy reed chime, and 5.5 Hz mono optical vibrato.
 *   4. CP-80     : Yamaha CP-80 Electric Grand — dual-string waveguide with piezo bridge tap,
 *                  stiff steel-wire dispersion, and crisp acoustic hammer strike.
 *
 * Studio Electromechanical Chain (zero inner-loop divisions, zero XIP calls in PLAT_RAM_CODE):
 *   - Authentic D6 Rocker EQ (BRILL/TREB/MED/SOFT/DYNO/FLAT) + Baxandall Bass/Treble
 *   - Mu-Tron III Envelope Auto-Wah (fast SVF bandpass/lowpass sweep, pressure-responsive)
 *   - 4-Stage Optical Phaser (warm analog notch sweep, bounded feedback)
 *   - Suitcase Stereo Auto-Pan / Wurlitzer Optical Tremolo
 *   - Warm Tube/Transistor Combo Drive, Vintage CE-1/Dyno Chorus, Unity-Gain Schroeder Reverb */

#include "tm_dsp.h"

static void tm_zero(void *dst, uint32_t bytes) {
    uint8_t *p = (uint8_t *)dst;
    for (uint32_t i = 0; i < bytes; i++) p[i] = 0u;
}

/* ----------------------------------------------------- inline SRAM math helpers --- */
static inline __attribute__((always_inline)) float tm_absf(float x) {
    return x < 0.0f ? -x : x;
}

static inline __attribute__((always_inline)) float tm_clampf(float x, float lo, float hi) {
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

/* Fast sin/cos for w in [0, pi], zero libm calls */
static inline __attribute__((always_inline)) void tm_sincos_rad(float w, float *co, float *si) {
    const float HALF_PI = 1.57079633f;
    const float PI_F    = 3.14159265f;
    float sign_c = 1.0f;
    if (w > HALF_PI) {
        w = PI_F - w;
        sign_c = -1.0f;
    }
    float w2 = w * w;
    *si = w * (1.0f + w2 * (-0.16666667f + w2 * (0.00833333f - 0.00019841f * w2)));
    *co = (1.0f + w2 * (-0.5f + w2 * (0.04166667f - 0.00138889f * w2))) * sign_c;
}

/* Fast sin for phase p in [0, 1) */
static inline __attribute__((always_inline)) float tm_sin_unit(float p) {
    float x = p - (float)(int)p;
    if (x < 0.0f) x += 1.0f;
    float t = (x < 0.5f) ? (x * 4.0f - 1.0f) : ((1.0f - x) * 4.0f - 1.0f);
    float s = (x < 0.5f) ? 1.0f : -1.0f;
    float y = 1.0f - t * t;
    return s * y * (0.775f + 0.225f * y);
}

/* Fast exp(-a) for a >= 0, zero division */
static inline __attribute__((always_inline)) float tm_exp_neg(float a) {
    if (a <= 0.0f) return 1.0f;
    if (a > 0.35f) {
        float h = a * 0.25f;
        if (h > 0.5f) h = 0.5f;
        float e = 1.0f - h + 0.5f * h * h - 0.16666667f * h * h * h;
        e *= e;
        return e * e;
    }
    return 1.0f - a + 0.5f * a * a - 0.16666667f * a * a * a;
}

/* Fast 2^(st/12) for small semitone offsets */
static inline __attribute__((always_inline)) float tm_semi_ratio(float st) {
    float x = st * 0.083333333f;
    int oct = (x >= 0.0f) ? (int)x : ((int)x - 1);
    float f = x - (float)oct;
    float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + 0.0111222f * f)));
    while (oct > 0) { p *= 2.0f; oct--; }
    while (oct < 0) { p *= 0.5f; oct++; }
    return p;
}

/* Zero-division cubic soft saturator */
static inline __attribute__((always_inline)) float tm_softclip(float x) {
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - 0.14814815f * x * x * x;
}

static inline __attribute__((always_inline)) float tm_rng(uint32_t *st) {
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return ((float)(int32_t)x) * (1.0f / 2147483648.0f);
}

/* Linear fractional waveguide read (power-of-2 mask) */
#define TM_WG_LEN   1024u
#define TM_WG_MASK  (TM_WG_LEN - 1u)

static inline __attribute__((always_inline)) float tm_wg_read(const float *buf, uint32_t widx, float delay) {
    uint32_t di = (uint32_t)delay;
    float frac = delay - (float)di;
    uint32_t i0 = (widx - di) & TM_WG_MASK;
    uint32_t i1 = (i0 - 1u) & TM_WG_MASK;
    return buf[i0] + frac * (buf[i1] - buf[i0]);
}

/* ----------------------------------------------------- pool & voice structs --- */
#define TM_CHR_LEN  2048u
#define TM_CHR_MASK (TM_CHR_LEN - 1u)

/* Schroeder Reverb prime delay lengths */
#define TM_C0 1116u
#define TM_C1 1188u
#define TM_C2 1277u
#define TM_C3 1356u
#define TM_SP 23u
#define TM_A0 556u
#define TM_A1 441u

typedef struct {
    float wg[TM_VOICES][TM_WG_LEN];          /* 6 x 1024 floats = 24 KB for Clavinet & CP-80 */
    float chr_l[TM_CHR_LEN];                 /* 8 KB */
    float chr_r[TM_CHR_LEN];                 /* 8 KB */
    float cl0[TM_C0], cl1[TM_C1], cl2[TM_C2], cl3[TM_C3];
    float cr0[TM_C0 + TM_SP], cr1[TM_C1 + TM_SP], cr2[TM_C2 + TM_SP], cr3[TM_C3 + TM_SP];
    float al0[TM_A0], al1[TM_A1];
    float ar0[TM_A0 + TM_SP], ar1[TM_A1 + TM_SP];
} tm_pool_t;

static tm_pool_t pool PLAT_POOL;

typedef struct {
    uint8_t  active;
    uint8_t  gate;
    uint8_t  held_by_sus;
    uint8_t  note;
    uint8_t  model;          /* snapshot of model at note-on */
    uint32_t age;

    float    vel;            /* 0..1 curved velocity */
    float    prs;            /* 0..1 poly/channel pressure */
    float    base_hz;
    float    pan_l, pan_r;   /* keyboard stereo image */
    float    det_ratio;      /* subtle per-key vintage tuning micro-drift */

    /* ---- Waveguide state (Clavinet D6 & CP-80) ---- */
    uint32_t wg_widx;
    float    wg_delay;       /* exact period in samples minus loop filter delay */
    float    wg_tap_a;       /* Bridge pickup A distance (pA * L) */
    float    wg_tap_b;       /* Neck pickup B distance (pB * L) */
    float    wg_lp_prev;     /* 1-zero FIR loop damping state (exact constant group delay!) */
    float    wg_ap_x;        /* 1st-order string dispersion allpass input */
    float    wg_ap_y;        /* 1st-order string dispersion allpass output */
    float    wg_dc;          /* tiny waveguide loop DC leak */
    float    wg_fir_a;       /* loop lowpass brightness (yarn mute!) */
    float    wg_rho;         /* per-loop decay gain */
    float    wg_stiff;       /* dispersion allpass coeff */
    float    wg_dc_out;      /* pickup asymmetry DC remove */

    /* CP-80 secondary detuned string oscillator for authentic dual-string shimmer */
    float    cp_ph;
    float    cp_inc;
    float    cp_env;

    /* Tangent / Hammer attack exciter */
    uint32_t atk_pos;
    uint32_t atk_len;
    float    atk_inv_len;
    float    atk_lp;
    float    atk_hp;

    /* Mechanical Key-Off Clack / Felt Damper transient */
    uint32_t clk_pos;
    uint32_t clk_len;
    float    clk_inv_len;
    float    clk_gain;
    float    clk_lp;
    float    clk_hp;

    /* ---- Tine / Reed state (Rhodes Mk I, Mk II, Wurlitzer 200A) ---- */
    float    ph0;            /* fundamental tine/reed phase */
    float    ph1;            /* 2nd/tonebar phase */
    float    ph2;            /* 3rd harmonic / reed phase */
    float    inc0;           /* fundamental phase increment */
    float    env_body;       /* main singing tine/reed envelope */
    float    env_bark;       /* faster velocity bark envelope */
    float    env_tine;       /* rapid bell-tine transient envelope */
    float    dec_body;       /* per-sample multiplier */
    float    dec_bark;
    float    dec_tine;
    float    rel_mult;       /* damper decay multiplier on key release */

    /* 2 coupled-form cantilevered bell-tine resonators (6.27x & 11.55x) */
    float    bu0, bv0, bc0, bs0;
    float    bu1, bv1, bc1, bs1;
    float    tine_dc;        /* asymmetric magnetic/electrostatic DC blocker */

    float    energy;
} tm_voice_t;

typedef struct {
    tm_preset_t p;
    tm_voice_t  v[TM_VOICES];
    uint32_t    age_ctr;
    uint32_t    rng;

    uint8_t     sustain;
    uint8_t     bend_range;
    uint8_t     vel_curve;
    uint8_t     prs_dest;
    float       bend_st;
    float       mod_wheel;
    float       chan_prs;

    float       midi_hz[128];

    /* Global FX state */
    /* Rocker EQ & Baxandall stereo shelves */
    float       eq_lo_l, eq_lo_r;
    float       eq_hi_l, eq_hi_r;
    float       eq_mid_lp_l, eq_mid_bp_l;
    float       eq_mid_lp_r, eq_mid_bp_r;

    /* Mu-Tron III Envelope Auto-Wah */
    float       wah_env;
    float       wah_lp_l, wah_bp_l;
    float       wah_lp_r, wah_bp_r;

    /* 4-Stage Optical Phaser (stereo) */
    float       ph_lfo;
    float       ph_l[4], ph_r[4];
    float       ph_fb_l, ph_fb_r;

    /* Suitcase Stereo Auto-Pan / Wurlitzer Optical Tremolo */
    float       trem_ph;

    /* Chorus & Reverb */
    float       chr_ph;
    uint32_t    chr_idx;
    uint32_t    ci_l[4], ci_r[4], ai_l[2], ai_r[2];
    float       clp_l[4], clp_r[4];
    float       rev_hp_l, rev_hp_r;
    float       out_dc_l, out_dc_r;

    /* Telemetry */
    tm_telemetry_t tel;
} tm_engine_t;

static tm_engine_t eng;

/* ----------------------------------------------------- lifecycle & helpers --- */
void tm_init(void) {
    tm_zero(&eng, (uint32_t)sizeof(eng));
    tm_zero(&pool, (uint32_t)sizeof(pool));
    eng.rng = 0x7A4B19E5u;
    eng.bend_range = 2u;
    eng.vel_curve = 1u;
    eng.prs_dest = 1u;

    const float SEMI = 1.05946309436f;
    const float INV_SEMI = 1.0f / 1.05946309436f;
    float f = 440.0f;
    eng.midi_hz[69] = f;
    for (int i = 70; i < 128; i++) { f *= SEMI; eng.midi_hz[i] = f; }
    f = 440.0f;
    for (int i = 68; i >= 0; i--) { f *= INV_SEMI; eng.midi_hz[i] = f; }
}

void tm_load_preset(const tm_preset_t *p) {
    if (!p) return;
    eng.p = *p;
}

static float tm_apply_vel_curve(uint8_t vel) {
    float x = (float)vel * (1.0f / 127.0f);
    if (eng.vel_curve == 0u) return x * (1.6f - 0.6f * x);
    if (eng.vel_curve == 2u) return x * x;
    return x;
}

static uint32_t tm_alloc_voice(uint8_t note) {
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        if (eng.v[i].active && eng.v[i].note == note) return i;
    }
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        if (!eng.v[i].active) return i;
    }
    uint32_t best = 0u;
    float best_sc = 1e9f;
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        float sc = eng.v[i].energy + (eng.v[i].gate ? 10.0f : 0.0f);
        if (sc < best_sc) { best_sc = sc; best = i; }
    }
    return best;
}

/* Configure voice parameters for current model & pitch */
static void tm_setup_voice_physics(tm_voice_t *vc, float bend_mult) {
    const tm_preset_t *p = &eng.p;
    float hz = vc->base_hz * vc->det_ratio * bend_mult;
    if (hz < 44.0f) hz *= 2.0f; /* wrap sub-F1 safely for waveguide buffer */
    if (hz > 5800.0f) hz = 5800.0f;

    if (vc->model == TM_MOD_CLAV || vc->model == TM_MOD_CP80) {
        float mute_n = (float)p->mute * (1.0f / 127.0f);
        float dec_n  = (float)p->decay * (1.0f / 127.0f);
        float tine_n = (float)p->tine * (1.0f / 127.0f);
        float stf_n  = (float)p->stiffness * (1.0f / 127.0f);

        /* 1-zero FIR loop lowpass coeff a in [0.04..0.48]: exact constant delay = a samples! */
        float fir_a;
        if (vc->model == TM_MOD_CLAV) {
            fir_a = 0.045f + mute_n * 0.36f + (1.0f - tine_n) * 0.14f;
        } else {
            fir_a = 0.055f + (1.0f - tine_n) * 0.22f + mute_n * 0.12f;
        }
        /* Released key engages yarn mute / felt damper immediately! */
        float rho;
        if (!vc->gate && !vc->held_by_sus) {
            float damp_amt = (vc->model == TM_MOD_CLAV) ? (0.45f + mute_n * 0.35f) : (0.55f + mute_n * 0.30f);
            fir_a = tm_clampf(fir_a + 0.24f, 0.05f, 0.49f);
            /* Fast realistic yarn/felt damping: ~35..75 ms regardless of pitch */
            float period_s = 1.0f / hz;
            float tau_rel = 0.024f + (1.0f - damp_amt) * 0.045f;
            rho = tm_exp_neg(period_s / tau_rel);
            if (rho < 0.72f) rho = 0.72f;
            if (rho > 0.985f) rho = 0.985f;
        } else {
            fir_a = tm_clampf(fir_a, 0.04f, 0.46f);
            /* Pitch-compensated RT60 so bass and treble strings decay naturally */
            float tau_s = (vc->model == TM_MOD_CLAV)
                        ? (0.32f + dec_n * dec_n * 2.2f) * (1.0f - mute_n * 0.72f)
                        : (0.75f + dec_n * dec_n * 4.2f);
            if (tau_s < 0.08f) tau_s = 0.08f;
            /* Higher notes naturally decay faster on real strings */
            float pitch_f = 1.0f + (hz * 0.00075f);
            rho = tm_exp_neg((pitch_f / hz) / tau_s);
            if (rho > 0.9993f) rho = 0.9993f;
            if (rho < 0.88f) rho = 0.88f;
        }

        /* Dispersion allpass coeff: slight steel-wire inharmonicity */
        float ap_c = (vc->model == TM_MOD_CLAV) ? (0.04f + stf_n * 0.24f)
                                                : (0.08f + stf_n * 0.30f);
        /* Low-frequency phase delay of 1st-order allpass H(z)=(c+z^-1)/(1+c*z^-1) is (1-c)/(1+c) */
        float ap_delay = (1.0f - ap_c) / (1.0f + ap_c);

        float period = TM_SR / hz;
        float d_tot = period - fir_a - ap_delay;
        if (d_tot < 4.0f) d_tot = 4.0f;
        if (d_tot > (float)(TM_WG_LEN - 8u)) d_tot = (float)(TM_WG_LEN - 8u);

        vc->wg_delay = d_tot;
        vc->wg_fir_a = fir_a;
        vc->wg_rho   = rho;
        vc->wg_stiff = ap_c;

        /* Authentic Hohner Clavinet D6 pickup positions along speaking length!
         * Pickup A (bridge/tangent side) = 13.5% of string length
         * Pickup B (neck/middle side)    = 28.5% of string length
         * On CP-80: Piezo bridge tap at 10.5% and warm body tap at 24% */
        float pA = (vc->model == TM_MOD_CLAV) ? 0.135f : 0.105f;
        float pB = (vc->model == TM_MOD_CLAV) ? 0.285f : 0.240f;
        vc->wg_tap_a = tm_clampf(period * pA, 1.5f, d_tot - 1.5f);
        vc->wg_tap_b = tm_clampf(period * pB, 2.0f, d_tot - 1.0f);

        /* CP-80 dual-string detuned harmonic coupling */
        vc->cp_inc = hz * (1.0014f + (float)p->detune * 0.000035f) * TM_INV_SR;
    } else {
        /* RHODES I, RHODES II, WURLITZER 200A */
        float dec_n  = (float)p->decay * (1.0f / 127.0f);
        float mute_n = (float)p->mute * (1.0f / 127.0f);
        float stf_n  = (float)p->stiffness * (1.0f / 127.0f);

        vc->inc0 = hz * TM_INV_SR;

        /* Authentic pitch-dependent sustain time */
        float base_tau = (vc->model == TM_MOD_WURLI)
                       ? (0.55f + dec_n * dec_n * 2.1f)
                       : (0.95f + dec_n * dec_n * 3.8f);
        float p_scale = 0.65f + (hz * 0.0014f);
        float ab = (p_scale * TM_INV_SR) / base_tau;
        vc->dec_body = tm_exp_neg(ab);
        vc->dec_bark = tm_exp_neg(ab * ((vc->model == TM_MOD_WURLI) ? 2.6f : 3.4f));
        vc->dec_tine = tm_exp_neg(TM_INV_SR / (0.045f + dec_n * 0.14f));
        vc->rel_mult = tm_exp_neg(TM_INV_SR / (0.022f + (1.0f - mute_n) * 0.085f));

        /* Cantilevered metal tine / steel reed upper bell modal pair */
        float r0 = (vc->model == TM_MOD_WURLI) ? (5.78f + stf_n * 0.45f)
                 : (vc->model == TM_MOD_RHODES2) ? (6.267f + stf_n * 0.18f)
                 : (6.24f + stf_n * 0.15f);
        float r1 = (vc->model == TM_MOD_WURLI) ? (9.42f + stf_n * 0.60f)
                 : (11.55f + stf_n * 0.40f);
        const float TWO_PI_INV_SR = 6.2831853f * TM_INV_SR;

        float f0 = hz * r0;
        if (f0 < 17200.0f) {
            float c, s;
            tm_sincos_rad(f0 * TWO_PI_INV_SR, &c, &s);
            float rk = tm_exp_neg(TM_INV_SR / ((vc->model == TM_MOD_RHODES2) ? 0.13f : 0.085f));
            vc->bc0 = rk * c; vc->bs0 = rk * s;
        } else {
            vc->bc0 = 0.0f; vc->bs0 = 0.0f;
        }

        float f1 = hz * r1;
        if (f1 < 17200.0f) {
            float c, s;
            tm_sincos_rad(f1 * TWO_PI_INV_SR, &c, &s);
            float rk = tm_exp_neg(TM_INV_SR / 0.048f);
            vc->bc1 = rk * c; vc->bs1 = rk * s;
        } else {
            vc->bc1 = 0.0f; vc->bs1 = 0.0f;
        }
    }
}

void tm_note_on(uint8_t note, uint8_t vel) {
    if (vel == 0u) { tm_note_off(note); return; }
    const tm_preset_t *p = &eng.p;
    uint32_t idx = tm_alloc_voice(note);
    tm_voice_t *vc = &eng.v[idx];

    int n_tr = (int)note + ((int)p->transpose - 64);
    if (n_tr < 21) n_tr = 21;
    if (n_tr > 108) n_tr = 108;

    vc->active = 1u;
    vc->gate = 1u;
    vc->held_by_sus = 0u;
    vc->note = note;
    vc->model = (p->model < TM_NMODELS) ? p->model : 0u;
    vc->age = ++eng.age_ctr;
    vc->vel = tm_apply_vel_curve(vel);
    vc->prs = 0.0f;
    vc->base_hz = eng.midi_hz[n_tr];

    /* Subtle vintage mechanical tuning variation per key */
    float key_norm = ((float)note - 60.0f) * (1.0f / 36.0f);
    float det_amt = (float)p->detune * (0.0028f / 127.0f);
    float pseudo = (float)(((note * 37u) & 31u) - 16) * (1.0f / 16.0f);
    vc->det_ratio = 1.0f + pseudo * det_amt;

    /* Natural keyboard stereo imaging (bass slightly left, treble slightly right) */
    float st_w = (float)p->stereo * (0.48f / 127.0f);
    float pan = tm_clampf(key_norm * st_w, -0.55f, 0.55f);
    vc->pan_l = 0.707f * (1.0f - pan);
    vc->pan_r = 0.707f * (1.0f + pan);

    /* Cancel any pending release clack */
    vc->clk_pos = vc->clk_len = 0u;

    float vs = (float)p->vel_sens * (1.0f / 127.0f);
    float v_amp = (1.0f - vs) + vs * vc->vel;
    float ham_n = (float)p->hammer * (1.0f / 127.0f);
    float tine_n = (float)p->tine * (1.0f / 127.0f);

    float bend_mult = tm_semi_ratio(eng.bend_st);
    tm_setup_voice_physics(vc, bend_mult);

    if (vc->model == TM_MOD_CLAV || vc->model == TM_MOD_CP80) {
        /* Clear residual waveguide & pre-seed with an authentic velocity-sculpted
         * tangent-on-anvil (Clavinet) or hard felt hammer (CP-80) displacement wave! */
        float *buf = pool.wg[idx];
        uint32_t plen = (uint32_t)vc->wg_delay + 4u;
        if (plen > TM_WG_LEN) plen = TM_WG_LEN;
        tm_zero(buf, TM_WG_LEN * (uint32_t)sizeof(float));

        vc->wg_widx = 0u;
        vc->wg_lp_prev = 0.0f;
        vc->wg_ap_x = 0.0f;
        vc->wg_ap_y = 0.0f;
        vc->wg_dc = 0.0f;
        vc->wg_dc_out = 0.0f;

        /* Pre-seed one clean string period with a triangular/tangent-pinch displacement
         * + velocity-filtered metallic anvil noise burst!
         * Why? On a real Clavinet D6, the tangent slams the string against the anvil at
         * x_strike ~ 12% of the string length, instantly launching a crisp asymmetric wave! */
        float bright = tm_clampf(0.28f + 0.58f * vc->vel + 0.25f * ham_n + 0.15f * tine_n, 0.12f, 0.98f);
        float lp_s = 0.0f;
        float lp_c = 0.09f + bright * bright * 0.78f;
        uint32_t pinch = (plen * 14u) / 100u;
        if (pinch < 2u) pinch = 2u;
        float inv_pinch = 1.0f / (float)pinch;
        float inv_rest  = 1.0f / (float)(plen > pinch ? (plen - pinch) : 1u);

        float mean = 0.0f;
        for (uint32_t k = 0; k < plen; k++) {
            /* Asymmetric pinched string displacement (0 -> +1 at pinch -> 0) */
            float tri = (k < pinch) ? ((float)k * inv_pinch)
                                    : (1.0f - (float)(k - pinch) * inv_rest);
            float nraw = tm_rng(&eng.rng);
            lp_s += (nraw - lp_s) * lp_c;
            float val = (tri * 0.72f + lp_s * (0.28f + 0.42f * ham_n)) * v_amp * 0.95f;
            buf[(TM_WG_LEN - plen + k) & TM_WG_MASK] = val;
            mean += val;
        }
        /* Remove exact DC from initial string displacement (zero thump!) */
        mean /= (float)plen;
        for (uint32_t k = 0; k < plen; k++) {
            buf[(TM_WG_LEN - plen + k) & TM_WG_MASK] -= mean;
        }

        /* Short mechanical tangent/anvil strike knock (2..5 ms) */
        vc->atk_pos = 0u;
        vc->atk_len = (vc->model == TM_MOD_CLAV) ? 140u : 220u;
        vc->atk_inv_len = 1.0f / (float)vc->atk_len;
        vc->atk_lp = 0.0f;
        vc->atk_hp = 0.0f;

        vc->cp_ph = 0.0f;
        vc->cp_env = v_amp;
    } else {
        /* RHODES I / RHODES II / WURLITZER 200A */
        vc->ph0 = 0.0f;
        vc->ph1 = 0.0f;
        vc->ph2 = 0.0f;
        vc->env_body = v_amp;
        vc->env_bark = v_amp * (0.45f + 0.55f * vc->vel);
        vc->env_tine = v_amp * (0.35f + 0.65f * vc->vel);
        vc->tine_dc = 0.0f;

        /* Excite cantilevered metal bell-tine modal pair immediately! */
        float b_amp = v_amp * (0.25f + 0.75f * vc->vel) * (0.12f + 0.88f * tine_n);
        if (vc->model == TM_MOD_RHODES2) b_amp *= 1.38f;
        else if (vc->model == TM_MOD_WURLI) b_amp *= 0.65f;
        vc->bu0 = b_amp * 0.55f;
        vc->bv0 = 0.0f;
        vc->bu1 = b_amp * 0.24f;
        vc->bv1 = 0.0f;

        /* Short neoprene/felt hammer keybed knock (3..6 ms) */
        vc->atk_pos = 0u;
        vc->atk_len = (vc->model == TM_MOD_RHODES2) ? 160u : 240u;
        vc->atk_inv_len = 1.0f / (float)vc->atk_len;
        vc->atk_lp = 0.0f;
        vc->atk_hp = 0.0f;
    }
}

void tm_note_off(uint8_t note) {
    const tm_preset_t *p = &eng.p;
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        tm_voice_t *vc = &eng.v[i];
        if (vc->active && vc->note == note && vc->gate) {
            if (eng.sustain) {
                vc->held_by_sus = 1u;
            } else {
                vc->gate = 0u;
                /* Trigger authentic mechanical Key-Off Clack & Yarn-Damper thump! */
                if (p->rel_clack > 4u) {
                    float rc = (float)p->rel_clack * (1.0f / 127.0f);
                    vc->clk_pos = 0u;
                    vc->clk_len = (vc->model == TM_MOD_CLAV) ? 560u : 380u; /* ~12.7 ms D6 clack! */
                    vc->clk_inv_len = 1.0f / (float)vc->clk_len;
                    vc->clk_gain = rc * (0.45f + 0.55f * vc->vel)
                                 * ((vc->model == TM_MOD_CLAV) ? 0.52f : 0.22f);
                    vc->clk_lp = 0.0f;
                    vc->clk_hp = 0.0f;
                    eng.tel.clack_flash = 1.0f;
                    /* On Clavinet D6, lifting the rubber tangent off the anvil also injects a
                     * tiny pitched release mutter into the yarn-damped waveguide string! */
                    if (vc->model == TM_MOD_CLAV) {
                        uint32_t w = vc->wg_widx;
                        float twang = rc * (0.14f + 0.18f * vc->vel);
                        pool.wg[i][w & TM_WG_MASK] += twang;
                        pool.wg[i][(w - 1u) & TM_WG_MASK] -= twang * 0.7f;
                    }
                }
            }
        }
    }
}

void tm_sustain(uint8_t down) {
    eng.sustain = down ? 1u : 0u;
    if (!eng.sustain) {
        for (uint32_t i = 0; i < TM_VOICES; i++) {
            if (eng.v[i].held_by_sus) {
                eng.v[i].held_by_sus = 0u;
                eng.v[i].gate = 0u;
            }
        }
    }
}

void tm_all_notes_off(void) {
    eng.sustain = 0u;
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        eng.v[i].gate = 0u;
        eng.v[i].held_by_sus = 0u;
    }
}

void tm_panic(void) {
    eng.sustain = 0u;
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        tm_zero(&eng.v[i], (uint32_t)sizeof(tm_voice_t));
    }
    tm_zero(&pool, (uint32_t)sizeof(pool));
    eng.eq_lo_l = eng.eq_lo_r = eng.eq_hi_l = eng.eq_hi_r = 0.0f;
    eng.eq_mid_lp_l = eng.eq_mid_bp_l = eng.eq_mid_lp_r = eng.eq_mid_bp_r = 0.0f;
    eng.wah_env = eng.wah_lp_l = eng.wah_bp_l = eng.wah_lp_r = eng.wah_bp_r = 0.0f;
    eng.ph_fb_l = eng.ph_fb_r = eng.rev_hp_l = eng.rev_hp_r = eng.out_dc_l = eng.out_dc_r = 0.0f;
    for (uint32_t i = 0; i < 4u; i++) {
        eng.ph_l[i] = eng.ph_r[i] = eng.clp_l[i] = eng.clp_r[i] = 0.0f;
    }
}

void tm_pitch_bend(int16_t pb14) {
    float norm = (float)pb14 * (1.0f / 8192.0f);
    eng.bend_st = tm_clampf(norm, -1.0f, 1.0f) * (float)eng.bend_range;
}

void tm_mod_wheel(uint8_t val) { eng.mod_wheel = (float)val * (1.0f / 127.0f); }
void tm_pressure(uint8_t val)  { eng.chan_prs  = (float)val * (1.0f / 127.0f); }

void tm_poly_pressure(uint8_t note, uint8_t val) {
    float pv = (float)val * (1.0f / 127.0f);
    for (uint32_t i = 0; i < TM_VOICES; i++) {
        if (eng.v[i].active && eng.v[i].note == note) eng.v[i].prs = pv;
    }
}

void tm_set_bend_range(uint8_t st) { eng.bend_range = (st < 1u) ? 1u : (st > 12u ? 12u : st); }
void tm_set_vel_curve(uint8_t c)   { eng.vel_curve = (c <= 2u) ? c : 1u; }
void tm_set_prs_dest(uint8_t d)    { eng.prs_dest = (d <= 3u) ? d : 1u; }
void tm_get_telemetry(tm_telemetry_t *out) { if (out) *out = eng.tel; }

/* ----------------------------------------------------- SRAM hot-loop audio render --- */
typedef struct {
    uint32_t n;
    uint8_t  pickup;
    uint8_t  trem_mode;
    uint8_t  wah_on;
    uint8_t  ph_on;
    uint8_t  chr_on;
    uint8_t  rev_on;
    float    bark_n;
    float    tine_n;
    float    ham_n;
    float    bend_mult;
    float    eq_lo_g;        /* Baxandall + Rocker low shelf gain delta */
    float    eq_hi_g;        /* Baxandall + Rocker high shelf gain delta */
    float    eq_mid_g;       /* Rocker mid/presence SVF band gain */
    float    eq_mid_f;       /* Rocker mid SVF center freq coeff */
    float    wah_amt;
    float    wah_sens;
    float    wah_q;
    float    wah_prs;
    float    ph_mix;
    float    ph_inc;
    float    trem_depth;
    float    trem_inc;
    float    amp_drive;
    float    chr_wet;
    float    chr_depth;
    float    chr_inc;
    float    rev_wet;
    float    rev_fb;
    float    rev_dmp;
    float    out_gain;
    float    bark_acc;
    float    pan_end;
    float    scope_out[48];
} tm_blk_t;

static PLAT_RAM_CODE void tm_dsp_loop(int32_t *lr, tm_blk_t *blk) {
    uint32_t n = blk->n;
    uint32_t rng = eng.rng;
    uint8_t  pickup    = blk->pickup;
    uint8_t  trem_mode = blk->trem_mode;
    float    bark_n    = blk->bark_n;
    float    tine_n    = blk->tine_n;
    float    ham_n     = blk->ham_n;
    float    bend_mult = blk->bend_mult;
    float    eq_lo_g   = blk->eq_lo_g;
    float    eq_hi_g   = blk->eq_hi_g;
    float    eq_mid_g  = blk->eq_mid_g;
    float    eq_mid_f  = blk->eq_mid_f;
    float    wah_amt   = blk->wah_amt;
    float    wah_sens  = blk->wah_sens;
    float    wah_q     = blk->wah_q;
    float    wah_prs   = blk->wah_prs;
    float    ph_mix    = blk->ph_mix;
    float    ph_inc    = blk->ph_inc;
    float    trem_depth= blk->trem_depth;
    float    trem_inc  = blk->trem_inc;
    float    amp_drive = blk->amp_drive;
    float    chr_wet   = blk->chr_wet;
    float    chr_depth = blk->chr_depth;
    float    chr_inc   = blk->chr_inc;
    float    rev_wet   = blk->rev_wet;
    float    rev_fb    = blk->rev_fb;
    float    rev_dmp   = blk->rev_dmp;
    float    out_gain  = blk->out_gain;

    float bark_acc = 0.0f;
    float pan_last = 0.0f;
    uint32_t scope_idx = 0u;
    uint32_t scope_dec = 0u;

    for (uint32_t i = 0; i < n; i++) {
        float mix_l = 0.0f;
        float mix_r = 0.0f;

        for (uint32_t vi = 0; vi < TM_VOICES; vi++) {
            tm_voice_t *vc = &eng.v[vi];
            if (!vc->active) continue;

            float sig = 0.0f;

            if (vc->model == TM_MOD_CLAV || vc->model == TM_MOD_CP80) {
                /* ===== PHYSICAL DUAL-PICKUP WAVEGUIDE STRING (CLAVINET D6 & CP-80) ===== */
                float *buf = pool.wg[vi];
                uint32_t widx = vc->wg_widx;

                /* 1. Read circulating string wave at exact fractional period */
                float s_del = tm_wg_read(buf, widx, vc->wg_delay);

                /* 2. 1-zero FIR loop damping (exact constant group delay = wg_fir_a!) */
                float lp = (1.0f - vc->wg_fir_a) * s_del + vc->wg_fir_a * vc->wg_lp_prev;
                vc->wg_lp_prev = s_del;

                /* 3. 1st-order string stiffness/dispersion allpass */
                float c_ap = vc->wg_stiff;
                float ap_y = c_ap * (lp - vc->wg_ap_y) + vc->wg_ap_x;
                vc->wg_ap_x = lp;
                vc->wg_ap_y = ap_y;

                /* 4. Tiny DC leak + loop loss -> write back into waveguide */
                vc->wg_dc += (ap_y - vc->wg_dc) * 0.0008f;
                float s_next = (ap_y - vc->wg_dc) * vc->wg_rho;
                buf[widx] = s_next;

                /* 5. AUTHENTIC HOHNER D6 DUAL-PICKUP STANDING-WAVE COMB READOUT!
                 *    y_p(n) = s(n) - s(n - p*L) => exact |2*sin(pi*k*p)| harmonic comb! */
                float tap_a = s_next - tm_wg_read(buf, widx, vc->wg_tap_a);
                float tap_b = s_next - tm_wg_read(buf, widx, vc->wg_tap_b);

                if (vc->model == TM_MOD_CLAV) {
                    if (pickup == TM_PK_AB_OUT) {
                        /* Iconic Hohner D6 CA / CB Out-of-Phase Hollow Funk Quack! */
                        sig = (tap_a - 0.88f * tap_b) * 0.78f;
                    } else if (pickup == TM_PK_AB_IN) {
                        /* Fat Woody D6 DA / DB In-Phase Punch! */
                        sig = (tap_a + tap_b) * 0.44f;
                    } else if (pickup == TM_PK_A_BRG) {
                        /* Bridge Pickup A: razor-bright near-tangent snap */
                        sig = tap_a * 0.72f;
                    } else {
                        /* Neck Pickup B: warm woody acoustic clav */
                        sig = tap_b * 0.64f;
                    }

                    /* Single-coil magnetic pickup asymmetry (2nd-harmonic clav crunch!) */
                    float asym = 0.14f + bark_n * 0.78f;
                    float sq = sig * sig;
                    vc->wg_dc_out += (sq - vc->wg_dc_out) * 0.008f;
                    sig = sig + asym * (sq - vc->wg_dc_out) * 0.75f;
                    float ba = tm_absf(sig) * asym;
                    if (ba > bark_acc) bark_acc = ba;
                } else {
                    /* Yamaha CP-80 Piezo Bridge Pickup + Detuned Dual-String Shimmer */
                    sig = tap_a * 0.56f + tap_b * 0.34f;
                    vc->cp_ph += vc->cp_inc;
                    if (vc->cp_ph >= 1.0f) vc->cp_ph -= 1.0f;
                    vc->cp_env *= 0.99993f;
                    if (!vc->gate && !vc->held_by_sus) vc->cp_env *= 0.9972f;
                    /* Subtle piezo harmonic wire singing */
                    sig += tm_sin_unit(vc->cp_ph) * vc->cp_env * 0.16f;
                    float asym = 0.08f + bark_n * 0.35f;
                    float sq = sig * sig;
                    vc->wg_dc_out += (sq - vc->wg_dc_out) * 0.008f;
                    sig += asym * (sq - vc->wg_dc_out) * 0.45f;
                }

                /* 6. Crisp tangent-on-anvil / felt hammer attack knock */
                if (vc->atk_pos < vc->atk_len) {
                    float ph = (float)vc->atk_pos * vc->atk_inv_len;
                    vc->atk_pos++;
                    float env = (1.0f - ph) * (1.0f - ph);
                    float nr = tm_rng(&rng);
                    vc->atk_lp += (nr - vc->atk_lp) * (0.20f + ham_n * 0.55f);
                    float hp = vc->atk_lp - vc->atk_hp;
                    vc->atk_hp += hp * 0.14f;
                    sig += hp * env * vc->vel * (0.14f + 0.34f * ham_n);
                }

                /* 7. Mechanical Key-Off Clack & Yarn-Damper Release Thump! */
                if (vc->clk_pos < vc->clk_len) {
                    float ph = (float)vc->clk_pos * vc->clk_inv_len;
                    vc->clk_pos++;
                    /* Double-micro-bounce key-stop clack (key hits top felt stop + yarn damp) */
                    float env = (ph < 0.25f) ? (1.0f - ph * 3.2f)
                              : (ph < 0.55f) ? ((0.55f - ph) * 1.4f)
                              : ((1.0f - ph) * 0.45f);
                    if (env < 0.0f) env = 0.0f;
                    float nr = tm_rng(&rng);
                    vc->clk_lp += (nr - vc->clk_lp) * 0.38f;
                    float bp = vc->clk_lp - vc->clk_hp;
                    vc->clk_hp += bp * 0.07f;
                    sig += bp * env * vc->clk_gain;
                }

                vc->wg_widx = (widx + 1u) & TM_WG_MASK;
            } else {
                /* ===== ELECTRO-MAGNETIC TINE (RHODES I/II) & ELECTROSTATIC REED (WURLI 200A) ===== */
                float inc = vc->inc0 * bend_mult;
                vc->ph0 += inc;
                if (vc->ph0 >= 1.0f) vc->ph0 -= 1.0f;

                /* Advance body, bark, and bell-tine envelopes */
                float d_body = (!vc->gate && !vc->held_by_sus) ? vc->rel_mult : vc->dec_body;
                vc->env_body *= d_body;
                vc->env_bark *= (!vc->gate && !vc->held_by_sus) ? vc->rel_mult : vc->dec_bark;
                vc->env_tine *= (!vc->gate && !vc->held_by_sus) ? vc->rel_mult : vc->dec_tine;

                float s1 = tm_sin_unit(vc->ph0);
                float s2 = tm_sin_unit(vc->ph0 * 2.0f);
                float s3 = tm_sin_unit(vc->ph0 * 3.0f);

                /* Cantilevered metallic bell-tine / steel-reed modal pair */
                float nu0 = vc->bc0 * vc->bu0 - vc->bs0 * vc->bv0;
                float nv0 = vc->bs0 * vc->bu0 + vc->bc0 * vc->bv0;
                vc->bu0 = nu0; vc->bv0 = nv0;

                float nu1 = vc->bc1 * vc->bu1 - vc->bs1 * vc->bv1;
                float nv1 = vc->bs1 * vc->bu1 + vc->bc1 * vc->bv1;
                vc->bu1 = nu1; vc->bv1 = nv1;

                float bell = (nv0 * 0.72f + nv1 * 0.35f) * (0.35f + 0.65f * vc->env_tine);

                if (vc->model == TM_MOD_WURLI) {
                    /* WURLITZER 200A: Electrostatic inverse-gap reed law V ~ x + a*x^2 + a^2*x^3 */
                    float reed = s1 * 0.80f + s2 * (0.14f + 0.16f * tine_n) + s3 * (0.10f + 0.14f * bark_n);
                    float x = reed * vc->env_body;
                    float k_cap = (0.18f + bark_n * 0.72f) * vc->env_bark;
                    float nl = x * (1.0f + k_cap * x + k_cap * k_cap * x * x * 1.45f);
                    vc->tine_dc += (nl - vc->tine_dc) * 0.008f;
                    sig = (nl - vc->tine_dc) * 0.76f + bell * 0.24f;
                    float ba = tm_absf(x) * k_cap;
                    if (ba > bark_acc) bark_acc = ba;
                } else {
                    /* FENDER RHODES MK I / MK II DYNO: Asymmetric single-pole magnetic pickup bark */
                    float tb2 = (vc->model == TM_MOD_RHODES2) ? 0.18f : 0.11f;
                    float tb3 = (vc->model == TM_MOD_RHODES2) ? 0.09f : 0.05f;
                    float x = (s1 * 0.86f + s2 * tb2 + s3 * tb3) * vc->env_body;

                    /* Velocity-driven asymmetric pickup bark: pure warm sine when soft,
                     * rich growling even/odd magnetic bark when dug into hard! */
                    float beta = (0.12f + bark_n * 0.92f) * vc->env_bark;
                    if (vc->model == TM_MOD_RHODES2) beta *= 0.82f;
                    float x2 = x * x;
                    float nl = x + beta * x2 + (beta * beta * 0.55f) * x2 * x;
                    vc->tine_dc += (nl - vc->tine_dc) * 0.008f;
                    float bell_g = (vc->model == TM_MOD_RHODES2) ? 0.42f : 0.28f;
                    sig = (nl - vc->tine_dc) * 0.78f + bell * bell_g;
                    float ba = tm_absf(x) * beta;
                    if (ba > bark_acc) bark_acc = ba;
                }

                /* Neoprene / felt hammer strike thump */
                if (vc->atk_pos < vc->atk_len) {
                    float ph = (float)vc->atk_pos * vc->atk_inv_len;
                    vc->atk_pos++;
                    float env = (1.0f - ph) * (1.0f - ph);
                    float nr = tm_rng(&rng);
                    vc->atk_lp += (nr - vc->atk_lp) * (0.09f + ham_n * 0.34f);
                    float hp = vc->atk_lp - vc->atk_hp;
                    vc->atk_hp += hp * 0.05f;
                    sig += hp * env * vc->vel * (0.08f + 0.22f * ham_n);
                }

                /* Soft felt key-off damper thump */
                if (vc->clk_pos < vc->clk_len) {
                    float ph = (float)vc->clk_pos * vc->clk_inv_len;
                    vc->clk_pos++;
                    float env = (1.0f - ph) * (1.0f - ph);
                    float nr = tm_rng(&rng);
                    vc->clk_lp += (nr - vc->clk_lp) * 0.14f;
                    float hp = vc->clk_lp - vc->clk_hp;
                    vc->clk_hp += hp * 0.03f;
                    sig += hp * env * vc->clk_gain;
                }
            }

            mix_l += sig * vc->pan_l;
            mix_r += sig * vc->pan_r;
        }

        /* ===== 1. AUTHENTIC D6 ROCKER EQ + BAXANDALL BASS / TREBLE ===== */
        eng.eq_lo_l += (mix_l - eng.eq_lo_l) * 0.032f; /* ~230 Hz low shelf */
        eng.eq_lo_r += (mix_r - eng.eq_lo_r) * 0.032f;
        eng.eq_hi_l += (mix_l - eng.eq_hi_l) * 0.36f;  /* ~2.6 kHz high shelf */
        eng.eq_hi_r += (mix_r - eng.eq_hi_r) * 0.36f;
        float hi_l = mix_l - eng.eq_hi_l;
        float hi_r = mix_r - eng.eq_hi_r;

        /* Mid presence SVF band (Clavinet BRILL/TREB/MED bite or Dyno scoop!) */
        float mhp_l = mix_l - eng.eq_mid_lp_l - 1.15f * eng.eq_mid_bp_l;
        eng.eq_mid_bp_l += eq_mid_f * mhp_l;
        eng.eq_mid_lp_l += eq_mid_f * eng.eq_mid_bp_l;

        float mhp_r = mix_r - eng.eq_mid_lp_r - 1.15f * eng.eq_mid_bp_r;
        eng.eq_mid_bp_r += eq_mid_f * mhp_r;
        eng.eq_mid_lp_r += eq_mid_f * eng.eq_mid_bp_r;

        mix_l = mix_l + eng.eq_lo_l * eq_lo_g + hi_l * eq_hi_g + eng.eq_mid_bp_l * eq_mid_g;
        mix_r = mix_r + eng.eq_lo_r * eq_lo_g + hi_r * eq_hi_g + eng.eq_mid_bp_r * eq_mid_g;

        /* ===== 2. MU-TRON III ENVELOPE AUTO-WAH ===== */
        if (blk->wah_on) {
            float det = (tm_absf(mix_l) + tm_absf(mix_r)) * wah_sens;
            if (det > 1.2f) det = 1.2f;
            float rate = (det > eng.wah_env) ? 0.018f : 0.00055f;
            eng.wah_env += (det - eng.wah_env) * rate;

            float sw = tm_clampf(eng.wah_env + wah_prs, 0.0f, 1.0f);
            float wf = 0.042f + sw * sw * 0.44f; /* ~290 Hz .. 3400 Hz safe SVF range */

            float wh_l = mix_l - eng.wah_lp_l - wah_q * eng.wah_bp_l;
            eng.wah_bp_l += wf * wh_l;
            eng.wah_lp_l += wf * eng.wah_bp_l;

            float wh_r = mix_r - eng.wah_lp_r - wah_q * eng.wah_bp_r;
            eng.wah_bp_r += wf * wh_r;
            eng.wah_lp_r += wf * eng.wah_bp_r;

            float wl = eng.wah_bp_l * 1.15f + eng.wah_lp_l * 0.35f;
            float wr = eng.wah_bp_r * 1.15f + eng.wah_lp_r * 0.35f;
            mix_l = mix_l * (1.0f - wah_amt * 0.85f) + wl * wah_amt;
            mix_r = mix_r * (1.0f - wah_amt * 0.85f) + wr * wah_amt;
        } else {
            eng.wah_env *= 0.995f;
        }

        /* ===== 3. 4-STAGE OPTICAL PHASER (PHASE 90 / SMALL STONE STYLE) ===== */
        if (blk->ph_on) {
            float lfo = 0.5f + 0.5f * tm_sin_unit(eng.ph_lfo);
            eng.ph_lfo += ph_inc;
            if (eng.ph_lfo >= 1.0f) eng.ph_lfo -= 1.0f;
            /* Allpass coefficient a in [0.22 .. 0.86] -> lush warm optical notch sweep */
            float a = 0.22f + lfo * lfo * 0.64f;

            float xl = mix_l + eng.ph_fb_l * 0.38f;
            float xr = mix_r + eng.ph_fb_r * 0.38f;
            for (uint32_t s = 0; s < 4u; s++) {
                float yl = -a * xl + eng.ph_l[s];
                eng.ph_l[s] = xl + a * yl;
                xl = yl;

                float yr = -a * xr + eng.ph_r[s];
                eng.ph_r[s] = xr + a * yr;
                xr = yr;
            }
            eng.ph_fb_l = tm_softclip(xl);
            eng.ph_fb_r = tm_softclip(xr);
            mix_l = mix_l * (1.0f - ph_mix * 0.45f) + xl * ph_mix;
            mix_r = mix_r * (1.0f - ph_mix * 0.45f) + xr * ph_mix;
        }

        /* ===== 4. WARM VINTAGE TUBE / TRANSISTOR AMP DRIVE ===== */
        if (amp_drive > 0.01f) {
            float g = 1.0f + amp_drive * 2.5f;
            float inv_g = 1.0f - amp_drive * 0.42f;
            mix_l = tm_softclip(mix_l * g) * inv_g;
            mix_r = tm_softclip(mix_r * g) * inv_g;
        }

        /* ===== 5. SUITCASE STEREO AUTO-PAN / WURLI OPTICAL VIBRATO ===== */
        if (trem_mode != TM_TR_OFF && trem_depth > 0.002f) {
            float s = tm_sin_unit(eng.trem_ph);
            eng.trem_ph += trem_inc;
            if (eng.trem_ph >= 1.0f) eng.trem_ph -= 1.0f;

            if (trem_mode == TM_TR_WURLI) {
                /* Classic mono Wurlitzer 200A optical tremolo */
                float g = 1.0f - trem_depth * (0.5f + 0.5f * s);
                mix_l *= g;
                mix_r *= g;
                pan_last = 0.0f;
            } else {
                /* Authentic Fender Rhodes Suitcase Stereo Auto-Pan! */
                float p = s * trem_depth;
                mix_l *= (1.0f - 0.5f * (trem_depth + p));
                mix_r *= (1.0f - 0.5f * (trem_depth - p));
                pan_last = p;
            }
        }

        /* ===== 6. VINTAGE CE-1 / DYNO STEREO CHORUS ===== */
        if (blk->chr_on) {
            uint32_t widx = eng.chr_idx;
            pool.chr_l[widx] = mix_l;
            pool.chr_r[widx] = mix_r;

            float dl = 240.0f + chr_depth * tm_sin_unit(eng.chr_ph);
            float dr = 275.0f + chr_depth * tm_sin_unit(eng.chr_ph + 0.35f);
            eng.chr_ph += chr_inc;
            if (eng.chr_ph >= 1.0f) eng.chr_ph -= 1.0f;

            uint32_t il = (uint32_t)dl; float fl = dl - (float)il;
            uint32_t rl0 = (widx - il) & TM_CHR_MASK; uint32_t rl1 = (rl0 - 1u) & TM_CHR_MASK;
            float cl = pool.chr_l[rl0] + fl * (pool.chr_l[rl1] - pool.chr_l[rl0]);

            uint32_t ir = (uint32_t)dr; float fr = dr - (float)ir;
            uint32_t rr0 = (widx - ir) & TM_CHR_MASK; uint32_t rr1 = (rr0 - 1u) & TM_CHR_MASK;
            float cr = pool.chr_r[rr0] + fr * (pool.chr_r[rr1] - pool.chr_r[rr0]);

            mix_l = mix_l * (1.0f - chr_wet * 0.38f) + cl * chr_wet;
            mix_r = mix_r * (1.0f - chr_wet * 0.38f) + cr * chr_wet;
            eng.chr_idx = (widx + 1u) & TM_CHR_MASK;
        }

        /* ===== 7. UNITY-GAIN SCHROEDER SPRING / ROOM / HALL REVERB ===== */
        if (blk->rev_on) {
            float rin_l = (mix_l * 0.7f + mix_r * 0.3f) * 0.22f;
            float rin_r = (mix_r * 0.7f + mix_l * 0.3f) * 0.22f;
            float acc_l = 0.0f, acc_r = 0.0f;
            uint32_t idx;
            float y, t, v;
            float r_lp = 1.0f - rev_dmp;

            idx = eng.ci_l[0]; y = pool.cl0[idx];
            eng.clp_l[0] += (y - eng.clp_l[0]) * r_lp;
            pool.cl0[idx] = rin_l + eng.clp_l[0] * rev_fb;
            if (++idx >= TM_C0) idx = 0u; eng.ci_l[0] = idx; acc_l += y;

            idx = eng.ci_l[1]; y = pool.cl1[idx];
            eng.clp_l[1] += (y - eng.clp_l[1]) * r_lp;
            pool.cl1[idx] = rin_l + eng.clp_l[1] * rev_fb;
            if (++idx >= TM_C1) idx = 0u; eng.ci_l[1] = idx; acc_l += y;

            idx = eng.ci_l[2]; y = pool.cl2[idx];
            eng.clp_l[2] += (y - eng.clp_l[2]) * r_lp;
            pool.cl2[idx] = rin_l + eng.clp_l[2] * rev_fb;
            if (++idx >= TM_C2) idx = 0u; eng.ci_l[2] = idx; acc_l += y;

            idx = eng.ci_l[3]; y = pool.cl3[idx];
            eng.clp_l[3] += (y - eng.clp_l[3]) * r_lp;
            pool.cl3[idx] = rin_l + eng.clp_l[3] * rev_fb;
            if (++idx >= TM_C3) idx = 0u; eng.ci_l[3] = idx; acc_l += y;

            idx = eng.ci_r[0]; y = pool.cr0[idx];
            eng.clp_r[0] += (y - eng.clp_r[0]) * r_lp;
            pool.cr0[idx] = rin_r + eng.clp_r[0] * rev_fb;
            if (++idx >= TM_C0 + TM_SP) idx = 0u; eng.ci_r[0] = idx; acc_r += y;

            idx = eng.ci_r[1]; y = pool.cr1[idx];
            eng.clp_r[1] += (y - eng.clp_r[1]) * r_lp;
            pool.cr1[idx] = rin_r + eng.clp_r[1] * rev_fb;
            if (++idx >= TM_C1 + TM_SP) idx = 0u; eng.ci_r[1] = idx; acc_r += y;

            idx = eng.ci_r[2]; y = pool.cr2[idx];
            eng.clp_r[2] += (y - eng.clp_r[2]) * r_lp;
            pool.cr2[idx] = rin_r + eng.clp_r[2] * rev_fb;
            if (++idx >= TM_C2 + TM_SP) idx = 0u; eng.ci_r[2] = idx; acc_r += y;

            idx = eng.ci_r[3]; y = pool.cr3[idx];
            eng.clp_r[3] += (y - eng.clp_r[3]) * r_lp;
            pool.cr3[idx] = rin_r + eng.clp_r[3] * rev_fb;
            if (++idx >= TM_C3 + TM_SP) idx = 0u; eng.ci_r[3] = idx; acc_r += y;

            /* Exact unity-gain Schroeder allpasses: v = x + 0.5*t; buf = v; x = t - 0.5*v; */
            idx = eng.ai_l[0]; t = pool.al0[idx];
            v = acc_l + 0.5f * t; pool.al0[idx] = v; acc_l = t - 0.5f * v;
            if (++idx >= TM_A0) idx = 0u; eng.ai_l[0] = idx;

            idx = eng.ai_l[1]; t = pool.al1[idx];
            v = acc_l + 0.5f * t; pool.al1[idx] = v; acc_l = t - 0.5f * v;
            if (++idx >= TM_A1) idx = 0u; eng.ai_l[1] = idx;

            idx = eng.ai_r[0]; t = pool.ar0[idx];
            v = acc_r + 0.5f * t; pool.ar0[idx] = v; acc_r = t - 0.5f * v;
            if (++idx >= TM_A0 + TM_SP) idx = 0u; eng.ai_r[0] = idx;

            idx = eng.ai_r[1]; t = pool.ar1[idx];
            v = acc_r + 0.5f * t; pool.ar1[idx] = v; acc_r = t - 0.5f * v;
            if (++idx >= TM_A1 + TM_SP) idx = 0u; eng.ai_r[1] = idx;

            eng.rev_hp_l += (acc_l - eng.rev_hp_l) * 0.005f;
            eng.rev_hp_r += (acc_r - eng.rev_hp_r) * 0.005f;

            mix_l += (acc_l - eng.rev_hp_l) * rev_wet;
            mix_r += (acc_r - eng.rev_hp_r) * rev_wet;
        }

        /* ===== 8. OUTPUT DC BLOCKER & STUDIO HEADROOM 24-BIT PCM ===== */
        eng.out_dc_l += (mix_l - eng.out_dc_l) * 0.0012f;
        eng.out_dc_r += (mix_r - eng.out_dc_r) * 0.0012f;
        float ol  = tm_softclip((mix_l - eng.out_dc_l) * 0.72f);
        float or_ = tm_softclip((mix_r - eng.out_dc_r) * 0.72f);

        /* Capture 48-point live waveform trace for UI scope */
        if (scope_idx < 48u && scope_dec == 0u) {
            blk->scope_out[scope_idx++] = (ol + or_) * 0.5f;
        }
        scope_dec = (scope_dec + 1u) & 3u;

        lr[i * 2u + 0u] = (int32_t)(ol  * out_gain);
        lr[i * 2u + 1u] = (int32_t)(or_ * out_gain);
    }

    eng.rng = rng;
    blk->bark_acc = bark_acc;
    blk->pan_end  = pan_last;
}

void tm_render(int32_t *lr, uint32_t n, uint32_t master_q12) {
    const tm_preset_t *p = &eng.p;
    tm_blk_t blk;
    float bend_mult = tm_semi_ratio(eng.bend_st);

    uint8_t vmask = 0u;
    uint8_t vcnt  = 0u;
    float max_prs = eng.chan_prs;

    for (uint32_t vi = 0; vi < TM_VOICES; vi++) {
        tm_voice_t *vc = &eng.v[vi];
        if (!vc->active) continue;
        if (vc->prs > max_prs) max_prs = vc->prs;
        tm_setup_voice_physics(vc, bend_mult);
        vmask |= (uint8_t)(1u << vi);
        vcnt++;
    }

    /* Rocker Switch EQ + Baxandall Bass/Treble */
    float bass_b = ((float)p->bass_eq - 64.0f) * (0.65f / 64.0f);
    float treb_b = ((float)p->treb_eq - 64.0f) * (0.75f / 64.0f);
    float rk_lo = 0.0f, rk_hi = 0.0f, rk_mid = 0.0f, rk_mf = 0.20f;

    switch (p->rocker) {
    case TM_RK_BRILL: /* D6 BRILLIANT: snappy upper-mid presence + crisp top */
        rk_lo = -0.14f; rk_mid = +0.52f; rk_mf = 0.28f; rk_hi = +0.34f; break;
    case TM_RK_TREB:  /* D6 TREBLE: cutting nasal mid-high funk */
        rk_lo = -0.10f; rk_mid = +0.44f; rk_mf = 0.22f; rk_hi = +0.18f; break;
    case TM_RK_MED:   /* D6 MEDIUM: woody punchy midrange */
        rk_lo = +0.12f; rk_mid = +0.36f; rk_mf = 0.13f; rk_hi = -0.08f; break;
    case TM_RK_SOFT:  /* D6 SOFT: mellow warm rolled-off top */
        rk_lo = +0.20f; rk_mid = -0.12f; rk_mf = 0.18f; rk_hi = -0.42f; break;
    case TM_RK_DYNO:  /* DYNO-MY-PIANO: sweet mid-scoop + crystalline bell sheen */
        rk_lo = +0.22f; rk_mid = -0.34f; rk_mf = 0.14f; rk_hi = +0.48f; break;
    default:          /* FLAT: pure uncolored studio DI */
        break;
    }

    float bark_n = (float)p->bark * (1.0f / 127.0f);
    if (eng.prs_dest == 2u) bark_n = tm_clampf(bark_n + max_prs * 0.45f, 0.0f, 1.0f);

    blk.n          = n;
    blk.pickup     = p->pickup;
    blk.trem_mode  = p->trem_mode;
    blk.bark_n     = bark_n;
    blk.tine_n     = (float)p->tine * (1.0f / 127.0f);
    blk.ham_n      = (float)p->hammer * (1.0f / 127.0f);
    blk.bend_mult  = bend_mult;
    blk.eq_lo_g    = tm_clampf(bass_b + rk_lo, -0.75f, 0.95f);
    blk.eq_hi_g    = tm_clampf(treb_b + rk_hi, -0.75f, 1.05f);
    blk.eq_mid_g   = rk_mid;
    blk.eq_mid_f   = rk_mf;

    /* Mu-Tron III Envelope Auto-Wah */
    float w_amt    = (float)p->wah_amt * (1.0f / 127.0f);
    blk.wah_on     = (w_amt > 0.008f) ? 1u : 0u;
    blk.wah_amt    = w_amt;
    blk.wah_sens   = 0.8f + ((float)p->wah_sens * (3.2f / 127.0f));
    blk.wah_q      = 0.85f - ((float)p->wah_reso * (0.58f / 127.0f)); /* safe Q >= 0.27 */
    blk.wah_prs    = (eng.prs_dest == 1u ? max_prs * 0.55f : 0.0f) + eng.mod_wheel * 0.65f;

    /* 4-Stage Optical Phaser */
    float ph_m     = (float)p->phaser_mix * (0.72f / 127.0f);
    blk.ph_on      = (ph_m > 0.008f) ? 1u : 0u;
    blk.ph_mix     = ph_m;
    float ph_hz    = 0.14f + ((float)p->phaser_rate * (3.4f / 127.0f));
    blk.ph_inc     = ph_hz * TM_INV_SR;

    /* Suitcase Stereo Auto-Pan / Wurlitzer Optical Tremolo */
    float t_dep    = (float)p->trem_depth * (0.85f / 127.0f);
    if (eng.prs_dest == 3u) t_dep = tm_clampf(t_dep + max_prs * 0.45f, 0.0f, 0.92f);
    if (p->trem_mode == TM_TR_DEEP) t_dep = tm_clampf(t_dep * 1.15f, 0.0f, 0.95f);
    blk.trem_depth = t_dep;
    float t_hz     = 0.8f + ((float)p->trem_rate * (8.2f / 127.0f));
    blk.trem_inc   = t_hz * TM_INV_SR;

    blk.amp_drive  = (float)p->amp_drive * (1.0f / 127.0f);

    /* Chorus */
    blk.chr_wet    = (p->chr_mode == TM_CHR_OFF || p->chr_mix == 0u) ? 0.0f
                   : ((float)p->chr_mix * (0.48f / 127.0f));
    blk.chr_on     = (blk.chr_wet > 0.005f) ? 1u : 0u;
    float c_hz     = (p->chr_mode == TM_CHR_CE1) ? 0.55f : (p->chr_mode == TM_CHR_DYNO) ? 0.35f : 1.05f;
    blk.chr_depth  = (p->chr_mode == TM_CHR_CE1) ? 115.0f : (p->chr_mode == TM_CHR_DYNO) ? 55.0f : 185.0f;
    blk.chr_inc    = c_hz * TM_INV_SR;

    /* Unity-Gain Schroeder Reverb */
    blk.rev_wet    = (p->rev_mode == TM_REV_OFF || p->rev_mix == 0u) ? 0.0f
                   : ((float)p->rev_mix * (0.40f / 127.0f));
    blk.rev_on     = (blk.rev_wet > 0.005f) ? 1u : 0u;
    float r_sz     = (float)p->rev_size * (1.0f / 127.0f);
    blk.rev_fb     = (p->rev_mode == TM_REV_SPRING) ? (0.46f + r_sz * 0.22f)
                   : (p->rev_mode == TM_REV_ROOM)   ? (0.44f + r_sz * 0.22f)
                   :                                  (0.55f + r_sz * 0.23f); /* strictly <= 0.78 */
    blk.rev_dmp    = (p->rev_mode == TM_REV_SPRING) ? 0.24f : 0.36f;

    float patch_vol = 0.42f + ((float)p->volume * (0.85f / 127.0f));
    blk.out_gain    = patch_vol * ((float)master_q12 * (1.0f / 4096.0f)) * 8200000.0f;

    PLAT_FAR(tm_dsp_loop)(lr, &blk);

    /* Retire silent voices cleanly */
    for (uint32_t vi = 0; vi < TM_VOICES; vi++) {
        tm_voice_t *vc = &eng.v[vi];
        if (!vc->active) continue;
        float en;
        if (vc->model == TM_MOD_CLAV || vc->model == TM_MOD_CP80) {
            /* Check 8 samples across string loop for energy */
            float m = 0.0f;
            const float *buf = pool.wg[vi];
            for (uint32_t k = 0; k < 8u; k++) {
                float a = tm_absf(buf[(vc->wg_widx - k * 19u) & TM_WG_MASK]);
                if (a > m) m = a;
            }
            en = m;
            if (!vc->gate && !vc->held_by_sus && en < 0.00025f && vc->clk_pos >= vc->clk_len) {
                vc->active = 0u;
            }
        } else {
            en = vc->env_body + tm_absf(vc->bu0) + tm_absf(vc->bv0);
            if (!vc->gate && !vc->held_by_sus && en < 0.00025f && vc->clk_pos >= vc->clk_len) {
                vc->active = 0u;
            }
        }
        vc->energy = en;
    }

    /* Update UI telemetry */
    for (uint32_t k = 0; k < 48u; k++) eng.tel.scope[k] = blk.scope_out[k];
    float bm = tm_clampf(blk.bark_acc * 1.4f, 0.0f, 1.0f);
    eng.tel.bark_meter  = (bm > eng.tel.bark_meter) ? bm : (eng.tel.bark_meter * 0.85f);
    eng.tel.wah_env     = tm_clampf(eng.wah_env, 0.0f, 1.0f);
    eng.tel.pan_pos     = blk.pan_end;
    eng.tel.clack_flash *= 0.78f;
    eng.tel.voice_mask   = vmask;
    eng.tel.active_count = vcnt;
}
