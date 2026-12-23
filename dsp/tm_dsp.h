/* SPDX-License-Identifier: MPL-2.0 */
/* TineMaestro DSP header — Clavinet D6 Waveguide, Rhodes Mk I/II, Wurlitzer 200A & CP-80. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define TM_SR           44100.0f
#define TM_INV_SR       (1.0f / 44100.0f)
#define TM_VOICES       6u
#define TM_NMODELS      5u
#define TM_NPICKUPS     4u
#define TM_NROCKERS     6u
#define TM_NTREM        4u
#define TM_NCHR         4u
#define TM_NREV         4u
#define TM_NFACTORY     56u
#define TM_NUSER        64u

/* Five Authentic Electromechanical Models */
enum {
    TM_MOD_CLAV = 0,     /* Hohner Clavinet D6 (Dual-Pickup Waveguide String + Tangent + Clack) */
    TM_MOD_RHODES1,      /* Fender Rhodes Mk I Suitcase 73 (Asymmetric Magnetic Tine + Tonebar) */
    TM_MOD_RHODES2,      /* Rhodes Mk II / Dyno-My-Piano (Neoprene Hammer + Crystal Bell Tine) */
    TM_MOD_WURLI,        /* Wurlitzer 200A (Electrostatic Steel Reed + Optical Vibrato) */
    TM_MOD_CP80          /* Yamaha CP-80 Electric Grand (Dual-String Piezo Waveguide) */
};

/* Clavinet D6 Dual-Pickup Switch / Tine Pickup Geometry */
enum {
    TM_PK_AB_OUT = 0,    /* A-B Out-of-Phase (Iconic Hohner D6 CA/CB hollow funk comb quack!) */
    TM_PK_AB_IN,         /* A+B In-Phase (Fat woody D6 DA/DB punch) */
    TM_PK_A_BRG,         /* Bridge Pickup A (Razor sharp near-tangent snap) */
    TM_PK_B_NECK         /* Neck Pickup B (Warm round acoustic body) */
};

/* Clavinet D6 Rocker EQ Switches + Studio Tine Preamp Curves */
enum {
    TM_RK_BRILL = 0,     /* BRILLIANT: crisp D6 upper-presence funk bite */
    TM_RK_TREB,          /* TREBLE: cutting mid-high focus */
    TM_RK_MED,           /* MEDIUM: woody punchy midrange */
    TM_RK_SOFT,          /* SOFT: warm mellow rolled-off top */
    TM_RK_DYNO,          /* DYNO: classic mid-scoop + crystalline bell sheen */
    TM_RK_FLAT           /* FLAT: pure uncolored studio DI */
};

/* Tremolo / Suitcase Auto-Pan Modes */
enum {
    TM_TR_OFF = 0,
    TM_TR_SUITCASE,      /* Bipolar Stereo Suitcase 73 Auto-Pan */
    TM_TR_WURLI,         /* Mono Optical Wurlitzer 200A Vibrato */
    TM_TR_DEEP           /* Wide Vintage Stereo Tremolo */
};

/* Chorus Modes */
enum {
    TM_CHR_OFF = 0,
    TM_CHR_CE1,          /* Warm vintage analog CE-1 chorus */
    TM_CHR_DYNO,         /* Subtle Dyno studio widen */
    TM_CHR_WIDE          /* Rich ensemble stereo */
};

/* Reverb Modes */
enum {
    TM_REV_OFF = 0,
    TM_REV_SPRING,       /* Twin-amp vintage spring */
    TM_REV_ROOM,         /* Intimate studio wood room */
    TM_REV_HALL          /* Warm concert hall */
};

