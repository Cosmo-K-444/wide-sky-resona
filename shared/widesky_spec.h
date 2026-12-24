/*
 * WideSky — Shared Specification & Data Model (Single Source of Truth)
 * Personal use only. No distribution.
 *
 * Strictly implements docs/DESIGN.md plus approved 23 Dec 2026 blocker decisions
 * (B1–B6, Details 1–3).
 */
#ifndef WIDESKY_SPEC_H
#define WIDESKY_SPEC_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Identity & Versioning ------------------------------------------------ */
#define WIDESKY_VERSION_STR      "0.1.0"
#define WIDESKY_SCHEMA_VERSION   3u
#define WIDESKY_MODULE_ID        "com.cosmo.widesky.reverb"
#define WIDESKY_APP_ID           "com.cosmo.widesky.app"
#define WIDESKY_BACKUP_OPEN      "WIDESKY_BACKUP_BEGIN"
#define WIDESKY_BACKUP_CLOSE     "WIDESKY_BACKUP_END"
#define WIDESKY_BACKUP_VERSION   3u  /* v3 adds global midi_learn table (imports v1 & v2) */

/* ---- Counts --------------------------------------------------------------- */
#define WIDESKY_MACHINE_COUNT    12u
#define WIDESKY_CTRL_PER_MACHINE 5u
#define WIDESKY_TOTAL_CTRLS      (WIDESKY_MACHINE_COUNT * WIDESKY_CTRL_PER_MACHINE) /* 60 */
#define WIDESKY_PRESET_COUNT     12u   /* Detail 1: 12 internal presets (supersedes 50) */
#define WIDESKY_CORE_PARAMS      7u    /* machine, decay, predelay, mix, tone, mod, state */
#define WS_CORE_STATE            6u    /* index inside ws_snapshot.core[] (NOT module param 11!) */
#define WIDESKY_MODULE_PARAMS    12u   /* Blocker 1: strict 12 module parameters */
#define WIDESKY_PRESET_VALUES    (WIDESKY_CORE_PARAMS + WIDESKY_TOTAL_CTRLS) /* 67 */
#define WIDESKY_NAME_MAX         16u

/* ---- Module Parameter Indices (0..11, strict 12) -------------------------- */
enum {
    WS_P_MACHINE   = 0,  /* 0..11 integer machine selector */
    WS_P_DECAY     = 1,  /* ms, clamped per machine (global envelope 50..50000) */
    WS_P_PREDELAY  = 2,  /* 0..1500 ms */
    WS_P_MIX       = 3,  /* 0..100 % knob travel (equal mix at 75%) */
    WS_P_TONE      = 4,  /* 0..100 % (50 balanced) */
    WS_P_MOD       = 5,  /* 0..100 % (30 default) */
    WS_P_CTRL1     = 6,  /* envelope -12..3000 */
    WS_P_CTRL2     = 7,  /* envelope 0..2000 */
    WS_P_CTRL3     = 8,  /* envelope 0..120 */
    WS_P_CTRL4     = 9,  /* envelope 0..100 */
    WS_P_CTRL5     = 10, /* envelope 0..100 */
    WS_P_STATE     = 11  /* packed 18-bit: bits0..2=reverb/freeze/inf, bit3=lim_on, bits4..10=ceil(50..100), bits11..17=knee(0..100) */
};

/* ---- Limiter Defaults & Packed Parameter 11 Helpers (Decision 1 + 2) ------ */
#define WS_LIM_DEFAULT_ON    0u
#define WS_LIM_DEFAULT_CEIL  95u
#define WS_LIM_DEFAULT_KNEE  70u
#define WS_LIM_CEIL_MIN      50u
#define WS_LIM_CEIL_MAX      100u
#define WS_LIM_KNEE_MIN      0u
#define WS_LIM_KNEE_MAX      100u
#define WS_STATE_PACKED_MAX  262143.0f /* (1<<18) - 1, exact inside float32 */

static inline uint32_t ws_pack_state_lim(uint32_t state3, uint32_t lim_on,
                                         uint32_t ceil_pct, uint32_t knee_pct)
{
    uint32_t s3 = state3 & 7u;
    if ((s3 & 1u) == 0u) s3 = 0u;          /* Item 9: Reverb OFF clears Freeze & Infinite */
    if ((s3 & 2u) && (s3 & 4u)) s3 &= ~4u; /* Freeze wins */
    uint32_t on = lim_on ? 1u : 0u;
    if (ceil_pct < WS_LIM_CEIL_MIN) ceil_pct = WS_LIM_CEIL_MIN;
    if (ceil_pct > WS_LIM_CEIL_MAX) ceil_pct = WS_LIM_CEIL_MAX;
    if (knee_pct > WS_LIM_KNEE_MAX) knee_pct = WS_LIM_KNEE_MAX;
    return s3 | (on << 3) | ((ceil_pct & 0x7Fu) << 4) | ((knee_pct & 0x7Fu) << 11);
}

static inline void ws_unpack_state_lim(uint32_t packed, uint32_t *state3,
                                       uint32_t *lim_on, uint32_t *ceil_pct, uint32_t *knee_pct)
{
    uint32_t s3 = packed & 7u;
    if ((s3 & 1u) == 0u) s3 = 0u;          /* Item 9: Reverb OFF clears Freeze & Infinite */
    if ((s3 & 2u) && (s3 & 4u)) s3 &= ~4u;
    if (state3) *state3 = s3;
    if (packed < 8u) {
        /* Legacy 0..5 caller: keep default limiter values */
        if (lim_on)   *lim_on   = WS_LIM_DEFAULT_ON;
        if (ceil_pct) *ceil_pct = WS_LIM_DEFAULT_CEIL;
        if (knee_pct) *knee_pct = WS_LIM_DEFAULT_KNEE;
        return;
    }
    uint32_t on = (packed >> 3) & 1u;
    uint32_t cl = (packed >> 4) & 0x7Fu;
    uint32_t kn = (packed >> 11) & 0x7Fu;
    if (cl < WS_LIM_CEIL_MIN) cl = WS_LIM_CEIL_MIN;
    if (cl > WS_LIM_CEIL_MAX) cl = WS_LIM_CEIL_MAX;
    if (kn > WS_LIM_KNEE_MAX) kn = WS_LIM_KNEE_MAX;
    if (lim_on)   *lim_on   = on;
    if (ceil_pct) *ceil_pct = cl;
    if (knee_pct) *knee_pct = kn;
}

/* ---- Packed State Bitfield (Blocker 1 + Detail 2) ------------------------- */
#define WS_STATE_REVERB_ON  0x1u
#define WS_STATE_FREEZE     0x2u
#define WS_STATE_INFINITE   0x4u
/* Valid mutually exclusive states: 0 (OFF/rel), 1 (ON/rel), 3 (ON/freeze), 5 (ON/inf).
 * Item 9: Reverb OFF clears both Freeze and Infinite (states 2, 4, 6, 7 normalized). */

static inline uint32_t ws_normalize_state(uint32_t raw, int *was_clamped)
{
    int c = 0;
    if (raw > 7u) { raw &= 7u; c = 1; }
    if ((raw & WS_STATE_REVERB_ON) == 0u && (raw & (WS_STATE_FREEZE | WS_STATE_INFINITE)) != 0u) {
        raw = 0u; /* Item 9: Reverb OFF clears Freeze & Infinite */
        c = 1;
    }
    if ((raw & WS_STATE_FREEZE) && (raw & WS_STATE_INFINITE)) {
        raw &= ~WS_STATE_INFINITE; /* Freeze takes precedence if corrupt state received */
        c = 1;
    }
    if (was_clamped) *was_clamped = c;
    return raw;
}

static inline uint32_t ws_toggle_freeze(uint32_t state)
{
    if (state & WS_STATE_FREEZE) return state & ~WS_STATE_FREEZE;
    if ((state & WS_STATE_REVERB_ON) == 0u) return 0u; /* Item 9 */
    return (state & ~WS_STATE_INFINITE) | WS_STATE_FREEZE;
}

static inline uint32_t ws_toggle_infinite(uint32_t state)
{
    if (state & WS_STATE_INFINITE) return state & ~WS_STATE_INFINITE;
    if ((state & WS_STATE_REVERB_ON) == 0u) return 0u; /* Item 9 */
    return (state & ~WS_STATE_FREEZE) | WS_STATE_INFINITE;
}

/* ---- Machine Indices (DESIGN.md approved pedal order) --------------------- */
enum {
    WS_M_ROOM        = 0,
    WS_M_HALL        = 1,
    WS_M_PLATE       = 2,
    WS_M_SPRING      = 3,
    WS_M_SWELL       = 4,
    WS_M_BLOOM       = 5,
    WS_M_CLOUD       = 6,
    WS_M_CHORALE     = 7,
    WS_M_SHIMMER     = 8,
    WS_M_MAGNETO     = 9,
    WS_M_NONLINEAR   = 10,
    WS_M_REFLECTIONS = 11
};

/* ---- Control Unit Kinds (for UI formatting & knob accelerator) ------------ */
enum {
    WS_UNIT_PERCENT = 0, /* 1 / 5 / 10 % */
    WS_UNIT_MS_TIME = 1, /* 10 / 50 / 100 ms (machine time controls) */
    WS_UNIT_MS_SPRD = 2, /* 1 / 5 / 10 ms (early spread) */
    WS_UNIT_CHOICE  = 3, /* 1 click = 1 step (pitch, shape, heads) */
    WS_UNIT_PREDLY  = 4, /* 10 / 50 / 100 ms */
    WS_UNIT_DECAY   = 5  /* <1s: 10/50/100 ms, >=1s: 100/500/1000 ms */
};

/* ---- Control Descriptor --------------------------------------------------- */
typedef struct ws_ctrl_spec {
    const char *name;      /* Full name, no shortening (Blocker 6 Q7) */
    const char *short_desc;
    float min_val;
    float max_val;
    float def_val;
    uint8_t unit_kind;
    uint8_t is_choice;
    uint8_t choice_count;
} ws_ctrl_spec;