typedef struct {
    char     name[16];
    uint8_t  cat;        /* 0=CLAV, 1=RHODES, 2=WURLI, 3=GRAND */
    uint8_t  model;      /* 0..4 TM_MOD_* */
    uint8_t  pickup;     /* 0..3 TM_PK_* (D6 A-B / A+B / A / B) */
    uint8_t  rocker;     /* 0..5 TM_RK_* (D6 BRILL/TREB/MED/SOFT/DYNO/FLAT) */
    uint8_t  bark;       /* 0..127 pickup asymmetry / amp grit / tangent snap */
    uint8_t  tine;       /* 0..127 Clav: upper brilliance / Rhodes: bell chime / Wurli: reed bite */
    uint8_t  mute;       /* 0..127 Clav: physical yarn mute bar / Tines: damper tightness */
    uint8_t  decay;      /* 0..127 string/tine/reed sustain length */
    uint8_t  hammer;     /* 0..127 mechanical hammer/tangent thump & hardness */
    uint8_t  rel_clack;  /* 0..127 mechanical key-off clack & damper release noise */
    uint8_t  stiffness;  /* 0..127 string/tine dispersion & harmonic stretch */
    uint8_t  vel_sens;   /* 0..127 velocity dynamics */
    uint8_t  bass_eq;    /* 0..127 64=flat Baxandall bass */
    uint8_t  treb_eq;    /* 0..127 64=flat Baxandall treble */
    uint8_t  wah_amt;    /* 0..127 Mu-Tron III envelope auto-wah mix/depth */
    uint8_t  wah_sens;   /* 0..127 auto-wah envelope sensitivity */
    uint8_t  wah_reso;   /* 0..127 auto-wah filter resonance */
    uint8_t  phaser_mix; /* 0..127 4-stage optical phaser depth/mix */
    uint8_t  phaser_rate;/* 0..127 optical phaser sweep rate */
    uint8_t  trem_mode;  /* 0..3 TM_TR_* */
    uint8_t  trem_depth; /* 0..127 tremolo/pan depth */
    uint8_t  trem_rate;  /* 0..127 tremolo/pan speed */
    uint8_t  amp_drive;  /* 0..127 warm vintage combo tube/transistor drive */
    uint8_t  chr_mode;   /* 0..3 TM_CHR_* */
    uint8_t  chr_mix;    /* 0..127 chorus wet */
    uint8_t  rev_mode;   /* 0..3 TM_REV_* */
    uint8_t  rev_mix;    /* 0..127 reverb wet (restrained in presets!) */
    uint8_t  rev_size;   /* 0..127 reverb size */
    uint8_t  stereo;     /* 0..127 stereo keyboard/pickup imaging */
    uint8_t  detune;     /* 0..127 subtle vintage tuning drift / CP-80 unison */
    uint8_t  volume;     /* 0..127 patch level trim */
    uint8_t  transpose;  /* 64 = 0 st, 40..88 = -24..+24 st */
    uint8_t  rsv[4];
} tm_preset_t;

_Static_assert(sizeof(tm_preset_t) == 52u, "tm_preset_t must be 52 bytes");

/* UI Telemetry Snapshot */
typedef struct {
    float    scope[48];      /* live waveform / string vibration trace [-1..+1] */
    float    bark_meter;     /* 0..1 live bark/preamp intensity */
    float    wah_env;        /* 0..1 live Mu-Tron auto-wah sweep position */
    float    pan_pos;        /* -1..+1 live Suitcase stereo pan indicator */
    float    clack_flash;    /* 0..1 key-off clack visual flash */
    uint8_t  voice_mask;     /* bit 0..5 active voices */
    uint8_t  active_count;
} tm_telemetry_t;

void tm_init(void);
void tm_load_preset(const tm_preset_t *p);
void tm_note_on(uint8_t note, uint8_t vel);
void tm_note_off(uint8_t note);
void tm_all_notes_off(void);
void tm_panic(void);
void tm_sustain(uint8_t down);
void tm_pitch_bend(int16_t pb14);
void tm_mod_wheel(uint8_t val);
void tm_pressure(uint8_t val);
void tm_poly_pressure(uint8_t note, uint8_t val);
void tm_set_bend_range(uint8_t semitones);
void tm_set_vel_curve(uint8_t curve);
void tm_set_prs_dest(uint8_t dest);      /* 0=OFF, 1=WAH, 2=BARK, 3=TREM */

void tm_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void tm_get_telemetry(tm_telemetry_t *out);