typedef struct ws_machine_spec {
    const char *name;
    float decay_min_ms;
    float decay_max_ms;
    float decay_def_ms;    /* Item 1 machine default */
    float start_wet_trim;  /* DESIGN.md §11.4 starting wet trim */
    float damp_balanced;   /* DESIGN.md §11.5 starting damping at tone 50% */
    float mod_rate_hz;     /* DESIGN.md §11.6 rate Hz */
    float mod_depth_ms;    /* DESIGN.md §11.6 max depth ms at MOD 100% (unity trim) */
    uint8_t mod_fixed;     /* 1 = Reflections fixed (MOD dimmed, value kept) */
    uint8_t is_approx;     /* 1 = Spring/Plate honest approximation label */
    const char *approx_label;
    /* Item 7 revised factory preset anchors */
    float fac_decay_ms;
    float fac_predelay_ms;
    float fac_mix_pct;
    float fac_tone_pct;
    float fac_mod_pct;
    ws_ctrl_spec ctrls[WIDESKY_CTRL_PER_MACHINE];
} ws_machine_spec;

/* Shimmer pitch choices (index 0..8 <-> semitones -12,-7,-5,-3,0,+3,+5,+7,+12) */
static const int8_t kWsShimmerSemitones[9] = { -12, -7, -5, -3, 0, 3, 5, 7, 12 };
/* Nonlinear shape choices (0=Gated, 1=Reverse, 2=Swell) */
static const char *const kWsNonlinearShapes[3] = { "Gated", "Reverse", "Swell" };

/* ---- Fixed MIDI CC Numbers (DESIGN.md §11.29) ----------------------------- */
enum {
    WS_CC_MACHINE   = 20,
    WS_CC_DECAY     = 21,
    WS_CC_PREDELAY  = 22,
    WS_CC_MIX       = 23,
    WS_CC_TONE      = 24,
    WS_CC_MOD       = 25,
    WS_CC_CTRL1     = 26,
    WS_CC_CTRL2     = 27,
    WS_CC_CTRL3     = 28,
    WS_CC_CTRL4     = 29,
    WS_CC_CTRL5     = 30,
    WS_CC_FREEZE    = 31,
    WS_CC_INFINITE  = 32
};

/* ---- Guards Constants (DESIGN.md §11.14–25) ------------------------------- */
#define WS_PREDELAY_MAX_MS      1500.0f
#define WS_DEFAULT_MIX_PCT      35.0f
#define WS_DEFAULT_TONE_PCT     50.0f
#define WS_DEFAULT_MOD_PCT      30.0f
#define WS_LIMITER_CEILING      0.95f
#define WS_LIMITER_KNEE         0.70f
#define WS_WET_BOUND            2.0f
#define WS_FB_MAX_NORMAL        0.98f
#define WS_FB_HELD              1.0f
#define WS_DAMP_MIN             0.15f
#define WS_DAMP_MAX             0.90f
#define WS_SMOOTH_CONT_MS       20.0f
#define WS_SMOOTH_CHOICE_MS     8.0f
#define WS_WET_FADE_MS          50.0f
#define WS_SMOOTH_HOLD_MS       20.0f

/* ---- Helper: Clamp & Character Validation --------------------------------- */
static inline float ws_clampf(float x, float lo, float hi)
{
    if (!(x == x)) return lo; /* NaN guard -> nearest valid bound, no zeroing dry */
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static inline int ws_name_char_valid(char c)
{
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == ' ' || c == '-' || c == '_' || c == '+';
}

/* ---- Master 12-Machine Table (Exact from DESIGN.md) ----------------------- */
static const ws_machine_spec kWsMachines[WIDESKY_MACHINE_COUNT] = {
    /* 0: Room */
    {
        "Room", 200.0f, 4000.0f, 1200.0f, 1.00f, 0.55f, 0.80f, 0.40f, 0u, 0u, "",
        1200.0f, 0.0f, 30.0f, 50.0f, 30.0f,
        {
            {"Early level",      "Loudness of first wall reflections",       0.0f, 100.0f, 60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Room size",        "Spacing of reflections and wash",          0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early spread",     "Window holding early reflections",        15.0f,  60.0f, 30.0f, WS_UNIT_MS_SPRD, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Wall damping",     "Brightness of early reflections only",     0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 1: Hall */
    {
        "Hall", 500.0f, 12000.0f, 2500.0f, 1.00f, 0.65f, 0.60f, 0.80f, 0u, 0u, "",
        3500.0f, 10.0f, 35.0f, 50.0f, 50.0f,
        {
            {"Early level",      "Loudness of first wall reflections",       0.0f, 100.0f, 40.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Hall size",        "Spacing of reflections and wash",          0.0f, 100.0f, 60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early spread",     "Window holding early reflections",        30.0f, 120.0f, 85.0f, WS_UNIT_MS_SPRD, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f, 100.0f, 60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Wall damping",     "Brightness of early reflections only",     0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 2: Plate */
    {
        "Plate", 500.0f, 10000.0f, 2000.0f, 0.95f, 0.35f, 0.50f, 0.60f, 0u, 1u, "Reduced mono plate tank",
        2000.0f, 20.0f, 35.0f, 60.0f, 30.0f,
        {
            {"Plate size",            "Spacing of tank delays",              0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Diffusion amount",      "Smearing of wash",                    0.0f, 100.0f, 70.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Input bandwidth",       "Brightness entering plate tank",      0.0f, 100.0f, 60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Tank damping",          "Darkness growth inside tank",         0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Modulation depth trim", "Scales mod depth (50%=unity)",        0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 3: Spring */
    {
        "Spring", 800.0f, 10000.0f, 1800.0f, 1.00f, 0.70f, 1.20f, 0.30f, 0u, 1u, "Dispersive approximation",
        1800.0f, 10.0f, 30.0f, 50.0f, 30.0f,
        {
            {"Drip amount",    "Spring chirp strength on attack",            0.0f, 200.0f, 100.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Spring tension", "Tightness of spring response",               0.0f, 100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Spring length",  "Delay spacing inside spring model",          0.0f, 100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Input drive",    "Level pushing spring model",                 0.0f, 100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Flutter amount", "Wobble inside spring tail",                  0.0f, 100.0f,  40.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 4: Swell */
    {
        "Swell", 500.0f, 12000.0f, 4000.0f, 1.05f, 0.60f, 0.40f, 1.00f, 0u, 0u, "",
        4000.0f, 50.0f, 40.0f, 50.0f, 30.0f,
        {
            {"Swell time",        "Rise time for wet sound after note",     50.0f, 2000.0f, 400.0f, WS_UNIT_MS_TIME, 0u, 0u},
            {"Swell sensitivity", "How easily level triggers swell",         0.0f,  100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Attack shape",      "Curve of swell rise",                     0.0f,  100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Diffusion amount",  "Smearing of wash",                        0.0f,  100.0f,  70.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early level",       "Loudness of first reflections",           0.0f,  100.0f,  30.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 5: Bloom */
    {
        "Bloom", 500.0f, 12000.0f, 5000.0f, 1.05f, 0.65f, 0.35f, 1.20f, 0u, 0u, "",
        5000.0f, 50.0f, 40.0f, 50.0f, 30.0f,
        {
            {"Bloom time",       "Rise time for wet sound after note",     100.0f, 3000.0f, 600.0f, WS_UNIT_MS_TIME, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f,  100.0f,  80.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Bloom level",      "Thickness of wash body",                   0.0f,  100.0f,  60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early level",      "Loudness of first reflections",            0.0f,  100.0f,  20.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Modulation trim",  "Scales mod depth (50%=unity)",             0.0f,  100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 6: Cloud */
    {
        "Cloud", 1000.0f, 50000.0f, 8000.0f, 1.10f, 0.70f, 0.25f, 1.50f, 0u, 0u, "",
        12000.0f, 25.0f, 45.0f, 50.0f, 58.0f,
        {
            {"Swell time",       "Rise time for wet sound after note",     100.0f, 3000.0f, 800.0f, WS_UNIT_MS_TIME, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f,  100.0f,  90.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Cloud density",    "Thickness of wash body",                   0.0f,  100.0f,  70.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early level",      "Loudness of first reflections",            0.0f,  100.0f,  10.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Modulation trim",  "Scales mod depth (50%=unity)",             0.0f,  100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 7: Chorale */
    {
        "Chorale", 500.0f, 12000.0f, 4000.0f, 1.00f, 0.75f, 0.45f, 1.00f, 0u, 0u, "",
        4000.0f, 40.0f, 40.0f, 50.0f, 30.0f,
        {
            {"Vowel amount",     "Strength of vowel colouring in tail",      0.0f, 100.0f, 60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Resonance",        "Sharpness of vowel peaks",                 0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Vowel shape",      "Which vowel colour dominates tail",        0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Formant rate",     "Speed of vowel movement",                  0.0f, 100.0f, 40.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f, 100.0f, 70.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 8: Shimmer */
    {
        "Shimmer", 500.0f, 12000.0f, 5000.0f, 0.95f, 0.40f, 0.50f, 0.80f, 0u, 0u, "",
        5000.0f, 40.0f, 40.0f, 50.0f, 30.0f,
        {
            {"Pitch step",       "Musical interval of pitch shift",        -12.0f,  12.0f, 12.0f, WS_UNIT_CHOICE,  1u, 9u},
            {"Shimmer amount",   "Loudness of pitch-shifted layer",          0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Pitch feedback",   "Recirculation of shifted layer",           0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f, 100.0f, 70.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Brightness trim",  "High frequency level of shimmer layer",    0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 9: Magneto */
    {
        "Magneto", 200.0f, 1500.0f, 600.0f, 1.00f, 0.75f, 0.70f, 0.50f, 0u, 0u, "",
        600.0f, 20.0f, 35.0f, 50.0f, 30.0f,
        {
            {"Head spacing",     "Time gap between echo heads",              0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Feedback amount",  "Repeats strength",                         0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Head count",       "Number of echo heads (2-4)",               2.0f,   4.0f,  3.0f, WS_UNIT_CHOICE,  1u, 3u},
            {"Tape saturation",  "Soft grit on repeats",                     0.0f, 100.0f, 40.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Wow amount",       "Slow pitch wobble on repeats",             0.0f, 100.0f, 40.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 10: Nonlinear */
    {
        "Nonlinear", 50.0f, 2000.0f, 800.0f, 1.00f, 0.65f, 0.90f, 0.40f, 0u, 0u, "",
        800.0f, 10.0f, 35.0f, 50.0f, 30.0f,
        {
            {"Shape",            "Envelope kind: Gated/Reverse/Swell",       0.0f,    2.0f,   0.0f, WS_UNIT_CHOICE,  1u, 3u},
            {"Shape time",       "Length of envelope",                      50.0f, 2000.0f, 400.0f, WS_UNIT_MS_TIME, 0u, 0u},
            {"Diffusion amount", "Smearing of wash",                         0.0f,  100.0f,  60.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Early level",      "Loudness of first reflections",            0.0f,  100.0f,  40.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Gate threshold",   "Level where gated shape cuts tail",        0.0f,  100.0f,  50.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    },
    /* 11: Reflections */
    {
        "Reflections", 133.0f, 400.0f, 250.0f, 0.90f, 0.45f, 0.0f, 0.0f, 1u, 0u, "",
        250.0f, 0.0f, 25.0f, 50.0f, 30.0f,
        {
            {"Reflection level",  "Loudness of discrete reflections",        0.0f, 100.0f, 80.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Wall distance",     "Delay before reflections arrive",         0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Reflection spread", "Time window holding reflections",         0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Wall damping",      "Brightness of reflections",               0.0f, 100.0f, 50.0f, WS_UNIT_PERCENT, 0u, 0u},
            {"Diffusion amount",  "Smearing of reflections",                 0.0f, 100.0f, 30.0f, WS_UNIT_PERCENT, 0u, 0u},
        }
    }
};

/* Quantize/clamp Shimmer pitch to nearest allowed musical step */
static inline float ws_clamp_shimmer_pitch(float val, int *clamped)
{
    int best = 0;
    float best_dist = 1e9f;
    int exact = 0;
    if (!(val == val)) { if (clamped) *clamped = 1; return 12.0f; }
    for (int i = 0; i < 9; ++i) {
        float t = (float)kWsShimmerSemitones[i];
        float d = val - t;
        if (d < 0.0f) d = -d;
        if (d < 0.001f) { exact = 1; best = i; break; }
        if (d < best_dist) { best_dist = d; best = i; }
    }
    if (clamped) *clamped = exact ? 0 : 1;
    return (float)kWsShimmerSemitones[best];
}

static inline int ws_shimmer_index(float semitones)
{
    int best = 8;
    float bd = 1e9f;
    for (int i = 0; i < 9; ++i) {
        float d = semitones - (float)kWsShimmerSemitones[i];
        if (d < 0.0f) d = -d;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* Clamp a machine-specific control cleanly */
static inline float ws_clamp_ctrl(uint32_t machine, uint32_t slot, float val, int *clamped)
{
    if (machine >= WIDESKY_MACHINE_COUNT) machine = 0;
    if (slot >= WIDESKY_CTRL_PER_MACHINE) slot = 0;
    const ws_ctrl_spec *c = &kWsMachines[machine].ctrls[slot];
    if (machine == WS_M_SHIMMER && slot == 0u) {
        return ws_clamp_shimmer_pitch(val, clamped);
    }
    float out = ws_clampf(val, c->min_val, c->max_val);
    if (c->is_choice) {
        int r = (int)(out + 0.5f);
        if (r < (int)c->min_val) r = (int)c->min_val;
        if (r > (int)c->max_val) r = (int)c->max_val;
        out = (float)r;
    }
    if (clamped) *clamped = (out != val || !(val == val)) ? 1 : 0;
    return out;
}

/* ---- Mix Law (Blocker 6 Q1: knob travel, equal mix at 75%) ---------------- */
static inline void ws_mix_gains(float mix_pct, float trim, float *dry_out, float *wet_out)
{
    float m = ws_clampf(mix_pct, 0.0f, 100.0f);
    if (m <= 75.0f) {
        *dry_out = 1.0f;
        *wet_out = (m / 75.0f) * trim;
    } else {
        *dry_out = (100.0f - m) / 25.0f;
        *wet_out = 1.0f * trim;
    }
}

/* ---- MIDI Curved Scaling (Blocker 6 Q5) ----------------------------------- */
/* Pre-delay CC22: quadratic v = 1500 * (cc / 127)^2 */
static inline float ws_cc_to_predelay_ms(uint8_t cc)
{
    if (cc > 127u) cc = 127u;
    float t = (float)cc / 127.0f;
    return WS_PREDELAY_MAX_MS * t * t;
}

/* Decay CC21: exponential v = min * (max/min)^(cc/127)
 * NOTE: uses supplied exp2f/log2f callbacks so module & app share exact math. */
static inline float ws_cc_to_decay_ms(uint32_t machine, uint8_t cc,
                                      float (*fn_log2f)(float), float (*fn_exp2f)(float))
{
    if (machine >= WIDESKY_MACHINE_COUNT) machine = 0;
    if (cc > 127u) cc = 127u;
    float lo = kWsMachines[machine].decay_min_ms;
    float hi = kWsMachines[machine].decay_max_ms;
    float t = (float)cc / 127.0f;
    if (cc == 0u) return lo;
    if (cc == 127u) return hi;
    return fn_exp2f(fn_log2f(lo) + t * (fn_log2f(hi) - fn_log2f(lo)));
}

/* ---- MIDI Learn Specification (Schema v3, 80 B global table) -------------- */
#define WS_LEARN_TABLE_VER      1u
#define WS_LEARN_CC_TARGETS     20u
#define WS_LEARN_DIRECT_MAX     12u
#define WS_LEARN_NONE           0xFFu
#define WS_DIRECT_PC_BIT        0x40u /* slot_flags bit6: 0=CC, 1=PC */
#define WS_DIRECT_MAPPED_BIT    0x80u /* slot_flags bit7: 1=mapped (num 0..127 valid, incl. PC 127) */

/* CC Target indices (0..19) */
enum {
    /* 4 Switches (mode: 0=Follow 64..127/0..63, 1=Toggle on press >=64) */
    WS_LT_REVERB      = 0,
    WS_LT_FREEZE      = 1,
    WS_LT_INFINITE    = 2,
    WS_LT_LIM_ON      = 3,
    /* 9 Core Knobs (mode: 0=Absolute, 1=Rel 65-63 binary offset, 2=Rel 1-127 two's comp) */
    WS_LT_MACHINE     = 4,
    WS_LT_DECAY       = 5,
    WS_LT_PREDELAY    = 6,
    WS_LT_MIX         = 7,
    WS_LT_TONE        = 8,
    WS_LT_MOD         = 9,
    WS_LT_LIM_CEIL    = 10,
    WS_LT_LIM_KNEE    = 11,
    WS_LT_PRESET_KNOB = 12,
    /* 5 Shared Control Pool Knobs (by control position 1..5) */
    WS_LT_CTRL1       = 13,
    WS_LT_CTRL2       = 14,
    WS_LT_CTRL3       = 15,
    WS_LT_CTRL4       = 16,
    WS_LT_CTRL5       = 17,
    /* 2 Preset Step Buttons (press >=64, wrap 0..11, independent) */
    WS_LT_PRESET_NEXT = 18,
    WS_LT_PRESET_PREV = 19
};

enum { WS_SW_FOLLOW = 0u, WS_SW_TOGGLE = 1u };
enum { WS_KNOB_ABS = 0u, WS_KNOB_REL_65_63 = 1u, WS_KNOB_REL_1_127 = 2u };
enum { WS_LK_CC_TARGET = 0u, WS_LK_PRESET_PC = 1u, WS_LK_DIRECT = 2u };
enum { WS_LE_WAITING = 0u, WS_LE_CAPTURED = 1u, WS_LE_CANCELLED = 2u };

static inline int ws_lt_is_switch(uint32_t idx) { return idx <= WS_LT_LIM_ON; }
static inline int ws_lt_is_knob(uint32_t idx) { return idx >= WS_LT_MACHINE && idx <= WS_LT_CTRL5; }
static inline int ws_lt_is_button(uint32_t idx) { return idx == WS_LT_PRESET_NEXT || idx == WS_LT_PRESET_PREV; }

static inline int32_t ws_cc_relative_delta(uint8_t mode, uint8_t val)
{
    uint8_t v = (uint8_t)(val & 0x7Fu);
    if (mode == WS_KNOB_REL_65_63) return (int32_t)v - 64;
    if (mode == WS_KNOB_REL_1_127) {
        if (v == 0u) return 0;
        return (v < 64u) ? (int32_t)v : ((int32_t)v - 128);
    }
    return 0;
}

typedef struct ws_cc_target_map {
    uint8_t cc;   /* 0..127, or WS_LEARN_NONE (0xFF) */
    uint8_t mode; /* switch: 0/1; knob: 0/1/2; button: 0 */
} ws_cc_target_map; /* 2 bytes */

typedef struct ws_direct_preset_map {
    uint8_t slot_flags; /* 0xFF=unused; else bits0..3=slot(0..11), bit6=is_pc, bit7=mapped */
    uint8_t num;        /* 0..127 (valid when bit7 set), or 0xFF if unmapped */
} ws_direct_preset_map; /* 2 bytes */

typedef struct ws_midi_learn_table {
    uint8_t ver;                                      /* 1 B: WS_LEARN_TABLE_VER (1) */
    uint8_t pool_cnt;                                 /* 1 B: 5 */
    uint8_t direct_cnt;                               /* 1 B: 12 */
    uint8_t reserved;                                 /* 1 B: 0 */
    ws_cc_target_map targets[WS_LEARN_CC_TARGETS];    /* 40 B */
    uint8_t preset_pc[WIDESKY_PRESET_COUNT];          /* 12 B */
    ws_direct_preset_map direct[WS_LEARN_DIRECT_MAX]; /* 24 B */
} ws_midi_learn_table;                                /* 80 B exact */

static inline int ws_direct_is_used(ws_direct_preset_map d)
{
    return d.slot_flags != WS_LEARN_NONE && (d.slot_flags & 0x0Fu) < WIDESKY_PRESET_COUNT;
}
static inline uint8_t ws_direct_slot(ws_direct_preset_map d) { return (uint8_t)(d.slot_flags & 0x0Fu); }
static inline int ws_direct_is_mapped(ws_direct_preset_map d)
{
    return ws_direct_is_used(d) && ((d.slot_flags & WS_DIRECT_MAPPED_BIT) != 0u) && (d.num <= 127u);
}
static inline int ws_direct_is_pc(ws_direct_preset_map d) { return (d.slot_flags & WS_DIRECT_PC_BIT) != 0u; }
static inline ws_direct_preset_map ws_direct_pack(uint8_t slot, int is_pc, uint8_t num)
{
    ws_direct_preset_map d;
    if (slot >= WIDESKY_PRESET_COUNT || num > 127u) {
        d.slot_flags = WS_LEARN_NONE;
        d.num = WS_LEARN_NONE;
        return d;
    }
    d.slot_flags = (uint8_t)((slot & 0x0Fu) | WS_DIRECT_MAPPED_BIT | (is_pc ? WS_DIRECT_PC_BIT : 0u));
    d.num = (uint8_t)(num & 0x7Fu);
    return d;
}

static inline void ws_midi_learn_init_defaults(ws_midi_learn_table *t)
{
    if (!t) return;
    t->ver = (uint8_t)WS_LEARN_TABLE_VER;
    t->pool_cnt = (uint8_t)WIDESKY_CTRL_PER_MACHINE;
    t->direct_cnt = (uint8_t)WS_LEARN_DIRECT_MAX;
    t->reserved = 0u;
    for (uint32_t i = 0; i < WS_LEARN_CC_TARGETS; ++i) {
        t->targets[i].cc = WS_LEARN_NONE;
        t->targets[i].mode = 0u;
    }
    for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) t->preset_pc[i] = WS_LEARN_NONE;
    for (uint32_t i = 0; i < WS_LEARN_DIRECT_MAX; ++i) {
        t->direct[i].slot_flags = WS_LEARN_NONE;
        t->direct[i].num = WS_LEARN_NONE;
    }
}

static inline void ws_midi_learn_sanitize(ws_midi_learn_table *t)
{
    if (!t) return;
    t->ver = (uint8_t)WS_LEARN_TABLE_VER;
    t->pool_cnt = (uint8_t)WIDESKY_CTRL_PER_MACHINE;
    t->direct_cnt = (uint8_t)WS_LEARN_DIRECT_MAX;
    t->reserved = 0u;
    for (uint32_t i = 0; i < WS_LEARN_CC_TARGETS; ++i) {
        if (t->targets[i].cc > 127u) t->targets[i].cc = WS_LEARN_NONE;
        if (ws_lt_is_switch(i)) {
            if (t->targets[i].mode > WS_SW_TOGGLE) t->targets[i].mode = WS_SW_FOLLOW;
        } else if (ws_lt_is_knob(i)) {
            if (t->targets[i].mode > WS_KNOB_REL_1_127) t->targets[i].mode = WS_KNOB_ABS;
        } else {
            t->targets[i].mode = 0u;
        }
    }
    for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) {
        if (t->preset_pc[i] > 127u) t->preset_pc[i] = WS_LEARN_NONE;
    }
    for (uint32_t i = 0; i < WS_LEARN_DIRECT_MAX; ++i) {
        if (!ws_direct_is_used(t->direct[i])) {
            t->direct[i].slot_flags = WS_LEARN_NONE;
            t->direct[i].num = WS_LEARN_NONE;
        } else if ((t->direct[i].slot_flags & WS_DIRECT_MAPPED_BIT) == 0u || t->direct[i].num > 127u) {
            t->direct[i].slot_flags = (uint8_t)(t->direct[i].slot_flags & 0x0Fu);
            t->direct[i].num = WS_LEARN_NONE;
        } else {
            t->direct[i].slot_flags = (uint8_t)((t->direct[i].slot_flags & (0x0Fu | WS_DIRECT_PC_BIT | WS_DIRECT_MAPPED_BIT)));
        }
    }
}

/* ---- Exact app_store Layout (Schema v3: 3,836 / 4,096 B, 260 B spare) ----- */
#define WIDESKY_STORE_MAGIC   0x57534B59u /* "WSKY" */
#define WS_STORE_V2_BYTES         3756u
#define WS_STORE_V2_PAYLOAD_BYTES (WS_STORE_V2_BYTES - 32u) /* 3,724 B */

typedef struct ws_snapshot {
    float core[WIDESKY_CORE_PARAMS];    /* machine, decay, predelay, mix, tone, mod, state */
    float ctrls[WIDESKY_TOTAL_CTRLS];   /* 12 machines x 5 exact float32 values (240 B) */
} ws_snapshot;                          /* 268 bytes */

typedef struct ws_preset_record {
    uint8_t used;
    char name[WIDESKY_NAME_MAX];        /* 16 chars, no NUL required inside record */
    uint8_t lim_on;                     /* reuses former pad[0]: 0/1 (default 0) */
    uint8_t lim_ceil;                   /* reuses former pad[1]: 50..100 (default 95) */
    uint8_t lim_knee;                   /* reuses former pad[2]: 0..100 (default 70) */
    ws_snapshot snap;                   /* 268 bytes */
} ws_preset_record;                     /* 288 bytes (0 extra bytes!) */

typedef struct ws_store_header {
    uint32_t magic;                     /* WIDESKY_STORE_MAGIC */
    uint32_t version;                   /* WIDESKY_SCHEMA_VERSION (3) */
    uint32_t preset_count;              /* 12 */
    int32_t  active_preset;             /* 0..11 or -1 */
    uint32_t flags;                     /* bit0 = initialized */
    uint32_t reserved[2];               /* reserved[0]: live lim_on|(ceil<<8)|(knee<<16)|(1<<24) */
    uint32_t crc32;                     /* CRC32 of bytes after header (live + presets + midi_learn) */
} ws_store_header;                      /* 32 bytes */

typedef struct ws_store_blob {
    ws_store_header header;                        /*    32 B */
    ws_snapshot live;                              /*   268 B */
    ws_preset_record presets[WIDESKY_PRESET_COUNT];/* 3,456 B */
    ws_midi_learn_table midi_learn;                /*    80 B */
} ws_store_blob;                                   /* 3,836 B / 4,096 B (260 B spare) */

/* Compile-time layout assertions (C11 / C++) */
#ifdef __cplusplus
static_assert(sizeof(ws_snapshot) == 268u, "ws_snapshot must be 268 bytes");
static_assert(sizeof(ws_preset_record) == 288u, "ws_preset_record must be 288 bytes");
static_assert(sizeof(ws_store_header) == 32u, "ws_store_header must be 32 bytes");
static_assert(sizeof(ws_cc_target_map) == 2u, "ws_cc_target_map must be 2 bytes");
static_assert(sizeof(ws_direct_preset_map) == 2u, "ws_direct_preset_map must be 2 bytes");
static_assert(sizeof(ws_midi_learn_table) == 80u, "ws_midi_learn_table must be 80 bytes");
static_assert(offsetof(ws_store_blob, midi_learn) == WS_STORE_V2_BYTES, "midi_learn must append right after v2 layout");
static_assert(sizeof(ws_store_blob) == 3836u, "ws_store_blob must be 3836 bytes");
#endif

/* ---- CRC-32 (IEEE 802.3, table-free to keep binary tiny) ------------------ */
static inline uint32_t ws_crc32(const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < len; ++i) {
        crc ^= p[i];
        for (uint32_t b = 0; b < 8u; ++b) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

/* ---- Build Factory Preset Record (slots 0..11, Item 7 + Item 5 defaults) -- */
static inline void ws_init_default_ctrls(float ctrls[WIDESKY_TOTAL_CTRLS])
{
    for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
        for (uint32_t c = 0; c < WIDESKY_CTRL_PER_MACHINE; ++c) {
            ctrls[m * WIDESKY_CTRL_PER_MACHINE + c] = kWsMachines[m].ctrls[c].def_val;
        }
    }
}

static inline void ws_build_factory_preset(uint32_t slot, ws_preset_record *out)
{
    if (slot >= WIDESKY_PRESET_COUNT || !out) return;
    const ws_machine_spec *ms = &kWsMachines[slot];
    out->used = 1u;
    out->lim_on   = (uint8_t)WS_LIM_DEFAULT_ON;
    out->lim_ceil = (uint8_t)WS_LIM_DEFAULT_CEIL;
    out->lim_knee = (uint8_t)WS_LIM_DEFAULT_KNEE;
    /* Copy full machine name padded with NUL */
    uint32_t i = 0;
    while (i < WIDESKY_NAME_MAX && ms->name[i] != '\0') { out->name[i] = ms->name[i]; ++i; }
    while (i < WIDESKY_NAME_MAX) { out->name[i++] = '\0'; }

    out->snap.core[WS_P_MACHINE]  = (float)slot;
    out->snap.core[WS_P_DECAY]    = ms->fac_decay_ms;
    out->snap.core[WS_P_PREDELAY] = ms->fac_predelay_ms;
    out->snap.core[WS_P_MIX]      = ms->fac_mix_pct;
    out->snap.core[WS_P_TONE]     = ms->fac_tone_pct;
    out->snap.core[WS_P_MOD]      = ms->fac_mod_pct;
    out->snap.core[WS_CORE_STATE] = (float)WS_STATE_REVERB_ON; /* ON, Freeze=0, Inf=0 */

    ws_init_default_ctrls(out->snap.ctrls);

    /* Explicit Item 7 anchor overrides (where different from table default) */
    if (slot == WS_M_SWELL)     out->snap.ctrls[WS_M_SWELL * 5u + 0u] = 300.0f;
    if (slot == WS_M_BLOOM)     out->snap.ctrls[WS_M_BLOOM * 5u + 0u] = 600.0f;
    if (slot == WS_M_CLOUD)     out->snap.ctrls[WS_M_CLOUD * 5u + 0u] = 800.0f;
    if (slot == WS_M_SPRING)    out->snap.ctrls[WS_M_SPRING * 5u + 0u] = 100.0f;
    if (slot == WS_M_CHORALE)   out->snap.ctrls[WS_M_CHORALE * 5u + 0u] = 60.0f;
    if (slot == WS_M_SHIMMER) {
        out->snap.ctrls[WS_M_SHIMMER * 5u + 0u] = 12.0f;
        out->snap.ctrls[WS_M_SHIMMER * 5u + 1u] = 50.0f;
    }
    if (slot == WS_M_MAGNETO) {
        out->snap.ctrls[WS_M_MAGNETO * 5u + 1u] = 50.0f;
        out->snap.ctrls[WS_M_MAGNETO * 5u + 2u] = 3.0f;
    }
    if (slot == WS_M_NONLINEAR) {
        out->snap.ctrls[WS_M_NONLINEAR * 5u + 0u] = 0.0f;   /* Gated */
        out->snap.ctrls[WS_M_NONLINEAR * 5u + 1u] = 400.0f; /* 400 ms */
    }
    if (slot == WS_M_REFLECTIONS) {
        out->snap.ctrls[WS_M_REFLECTIONS * 5u + 0u] = 80.0f;
    }
}

#ifdef __cplusplus
}
#endif

#endif /* WIDESKY_SPEC_H */
