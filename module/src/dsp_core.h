/*
 * WideSky — 12-Machine Mono Reverb DSP Core (Freestanding C++)
 * Personal use only. No distribution.
 *
 * Uses only <stdint.h>, <stddef.h>, <resona/math.h> so the EXACT same DSP
 * compiles for RBX1 (RISC-V) and host measurement tests (x86_64).
 */
#ifndef WIDESKY_DSP_CORE_H
#define WIDESKY_DSP_CORE_H

#include <stdint.h>
#include <stddef.h>
#include <resona/math.h>
#include "../../shared/widesky_spec.h"

namespace widesky {

/* ---- Buffer IDs & Sizes (PSRAM) ------------------------------------------- */
static constexpr uint32_t kPreDelaySamples = 73728u; /* 1.536 s @ 48 kHz = 288 KB */
static constexpr uint32_t kArenaSamples    = 81920u; /* 320 KB shared tank/delay arena */
static constexpr uint32_t kReflBufLen      = 24576u; /* 512 ms @ 48 kHz inside s.arena (fixes 128 ms clamp, 0 B extra RAM) */
static constexpr uint32_t kAuxSamples      = 16384u; /* 64 KB diffusers/ER/shimmer/rev */
static constexpr uint32_t kHistSamples     = 16384u; /* 341.3 ms @ 48 kHz = 64 KB tail crossfade buffer (Item 5 Option A) */
static constexpr uint32_t kHistMask        = kHistSamples - 1u;
static constexpr uint32_t kFadeSamples     = 2400u;  /* 50 ms wet fade buffer inside aux */

/* Delay layout constants inside kArenaSamples (81920) & kAuxSamples (16384) */
/* Cloud 8-line FDN: min 7027 -> T60=50s gives g = 0.97997 <= 0.98000 (Guard 3!) */
static constexpr uint32_t kCloudLen[8]   = {7027u, 7351u, 7699u, 8017u, 8377u, 8713u, 9049u, 9431u};
static constexpr uint32_t kCloudStride   = 9728u; /* room for +297 mod headroom (3.0ms=144) */

/* Hall 8-line FDN: min 1709 -> T60=12s gives g = 0.97972 <= 0.98000 */
static constexpr uint32_t kHallLen[8]    = {1709u, 1877u, 2053u, 2239u, 2417u, 2609u, 2803u, 3011u};
static constexpr uint32_t kHallStride    = 3200u;

/* Room 8-comb Schroeder-Freeverb (scaled by Room Size, min >= 570 for 4s @ g<=0.98) */
static constexpr uint32_t kRoomComb[8]   = {857u, 937u, 1021u, 1109u, 1193u, 1283u, 1373u, 1471u};
static constexpr uint32_t kRoomAp[4]     = {181u, 241u, 313u, 397u};

/* Plate Dattorro-family reduced mono tank: min 1429 -> 10s @ g<=0.98 */
static constexpr uint32_t kPlateDel[4]   = {1429u, 1657u, 1933u, 2179u};
static constexpr uint32_t kPlateAp[2]    = {673u, 907u};
static constexpr uint32_t kPlateInAp[4]  = {142u, 107u, 379u, 277u};

/* Spring dispersive allpass + dual feedback tank: min 1481 -> 10s @ g<=0.98 */
static constexpr uint32_t kSpringStages  = 16u;
static constexpr uint32_t kSpringApLen[16] = {
    23, 29, 37, 41, 47, 53, 59, 67, 73, 79, 89, 97, 103, 113, 127, 139
};
static constexpr uint32_t kSpringTank[2] = {1481u, 1847u};

/* Swell / Bloom / Chorale / Shimmer 6-line FDN: min 1709 -> 12s @ g<=0.98 */
static constexpr uint32_t kSwellLen[6]   = {1721u, 1913u, 2131u, 2371u, 2617u, 2887u};
static constexpr uint32_t kBloomLen[6]   = {1753u, 1979u, 2207u, 2459u, 2719u, 2999u};
static constexpr uint32_t kChoraleLen[6] = {1709u, 1901u, 2111u, 2333u, 2557u, 2791u};
static constexpr uint32_t kShimmerLen[6] = {1709u, 1889u, 2089u, 2297u, 2521u, 2749u};

/* Nonlinear 4-line FDN */
static constexpr uint32_t kNonlinLen[4]  = {1087u, 1307u, 1523u, 1741u};

/* Input diffusers (shared aux slice, 4 allpasses) */
static constexpr uint32_t kDiffLen[4]    = {197u, 277u, 389u, 521u};

/* Early reflections taps (Room 8 taps inside 15-60ms, Hall 12 taps inside 30-120ms,
 * Reflections 16 taps across 0-400ms) */
static constexpr float kRoomErFrac[8]    = {0.11f, 0.23f, 0.34f, 0.47f, 0.59f, 0.72f, 0.85f, 0.98f};
static constexpr float kRoomErGain[8]    = {0.95f, 0.84f, 0.76f, 0.68f, 0.60f, 0.52f, 0.44f, 0.38f};
static constexpr float kHallErFrac[12]   = {0.08f, 0.16f, 0.25f, 0.33f, 0.42f, 0.50f, 0.58f, 0.67f, 0.75f, 0.83f, 0.91f, 0.99f};
static constexpr float kHallErGain[12]   = {0.82f, 0.75f, 0.69f, 0.63f, 0.58f, 0.53f, 0.48f, 0.44f, 0.40f, 0.36f, 0.32f, 0.29f};
static constexpr float kReflFrac[16]     = {
    0.04f, 0.10f, 0.15f, 0.21f, 0.27f, 0.33f, 0.39f, 0.46f,
    0.52f, 0.58f, 0.65f, 0.71f, 0.78f, 0.84f, 0.91f, 0.98f
};
static constexpr float kReflGain[16]     = {
    1.00f, -0.82f, 0.78f, -0.70f, 0.66f, 0.60f, -0.56f, 0.50f,
    -0.46f, 0.42f, 0.38f, -0.35f, 0.32f, -0.28f, 0.25f, -0.22f
};

/* Shimmer pitch-shift buffer size inside aux */
static constexpr uint32_t kShimmerBufLen = 4096u;
/* Nonlinear reverse/gate grain buffer inside aux */
static constexpr uint32_t kNonlinRevLen  = 4096u;
/* Early reflection line inside aux */
static constexpr uint32_t kErBufLen      = 6144u; /* 128 ms @ 48 kHz */
/* Aux layout (total <= 16384):
 * [0..6143]       ER buffer (6144)
 * [6144..7583]    4 diffusers (197+277+389+521 = 1384, pad to 1440)
 * [7584..11679]   Shimmer pitch buffer OR Nonlinear reverse buffer (4096)
 * [11680..13727]  Extra machine diffuser/allpass scratch (2048)
 * [13728..16127]  50 ms wet fade-out tail buffer (2400)
 * [16128..16383]  Spare (256)
 */
static constexpr uint32_t kOffEr     = 0u;
static constexpr uint32_t kOffDiff   = 6144u;
static constexpr uint32_t kOffSpec   = 7584u;
static constexpr uint32_t kOffExtra  = 11680u;
static constexpr uint32_t kOffFade   = 13728u;

/* ---- Calibrated Wet Loudness Trims (Item 3: matched to full dry level ~-4.5 dB RMS
 * on 0.95 peak 220Hz 0.5s burst, pushing wet cleanly into 50%/70% limiter for Item 8) - */
static constexpr float kCalibratedWetTrim[WIDESKY_MACHINE_COUNT] = {
    0.85f,  /* Room        */
    3.15f,  /* Hall        */
    1.78f,  /* Plate       (re-tuned +4.2 dB after Item 14 stabilization to match full wet) */
    3.05f,  /* Spring      */
    4.50f,  /* Swell       */
    4.25f,  /* Bloom       */
    7.80f,  /* Cloud       */
    13.50f, /* Chorale     (preserves 0.85 relative trim vs 4.76 baseline) */
    5.45f,  /* Shimmer     */
    2.12f,  /* Magneto     */
    0.84f,  /* Nonlinear   */
    2.25f   /* Reflections */
};

static inline float flush_denorm(float x)
{
    if (!(x == x)) return 0.0f;
    return (x > -1.0e-20f && x < 1.0e-20f) ? 0.0f : x;
}

static inline float fast_tanh_approx(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Soft wet bound ±2.0 (Guard 2): linear up to ±1.4, smoothly asymptotic to ±2.0 */
static inline float ws_soft_bound_wet(float x, uint32_t *hit_count)
{
    float ax = x < 0.0f ? -x : x;
    if (ax <= 1.4f) return x;
    if (hit_count && ax > 2.0f) (*hit_count)++;
    float excess = (ax - 1.4f) / 0.6f;
    float s = 1.4f + 0.6f * fast_tanh_approx(excess);
    return x < 0.0f ? -s : s;
}

/* Wet-path soft-knee limiter (Item 10: applied post-trim with proportional knee).
 * Knee (0..1) is relative to ceiling so low ceiling (e.g. 50%) + 70% knee stays soft
 * (knee starts at 0.35, asymptotically limits to 0.50) instead of collapsing to hard clip. */
/* Convert UI Ceiling 0.50..1.00 (50..100%) to linear gain via dB scale:
 * 50% -> -12.0 dBFS (0.2512), 75% -> -6.0 dBFS (0.5012), 95% -> -1.2 dBFS (0.8710), 100% -> 0 dBFS (1.0). */
static inline float ws_lim_ceil_db_to_lin(float ceil_frac)
{
    float pct = ws_clampf(ceil_frac, 0.50f, 1.00f) * 100.0f;
    float db = (pct - 100.0f) * 0.24f;
    return resona_exp2f(db * 0.166096405f);
}

static inline float ws_smoothstep(float t)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static inline float ws_wet_limiter(float x, int enabled, float ceiling_lin, float knee_frac,
                                   uint32_t *lim_hits, uint32_t *over95_hits, float *gr_out)
{
    float ax = x < 0.0f ? -x : x;
    float c = ws_clampf(ceiling_lin, 0.20f, 1.00f);
    float kp = ws_clampf(knee_frac, 0.0f, 1.0f);
    if (ax > WS_LIMITER_CEILING && over95_hits) (*over95_hits)++;
    if (!enabled) return x;
    if (kp >= 0.995f) {
        if (ax <= c) return x;
        if (lim_hits) (*lim_hits)++;
        if (gr_out && ax > 1e-6f) {
            float gr = 1.0f - (c / ax);
            if (gr > *gr_out) *gr_out = gr;
        }
        return x < 0.0f ? -c : c;
    }
    float k = c * kp;
    if (ax <= k) return x;
    if (lim_hits) (*lim_hits)++;
    float span = c - k;
    float norm = (ax - k) / span;
    float y = k + span * fast_tanh_approx(norm);
    if (gr_out && ax > 1e-6f) {
        float gr = 1.0f - (y / ax);
        if (gr > *gr_out) *gr_out = gr;
    }
    return x < 0.0f ? -y : y;
}

/* ---- Core DSP State (fits easily in Fast SRAM, ~2.5 KB) ------------------- */
struct DspState {
    float sample_rate;
    float *predelay_buf;
    float *arena;
    float *aux;
    float *hist;             /* Item 5 Option A: 64 KB wet-history tail crossfade buffer */

    /* Raw user parameters (strict 12) */
    float params[WIDESKY_MODULE_PARAMS];
    /* Current machine active controls (5) */
    float ctrl[WIDESKY_CTRL_PER_MACHINE];

    /* Machine state */
    uint32_t machine;
    uint32_t target_machine;
    uint32_t packed_state;
    int      limiter_enabled; /* Guard 1: default OFF (0), Ceiling 95%, Knee 70% */
    float    lim_ceiling;     /* Raw ceiling frac 0.50..1.00 (50..100%) */
    float    lim_ceiling_lin; /* dB-scaled linear threshold (50% = -12 dBFS = 0.2512) */
    float    lim_knee;        /* Proportional knee fraction 0..1 relative to ceiling */
    float    lim_gr;          /* Peak-held/slow-release (~250ms hold + ~600ms release) wet GR 0..1 */
    float    lim_gr_decay;    /* Per-sample meter release coeff (~600 ms time constant) */
    uint32_t lim_gr_hold_smp; /* Remaining peak-hold samples so brief plucks stay visible */

    /* Diagnostics (readback for build/hardware report) */
    uint32_t wet_bound_hits;
    uint32_t limiter_hits;
    uint32_t clip_over_95_hits;
    float    wet_peak;
    uint8_t  buf_status;     /* bit0=predelay, bit1=arena, bit2=aux (0x7=all OK) */
    uint32_t process_calls;
    /* Bounded incremental clear on init / machine switch / hold release (zero stall). */
    uint32_t clear_pd_pos;
    uint32_t clear_pd_end;
    uint32_t clear_arena_pos;
    uint32_t clear_arena_end;
    uint32_t clear_aux_pos;
    uint32_t clear_aux_end;
    uint32_t max_clear_per_block;
    /* Items 9 & 17: smooth perceptual (x^2) hold/bypass release fade-to-silence */
    float    hold_fade;
    float    hold_fade_step;
    uint8_t  hold_releasing;
    uint8_t  tank_silent;
    float    wet_peak_pre;
    /* Item 5 Option A: decayed wet-history crossfade state (no abrupt machine-switch cutoff) */
    uint32_t hist_write;
    uint32_t tail_read;
    uint32_t tail_pos;
    uint32_t tail_len;
    float    tail_lp;
    uint8_t  tail_active;
    float    last_wet;       /* Exact previous wet sample for zero-click rapid re-switches */
    float    switch_bridge;  /* Residual C0 bridge offset when switching while tail_active=1 */
    float    switch_env;     /* 1.0 -> 0.0 over ~25 ms to taper switch_bridge smoothly */
    /* Items 6 & 7: smooth 2-pole bell envelope (zero sawtooth cliff!) */
    float    bell_env1;
    float    bell_env2;
    /* Item 4: block-rate cached LFO sine offsets & hoisted per-machine coeffs */
    float    lfo_cos_blk[8];
    float    shimmer_target_ratio;
    float    shimmer_grain_smp;
    float    shimmer_inv_grain;
    float    mag_inv_heads;
    float    mag_inv_drive;
    uint32_t nonlin_win;
    float    nonlin_inv_win;
    float    nonlin_gc_rel;
    float    nonlin_sw_atk;

    /* Smoothers (Guard 6) */
    float c_cont;      /* 20 ms one-pole coeff */
    float c_choice;    /* 8 ms coeff */
    float c_hold;      /* 20 ms coeff */
    float s_mix;
    float s_damp;
    float s_predelay_smp;
    float s_mod;
    float s_reverb_on;
    float s_freeze;
    float s_infinite;
    float s_feed_gate;
    float s_pitch_ratio;
    float s_head_gains[4];
    float s_shape_mix[3];

    /* Machine-switch 50 ms wet fade */
    uint32_t fade_len;
    uint32_t fade_pos;
    int      fading;

    /* Shared indices & phases */
    uint32_t pd_write;
    uint32_t er_write;
    uint32_t diff_idx[4];
    uint32_t line_idx[8];
    uint32_t ap_idx[16];
    uint32_t spec_write;
    uint32_t extra_idx[4];
    float    lp[8];          /* damping LP states */
    float    er_lp;          /* early wall damping LP */
    float    in_lp;          /* input bandwidth LP */
    float    sh_lp;          /* shimmer brightness LP */
    float    dc_x, dc_y;     /* gentle DC blocker inside feedback loops */
    float    lfo_phase;      /* continuous phase across machine switches (§11.6!) */
    float    lfo2_phase;     /* secondary formant/wow phase */
    float    env;            /* swell/bloom/gate envelope follower */
    float    swell_gain;     /* smooth swell rise state */
    float    gate_gain;      /* nonlinear gate envelope */
    float    sh_phase;       /* shimmer dual-grain read phase (0..1) */
    float    rev_read;       /* nonlinear reverse grain cursor */
    uint32_t rev_count;
    float    fb_gain[8];     /* computed per-line feedback gain (Guard 3 clamped!) */
    float    target_damp;
    float    wet_trim_override[WIDESKY_MACHINE_COUNT];
    int      use_trim_override;
};

static inline float ws_onepole_coeff(float ms, float sr)
{
    if (ms <= 0.05f || sr <= 1.0f) return 1.0f;
    return 1.0f - resona_expf(-1000.0f / (ms * sr));
}

static inline float ws_calc_fb(float len_samples, float t60_ms, float sr)
{
    if (t60_ms <= 1.0f) return 0.0f;
    float t_sec = t60_ms * 0.001f;
    /* g = 10^(-3 * L / (T60 * sr)) = 2^(-9.96578428 * L / (T60 * sr)) */
    float g = resona_exp2f((-9.96578428f * len_samples) / (t_sec * sr));
    return ws_clampf(g, 0.0f, WS_FB_MAX_NORMAL); /* Guard 3: strict 0..0.98 normal */
}

static inline float ws_read_frac(const float *buf, uint32_t size, float pos)
{
    float fsize = (float)size;
    if (pos < 0.0f) pos += fsize;
    else if (pos >= fsize) pos -= fsize;
    uint32_t i0 = (pos >= 0.0f && pos < fsize) ? (uint32_t)pos : 0u;
    uint32_t i1 = i0 + 1u;
    if (i1 >= size) i1 = 0u;
    float f = pos - (float)i0;
    if (f < 0.0f) f = 0.0f;
    else if (f > 1.0f) f = 1.0f;
    return buf[i0] + f * (buf[i1] - buf[i0]);
}

static inline float ws_allpass(float *buf, uint32_t len, uint32_t &idx, float x, float g)
{
    float d = buf[idx];
    float v = x + g * d;
    buf[idx] = flush_denorm(ws_clampf(v, -6.0f, 6.0f));
    if (++idx >= len) idx = 0u;
    return d - g * v;
}

static constexpr uint32_t kClearChunkFloats = 1024u; /* max 4 KB PSRAM cleared per audio block */

static inline uint32_t dsp_active_arena_len(uint32_t m)
{
    switch (m) {
        case WS_M_ROOM:        return 9756u;          /* sum(kRoomComb[i] + 64) */
        case WS_M_HALL:        return 8u * kHallStride; /* 25600 */
        case WS_M_PLATE:       return 4u * 2600u;     /* 10400 */
        case WS_M_SPRING:      return 2u * 2400u;     /* 4800 */
        case WS_M_SWELL:
        case WS_M_BLOOM:
        case WS_M_CHORALE:
        case WS_M_SHIMMER:     return 6u * 3200u;     /* 19200 */
        case WS_M_CLOUD:       return 8u * kCloudStride; /* 77824 */
        case WS_M_MAGNETO:     return 73728u;         /* 1.536 s tape line */
        case WS_M_NONLINEAR:   return 4u * 2048u;     /* 8192 */
        case WS_M_REFLECTIONS: return kReflBufLen;    /* 512 ms @ 48 kHz inside s.arena */
        default:               return kArenaSamples;
    }
}

static inline void dsp_reset_scalars_only(DspState &s)
{
    for (uint32_t i = 0; i < 8u; ++i) { s.line_idx[i] = 0u; s.lp[i] = 0.0f; }
    for (uint32_t i = 0; i < 16u; ++i) s.ap_idx[i] = 0u;
    for (uint32_t i = 0; i < 4u; ++i) { s.diff_idx[i] = 0u; s.extra_idx[i] = 0u; }
    s.er_write = 0u; s.spec_write = 0u;
    s.er_lp = 0.0f; s.in_lp = 0.0f; s.sh_lp = 0.0f;
    s.dc_x = 0.0f; s.dc_y = 0.0f;
    s.env = 0.0f; s.swell_gain = 0.0f; s.gate_gain = 1.0f;
    s.bell_env1 = 0.0f; s.bell_env2 = 0.0f;
    s.sh_phase = 0.0f; s.rev_read = 0.0f; s.rev_count = 0u;
}

static inline void dsp_clear_buffers(DspState &s)
{
    if (s.predelay_buf) {
        for (uint32_t i = 0; i < kPreDelaySamples; ++i) s.predelay_buf[i] = 0.0f;
    }
    if (s.arena) {
        for (uint32_t i = 0; i < kArenaSamples; ++i) s.arena[i] = 0.0f;
    }
    if (s.aux) {
        for (uint32_t i = 0; i < kAuxSamples; ++i) s.aux[i] = 0.0f;
    }
    if (s.hist) {
        for (uint32_t i = 0; i < kHistSamples; ++i) s.hist[i] = 0.0f;
    }
    s.hist_write = 0u; s.tail_read = 0u; s.tail_pos = 0u; s.tail_lp = 0.0f; s.tail_active = 0u;
    s.last_wet = 0.0f; s.switch_bridge = 0.0f; s.switch_env = 0.0f;
    dsp_reset_scalars_only(s);
    s.pd_write = 0u;
    s.lfo_phase = 0.0f; s.lfo2_phase = 0.0f;
    s.s_mix = s.params[WS_P_MIX];
    s.s_damp = s.target_damp;
    s.s_predelay_smp = s.params[WS_P_PREDELAY] * 0.001f * s.sample_rate;
    s.s_mod = s.params[WS_P_MOD];
    s.s_reverb_on = (s.packed_state & WS_STATE_REVERB_ON) ? 1.0f : 0.0f;
    s.s_freeze = (s.packed_state & WS_STATE_FREEZE) ? 1.0f : 0.0f;
    s.s_infinite = (s.packed_state & WS_STATE_INFINITE) ? 1.0f : 0.0f;
    s.s_feed_gate = (s.packed_state & WS_STATE_REVERB_ON) && !(s.packed_state & WS_STATE_FREEZE) ? 1.0f : 0.0f;
    s.fading = 0; s.fade_pos = 0u;
    s.clear_pd_pos = 0u;    s.clear_pd_end = 0u;
    s.clear_arena_pos = 0u; s.clear_arena_end = 0u;
    s.clear_aux_pos = 0u;   s.clear_aux_end = 0u;
    s.hold_fade = 1.0f;
    s.hold_releasing = 0u;
    s.tank_silent = 1u;
    s.lim_gr = 0.0f;
    s.lim_gr_hold_smp = 0u;
}

/* Schedule bounded incremental tank clear (preserves LFO phase & fade buffer). */
static inline void dsp_begin_tank_clear(DspState &s)
{
    dsp_reset_scalars_only(s);
    s.clear_arena_pos = 0u;
    s.clear_arena_end = s.arena ? dsp_active_arena_len(s.machine) : 0u;
    s.clear_aux_pos = 0u;
    s.clear_aux_end = s.aux ? kOffFade : 0u;
    s.tank_silent = 1u;
}

static inline void dsp_update_coeffs(DspState &s)
{
    uint32_t m = s.machine;
    const ws_machine_spec &ms = kWsMachines[m];

    float decay = ws_clampf(s.params[WS_P_DECAY], ms.decay_min_ms, ms.decay_max_ms);
    float tone  = ws_clampf(s.params[WS_P_TONE], 0.0f, 100.0f);

    /* DESIGN.md §11.5: tone 50% -> damp_balanced; 0% -> 0.90; 100% -> 0.15 */
    if (tone <= 50.0f) {
        float t = tone / 50.0f;
        s.target_damp = WS_DAMP_MAX + t * (ms.damp_balanced - WS_DAMP_MAX);
    } else {
        float t = (tone - 50.0f) / 50.0f;
        s.target_damp = ms.damp_balanced + t * (WS_DAMP_MIN - ms.damp_balanced);
    }
    s.target_damp = ws_clampf(s.target_damp, WS_DAMP_MIN, WS_DAMP_MAX);

    /* Clear stale per-line feedback gains before computing current machine */
    for (int i = 0; i < 8; ++i) s.fb_gain[i] = 0.0f;

    /* Compute per-line feedback gains strictly clamped <= 0.98 (Guard 3) */
    switch (m) {
        case WS_M_ROOM: {
            float sz = 0.70f + 0.30f * (s.ctrl[1] * 0.01f); /* min >= 600 samples for 4s */
            for (int i = 0; i < 8; ++i) s.fb_gain[i] = ws_calc_fb((float)kRoomComb[i] * sz, decay, s.sample_rate);
            break;
        }
        case WS_M_HALL: {
            float sz = 0.99f + 0.01f * (s.ctrl[1] * 0.01f); /* keeps min >= 1692 samples for 12s */
            for (int i = 0; i < 8; ++i) s.fb_gain[i] = ws_calc_fb((float)kHallLen[i] * sz, decay, s.sample_rate);
            break;
        }
        case WS_M_PLATE: {
            /* Item 14: Compute Plate feedback for true cross-loop round-trip delay & safe margin (<=0.93). */
            float sz = 0.99f + 0.01f * (s.ctrl[0] * 0.01f);
            for (int i = 0; i < 4; ++i) {
                float rt_len = ((float)kPlateDel[i] + (float)kPlateAp[i & 1]) * sz;
                float g = ws_calc_fb(rt_len, decay, s.sample_rate) * 0.92f;
                s.fb_gain[i] = ws_clampf(g, 0.0f, 0.93f);
            }
            break;
        }
        case WS_M_SPRING: {
            float len = 0.96f + 0.04f * (s.ctrl[2] * 0.01f);
            for (int i = 0; i < 2; ++i) s.fb_gain[i] = ws_calc_fb((float)kSpringTank[i] * len, decay, s.sample_rate);
            break;
        }
        case WS_M_SWELL:
            for (int i = 0; i < 6; ++i) s.fb_gain[i] = ws_calc_fb((float)kSwellLen[i], decay, s.sample_rate);
            break;
        case WS_M_BLOOM:
            for (int i = 0; i < 6; ++i) s.fb_gain[i] = ws_calc_fb((float)kBloomLen[i], decay, s.sample_rate);
            break;
        case WS_M_CLOUD:
            /* Min line 7027 -> at 50,000 ms, g = 0.97997 <= 0.98000! */
            for (int i = 0; i < 8; ++i) s.fb_gain[i] = ws_calc_fb((float)kCloudLen[i], decay, s.sample_rate);
            break;
        case WS_M_CHORALE:
            for (int i = 0; i < 6; ++i) s.fb_gain[i] = ws_calc_fb((float)kChoraleLen[i], decay, s.sample_rate);
            break;
        case WS_M_SHIMMER: {
            for (int i = 0; i < 6; ++i) s.fb_gain[i] = ws_calc_fb((float)kShimmerLen[i], decay, s.sample_rate);
            float target_semi = ws_clamp_shimmer_pitch(s.ctrl[0], nullptr);
            s.shimmer_target_ratio = resona_exp2f(target_semi / 12.0f);
            break;
        }
        case WS_M_MAGNETO: {
            s.fb_gain[0] = ws_clampf(s.ctrl[1] * 0.01f * 0.92f, 0.0f, WS_FB_MAX_NORMAL);
            int heads = (int)(ws_clampf(s.ctrl[2], 2.0f, 4.0f) + 0.5f);
            s.mag_inv_heads = 1.0f / (float)heads;
            float drive = 1.0f + s.ctrl[3] * 0.025f;
            s.mag_inv_drive = 1.0f / (0.65f + 0.35f * drive);
            break;
        }
        case WS_M_NONLINEAR: {
            for (int i = 0; i < 4; ++i) s.fb_gain[i] = ws_calc_fb((float)kNonlinLen[i], decay, s.sample_rate);
            float shape_ms = ws_clampf(s.ctrl[1], 50.0f, 2000.0f);
            uint32_t win = (uint32_t)(shape_ms * 0.001f * s.sample_rate);
            if (win > kNonlinRevLen - 64u) win = kNonlinRevLen - 64u;
            if (win < 256u) win = 256u;
            s.nonlin_win     = win;
            s.nonlin_inv_win = 1.0f / (float)win;
            s.nonlin_gc_rel  = 1.0f / (shape_ms * 0.00025f * s.sample_rate + 1.0f);
            s.nonlin_sw_atk  = 4.0f / (shape_ms * 0.001f * s.sample_rate + 1.0f);
            if (s.rev_count >= win) s.rev_count = 0u;
            break;
        }
        case WS_M_REFLECTIONS:
        default:
            s.fb_gain[0] = 0.0f;
            break;
    }
}

static inline void dsp_init(DspState &s, float sr, float *pd, float *arena, float *aux, float *hist = nullptr)
{
    s.sample_rate = sr > 1000.0f ? sr : 48000.0f;
    s.predelay_buf = pd;
    s.arena = arena;
    s.aux = aux;
    s.hist = hist;
    s.hist_write = 0u;
    s.tail_read = 0u;
    s.tail_pos = 0u;
    s.tail_len = (uint32_t)(s.sample_rate * 0.65f); /* ~650 ms smooth decayed tail crossfade */
    s.tail_lp = 0.0f;
    s.tail_active = 0u;

    s.limiter_enabled = (int)WS_LIM_DEFAULT_ON; /* Guard 1: default OFF */
    s.lim_ceiling = (float)WS_LIM_DEFAULT_CEIL * 0.01f;
    s.lim_ceiling_lin = ws_lim_ceil_db_to_lin(s.lim_ceiling);
    s.lim_knee = (float)WS_LIM_DEFAULT_KNEE * 0.01f;
    s.lim_gr = 0.0f;
    s.lim_gr_hold_smp = 0u;
    s.lim_gr_decay = resona_expf(-1.0f / (0.600f * s.sample_rate)); /* ~250ms hold + ~600ms release */
    s.wet_bound_hits = 0u;
    s.limiter_hits = 0u;
    s.clip_over_95_hits = 0u;
    s.wet_peak = 0.0f;
    s.wet_peak_pre = 0.0f;
    s.buf_status = (pd ? 1u : 0u) | (arena ? 2u : 0u) | (aux ? 4u : 0u);
    s.process_calls = 0u;
    /* Item 3: bounded incremental clear on init (wet muted until clean, dry continuous). */
    s.clear_pd_pos = 0u;    s.clear_pd_end = pd ? kPreDelaySamples : 0u;
    s.clear_arena_pos = 0u; s.clear_arena_end = arena ? kArenaSamples : 0u;
    s.clear_aux_pos = 0u;   s.clear_aux_end = aux ? kAuxSamples : 0u;
    s.max_clear_per_block = 0u;
    s.hold_fade = 1.0f;
    s.hold_fade_step = 1.0f / (0.800f * s.sample_rate); /* default ~800 ms smooth perceptual fade */
    s.bell_env1 = 0.0f;
    s.bell_env2 = 0.0f;
    for (int i = 0; i < 8; ++i) s.lfo_cos_blk[i] = 0.0f;
    s.shimmer_target_ratio = 2.0f;
    s.shimmer_grain_smp = ws_clampf(0.040f * s.sample_rate, 256.0f, (float)(kShimmerBufLen - 64u));
    s.shimmer_inv_grain = 1.0f / s.shimmer_grain_smp;
    s.mag_inv_heads = 1.0f / 3.0f;
    s.mag_inv_drive = 1.0f / (0.65f + 0.35f * 2.0f);
    s.nonlin_win = 4032u;
    s.nonlin_inv_win = 1.0f / 4032.0f;
    s.nonlin_gc_rel = 1.0f / (400.0f * 0.00025f * s.sample_rate + 1.0f);
    s.nonlin_sw_atk = 4.0f / (400.0f * 0.001f * s.sample_rate + 1.0f);
    s.hold_releasing = 0u;
    s.tank_silent = 1u;
    s.use_trim_override = 0;
    for (uint32_t i = 0; i < WIDESKY_MACHINE_COUNT; ++i) s.wet_trim_override[i] = kCalibratedWetTrim[i];

    s.c_cont   = ws_onepole_coeff(WS_SMOOTH_CONT_MS, s.sample_rate);
    s.c_choice = ws_onepole_coeff(WS_SMOOTH_CHOICE_MS, s.sample_rate);
    s.c_hold   = ws_onepole_coeff(WS_SMOOTH_HOLD_MS, s.sample_rate);

    s.machine = WS_M_ROOM;
    s.target_machine = WS_M_ROOM;
    s.packed_state = WS_STATE_REVERB_ON;
    s.params[WS_P_MACHINE]  = 0.0f;
    s.params[WS_P_DECAY]    = kWsMachines[0].decay_def_ms;
    s.params[WS_P_PREDELAY] = 0.0f;
    s.params[WS_P_MIX]      = WS_DEFAULT_MIX_PCT;
    s.params[WS_P_TONE]     = WS_DEFAULT_TONE_PCT;
    s.params[WS_P_MOD]      = WS_DEFAULT_MOD_PCT;
    for (uint32_t i = 0; i < WIDESKY_CTRL_PER_MACHINE; ++i) {
        s.ctrl[i] = kWsMachines[0].ctrls[i].def_val;
        s.params[WS_P_CTRL1 + i] = s.ctrl[i];
    }
    s.params[WS_P_STATE] = (float)ws_pack_state_lim(WS_STATE_REVERB_ON,
                                                    WS_LIM_DEFAULT_ON,
                                                    WS_LIM_DEFAULT_CEIL,
                                                    WS_LIM_DEFAULT_KNEE);

    s.s_mix = s.params[WS_P_MIX];
    s.s_damp = kWsMachines[0].damp_balanced;
    s.s_predelay_smp = 0.0f;
    s.s_mod = WS_DEFAULT_MOD_PCT;
    s.s_reverb_on = 1.0f;
    s.s_freeze = 0.0f;
    s.s_infinite = 0.0f;
    s.s_feed_gate = 1.0f;
    s.s_pitch_ratio = 2.0f;
    for (int i = 0; i < 4; ++i) s.s_head_gains[i] = (i < 3) ? 1.0f : 0.0f;
    s.s_shape_mix[0] = 1.0f; s.s_shape_mix[1] = 0.0f; s.s_shape_mix[2] = 0.0f;
    s.lfo_phase = 0.0f; s.lfo2_phase = 0.0f;
    s.fade_len = (uint32_t)(s.sample_rate * WS_WET_FADE_MS * 0.001f);
    if (s.fade_len > kFadeSamples) s.fade_len = kFadeSamples;
    s.fade_pos = 0u; s.fading = 0;

    /* Compute target_damp/fb_gain and reset scalar state.
     * Declared PSRAM buffers are already zeroed by the host before init();
     * mod_reset() still runs full dsp_clear_buffers() for determinism. */
    dsp_update_coeffs(s);
    dsp_reset_scalars_only(s);
    s.pd_write = 0u;
    s.s_damp = s.target_damp;
}

static inline void dsp_set_param(DspState &s, uint32_t idx, float val)
{
    if (idx >= WIDESKY_MODULE_PARAMS) return;
    if (!(val == val)) val = 0.0f;

    if (idx == WS_P_MACHINE) {
        int m = (int)(ws_clampf(val, 0.0f, (float)(WIDESKY_MACHINE_COUNT - 1u)) + 0.5f);
        s.params[WS_P_MACHINE] = (float)m;
        if ((uint32_t)m != s.machine) {
            /* Guard 6: 50 ms wet fade across machine switch, dry untouched */
            s.target_machine = (uint32_t)m;
            s.machine = (uint32_t)m;
            /* Clamp current decay & controls to new machine range (Guard 5) */
            s.params[WS_P_DECAY] = ws_clampf(s.params[WS_P_DECAY],
                                             kWsMachines[m].decay_min_ms,
                                             kWsMachines[m].decay_max_ms);
            for (uint32_t c = 0; c < WIDESKY_CTRL_PER_MACHINE; ++c) {
                s.ctrl[c] = ws_clamp_ctrl(s.machine, c, s.params[WS_P_CTRL1 + c], nullptr);
                s.params[WS_P_CTRL1 + c] = s.ctrl[c];
            }
            if (s.hist && !s.tank_silent && (s.packed_state & WS_STATE_REVERB_ON)) {
                /* Item 5: Dynamic tail length capped strictly <= kHistSamples - 64 so tail_read
                 * NEVER jumps across hist_write seam. Seed tail_lp from exact last wet sample
                 * and bridge any unrecorded delta (rapid re-switch while tail_active=1) so EVERY
                 * switch boundary is mathematically C0 click-free. */
                float tail_s = s.params[WS_P_DECAY] * 0.001f + s.params[WS_P_PREDELAY] * 0.00025f;
                float dur_s = ws_clampf(0.35f + 0.25f * tail_s, 0.35f, 2.50f);
                uint32_t max_safe = kHistSamples - 64u;
                uint32_t req = (uint32_t)(dur_s * s.sample_rate);
                s.tail_len = req > max_safe ? max_safe : req;
                float tail_start = 0.0f;
                if (!s.tail_active) {
                    s.tail_read = (s.hist_write + kHistSamples - 1u) & kHistMask;
                    s.tail_lp = s.hist[s.tail_read];
                    tail_start = s.tail_lp;
                } else {
                    tail_start = s.tail_lp;
                }
                s.tail_active = 1u;
                s.tail_pos = 0u;
                s.switch_bridge = s.last_wet - tail_start;
                s.switch_env = 1.0f;
            } else {
                s.switch_bridge = s.last_wet;
                s.switch_env = (s.switch_bridge != 0.0f) ? 1.0f : 0.0f;
            }
            s.fading = 1;
            s.fade_pos = 0u;
            dsp_begin_tank_clear(s);
        }
        dsp_update_coeffs(s);
        return;
    }
    if (idx == WS_P_DECAY) {
        s.params[WS_P_DECAY] = ws_clampf(val, kWsMachines[s.machine].decay_min_ms,
                                              kWsMachines[s.machine].decay_max_ms);
        dsp_update_coeffs(s);
        return;
    }
    if (idx == WS_P_PREDELAY) {
        s.params[WS_P_PREDELAY] = ws_clampf(val, 0.0f, WS_PREDELAY_MAX_MS);
        return;
    }
    if (idx == WS_P_MIX || idx == WS_P_TONE || idx == WS_P_MOD) {
        s.params[idx] = ws_clampf(val, 0.0f, 100.0f);
        if (idx == WS_P_TONE) dsp_update_coeffs(s);
        return;
    }
    if (idx >= WS_P_CTRL1 && idx <= WS_P_CTRL5) {
        uint32_t c = idx - WS_P_CTRL1;
        s.ctrl[c] = ws_clamp_ctrl(s.machine, c, val, nullptr);
        s.params[idx] = s.ctrl[c];
        dsp_update_coeffs(s);
        return;
    }
    if (idx == WS_P_STATE) {
        /* Truncate any fractional GR tag before unpacking 18-bit integer state+limiter. */
        uint32_t raw = (uint32_t)ws_clampf(val, 0.0f, WS_STATE_PACKED_MAX);
        uint32_t s3 = 1u, lon = WS_LIM_DEFAULT_ON, lc = WS_LIM_DEFAULT_CEIL, lk = WS_LIM_DEFAULT_KNEE;
        ws_unpack_state_lim(raw, &s3, &lon, &lc, &lk);
        uint32_t prev_s3 = s.packed_state;
        s3 = ws_normalize_state(s3, nullptr); /* Item 9: Reverb OFF clears Freeze & Infinite */
        s.packed_state = s3;
        int prev_on   = (prev_s3 & WS_STATE_REVERB_ON) ? 1 : 0;
        int next_on   = (s3 & WS_STATE_REVERB_ON) ? 1 : 0;
        int prev_hold = (prev_s3 & (WS_STATE_FREEZE | WS_STATE_INFINITE)) ? 1 : 0;
        int next_hold = (s3 & (WS_STATE_FREEZE | WS_STATE_INFINITE)) ? 1 : 0;
        /* Dynamic tail length in seconds (decay + 25% pre-delay) for Items 9 & 17 */
        float tail_s = ws_clampf(s.params[WS_P_DECAY], 50.0f, 50000.0f) * 0.001f +
                       ws_clampf(s.params[WS_P_PREDELAY], 0.0f, WS_PREDELAY_MAX_MS) * 0.00025f;
        if (prev_on && !next_on) {
            /* Item 9: Reverb OFF clears Freeze & Infinite and fades smoothly from current hold_fade */
            if (!s.tank_silent) {
                float fade_s = ws_clampf(0.40f + 0.35f * tail_s, 0.50f, 3.50f);
                s.hold_fade_step = 1.0f / (fade_s * s.sample_rate);
                s.hold_releasing = 1u;
            } else {
                s.hold_releasing = 0u;
                s.hold_fade = 0.0f;
                s.s_freeze = 0.0f;
                s.s_infinite = 0.0f;
                s.s_reverb_on = 0.0f;
            }
        } else if (prev_hold && !next_hold && next_on) {
            /* Items 9 & 17: Dynamic smooth fade for Infinite OFF and Freeze OFF */
            if (!s.tank_silent) {
                float fade_s = (prev_s3 & WS_STATE_INFINITE)
                    ? ws_clampf(0.50f + 0.45f * tail_s, 0.60f, 4.50f)
                    : ws_clampf(0.40f + 0.30f * tail_s, 0.50f, 3.00f);
                s.hold_fade_step = 1.0f / (fade_s * s.sample_rate);
                s.hold_releasing = 1u;
            }
        } else if (prev_hold && next_hold && next_on && prev_s3 != s3) {
            /* Item 13: Clean handoff between Infinite <-> Freeze so indicator & DSP match immediately */
            s.hold_releasing = 0u;
            s.hold_fade_step = 1.0f / (0.045f * s.sample_rate);
            s.s_freeze    = (s3 & WS_STATE_FREEZE)   ? 1.0f : 0.0f;
            s.s_infinite  = (s3 & WS_STATE_INFINITE) ? 1.0f : 0.0f;
            s.s_feed_gate = (s3 & WS_STATE_FREEZE)   ? 0.0f : 1.0f;
        } else if ((!prev_on && next_on) || (s.hold_releasing && next_on && next_hold)) {
            /* Smooth click-free engage (or cancel release fade if re-engaged mid-fade) */
            s.hold_releasing = 0u;
            s.hold_fade_step = 1.0f / (0.045f * s.sample_rate);
        }
        if (raw >= 8u) {
            s.limiter_enabled = (int)lon;
            s.lim_ceiling = (float)lc * 0.01f;
            s.lim_ceiling_lin = ws_lim_ceil_db_to_lin(s.lim_ceiling);
            s.lim_knee = (float)lk * 0.01f;
            if (!s.limiter_enabled) { s.lim_gr = 0.0f; s.lim_gr_hold_smp = 0u; }
        } else {
            lon = (uint32_t)(s.limiter_enabled ? 1u : 0u);
            lc = (uint32_t)(s.lim_ceiling * 100.0f + 0.5f);
            lk = (uint32_t)(s.lim_knee * 100.0f + 0.5f);
        }
        s.params[WS_P_STATE] = (float)ws_pack_state_lim(s.packed_state, lon, lc, lk);
        return;
    }
}

/* ---- Hadamard 8x8 Mix (unitary: factor 1/sqrt(8) = 0.35355339) ------------ */
static inline void hadamard8(float v[8])
{
    for (int i = 0; i < 8; i += 2) { float a = v[i], b = v[i+1]; v[i] = a + b; v[i+1] = a - b; }
    for (int i = 0; i < 8; i += 4) {
        float a = v[i], b = v[i+2]; v[i] = a + b; v[i+2] = a - b;
        a = v[i+1]; b = v[i+3]; v[i+1] = a + b; v[i+3] = a - b;
    }
    for (int i = 0; i < 4; ++i) {
        float a = v[i], b = v[i+4];
        v[i] = (a + b) * 0.35355339f;
        v[i+4] = (a - b) * 0.35355339f;
    }
}

/* Householder 6x6 Mix (orthogonal: v[i] -= (2/6)*sum(v)) */
static inline void householder6(float v[6])
{
    float sum = v[0] + v[1] + v[2] + v[3] + v[4] + v[5];
    float k = sum * 0.33333333f;
    for (int i = 0; i < 6; ++i) v[i] = v[i] - k;
}

/* Hadamard 4x4 Mix (unitary: factor 0.5) */
static inline void hadamard4(float v[4])
{
    float a = v[0] + v[1], b = v[0] - v[1];
    float c = v[2] + v[3], d = v[2] - v[3];
    v[0] = (a + c) * 0.5f;
    v[1] = (b + d) * 0.5f;
    v[2] = (a - c) * 0.5f;
    v[3] = (b - d) * 0.5f;
}

/* Helper: run 4 input diffusion allpasses inside aux[kOffDiff..] */
static inline float run_diffusers(DspState &s, float x, float amt)
{
    float g = 0.0f + 0.65f * ws_clampf(amt, 0.0f, 1.0f);
    if (g < 0.01f) return x;
    float *base = s.aux + kOffDiff;
    float y = x;
    for (int i = 0; i < 4; ++i) {
        y = ws_allpass(base, kDiffLen[i], s.diff_idx[i], y, g);
        base += kDiffLen[i];
    }
    return y;
}

/* Helper: gentle one-pole damping filter (high s_damp = darker!) */
static inline float damp_lp(float &state, float x, float damp)
{
    float alpha = 1.0f - ws_clampf(damp, WS_DAMP_MIN, WS_DAMP_MAX) * 0.90f;
    state = flush_denorm(state + alpha * (x - state));
    return state;
}

/* Helper: compute current effective feedback gain per line respecting Freeze/Infinite */
static inline float line_fb(const DspState &s, uint32_t i)
{
    float hold = s.s_freeze > s.s_infinite ? s.s_freeze : s.s_infinite;
    if (s.hold_releasing) hold *= s.hold_fade; /* Taper held 1.0 down to normal fb_gain (don't crush loop!) */
    float g = s.fb_gain[i] + hold * (WS_FB_HELD - s.fb_gain[i]);
    if (hold < 0.001f || s.hold_releasing) g = ws_clampf(g, 0.0f, WS_FB_MAX_NORMAL);
    else g = ws_clampf(g, 0.0f, WS_FB_HELD);
    return g;
}

/* Helper: per-sample LFO sine using fast polynomial (no libm call in process!) */
static inline float fast_sin_norm(float phase01)
{
    /* phase01 in [0, 1) -> triangle-shaped smooth sine approximation */
    float p = phase01 - (float)(int)phase01;
    if (p < 0.0f) p += 1.0f;
    float x = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p); /* [-1, 1] tri */
    /* Cubic soften into sine-like wave (THD < 1%, zero transcendental cost) */
    return 0.5f * x * (3.0f - x * x);
}

/* ---- Single-Sample Machine Processors ------------------------------------- */
static inline float proc_room(DspState &s, float x_in)
{
    /* Early reflections packed inside 15-60 ms (ctrl 2) */
    float *er = s.aux + kOffEr;
    er[s.er_write] = x_in;
    float spread_smp = s.ctrl[2] * 0.001f * s.sample_rate;
    float er_sum = 0.0f;
    for (int i = 0; i < 8; ++i) {
        er_sum += kRoomErGain[i] * ws_read_frac(er, kErBufLen, (float)s.er_write - kRoomErFrac[i] * spread_smp);
    }
    if (++s.er_write >= kErBufLen) s.er_write = 0u;
    float er_out = damp_lp(s.er_lp, er_sum * 0.25f, s.ctrl[4] * 0.01f * 0.85f);

    float diff = run_diffusers(s, x_in + er_out * 0.35f, s.ctrl[3] * 0.01f);
    float sz = 0.70f + 0.30f * (s.ctrl[1] * 0.01f);
    float mod_ms = kWsMachines[WS_M_ROOM].mod_depth_ms * (s.s_mod * 0.01f);
    float mod_smp = mod_ms * 0.001f * s.sample_rate;

    /* 8 parallel Freeverb combs (Item 4: hoisted damp coeff) */
    float r_alpha = 1.0f - ws_clampf(s.s_damp * 0.45f, WS_DAMP_MIN, WS_DAMP_MAX) * 0.90f;
    float *base = s.arena;
    float sum = 0.0f;
    for (int i = 0; i < 8; ++i) {
        uint32_t max_len = kRoomComb[i] + 64u;
        float rd = (float)kRoomComb[i] * sz + mod_smp * s.lfo_cos_blk[i];
        float y = ws_read_frac(base, max_len, (float)s.line_idx[i] - rd);
        s.lp[i] = flush_denorm(s.lp[i] + r_alpha * (y - s.lp[i]));
        base[s.line_idx[i]] = flush_denorm(ws_clampf(diff * 0.30f + s.lp[i] * line_fb(s, i), -6.0f, 6.0f));
        if (++s.line_idx[i] >= max_len) s.line_idx[i] = 0u;
        base += max_len;
        sum += y;
    }
    /* 4 series allpasses */
    float *apb = s.aux + kOffExtra;
    float wash = sum * 0.35f;
    for (int i = 0; i < 4; ++i) {
        wash = ws_allpass(apb, kRoomAp[i], s.ap_idx[i], wash, 0.5f);
        apb += kRoomAp[i];
    }
    return er_out * (s.ctrl[0] * 0.01f) * 0.70f + wash * 1.15f;
}

static inline float proc_hall(DspState &s, float x_in)
{
    /* Spread ER 30-120 ms (ctrl 2) */
    float *er = s.aux + kOffEr;
    er[s.er_write] = x_in;
    float spread_smp = s.ctrl[2] * 0.001f * s.sample_rate;
    float er_sum = 0.0f;
    for (int i = 0; i < 12; ++i) {
        er_sum += kHallErGain[i] * ws_read_frac(er, kErBufLen, (float)s.er_write - kHallErFrac[i] * spread_smp);
    }
    if (++s.er_write >= kErBufLen) s.er_write = 0u;
    float er_out = damp_lp(s.er_lp, er_sum * 0.16f, s.ctrl[4] * 0.01f * 0.90f);

    float diff = run_diffusers(s, x_in * 0.75f + er_out * 0.25f, s.ctrl[3] * 0.01f);
    float sz = 0.99f + 0.01f * (s.ctrl[1] * 0.01f);
    float mod_smp = kWsMachines[WS_M_HALL].mod_depth_ms * (s.s_mod * 0.01f) * 0.001f * s.sample_rate;

    /* 8-line Hadamard FDN (Item 4: hoisted damp coeff) */
    float h_alpha = 1.0f - ws_clampf(s.s_damp * 0.80f, WS_DAMP_MIN, WS_DAMP_MAX) * 0.90f;
    float v[8];
    float *base = s.arena;
    for (int i = 0; i < 8; ++i) {
        float rd = (float)kHallLen[i] * sz + mod_smp * s.lfo_cos_blk[i];
        float r = ws_read_frac(base + i * kHallStride, kHallStride, (float)s.line_idx[i] - rd);
        s.lp[i] = flush_denorm(s.lp[i] + h_alpha * (r - s.lp[i]));
        v[i] = s.lp[i] * line_fb(s, i);
    }
    float out_sum = (v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7]) * 0.45f;
    hadamard8(v);
    for (int i = 0; i < 8; ++i) {
        base[i * kHallStride + s.line_idx[i]] = flush_denorm(ws_clampf(v[i] + diff * 0.22f, -6.0f, 6.0f));
        if (++s.line_idx[i] >= kHallStride) s.line_idx[i] = 0u;
    }
    /* Fast, click-free onset ramp with immediate Hall response */
    s.swell_gain += (1.0f - s.swell_gain) * 0.0035f;
    return er_out * (s.ctrl[0] * 0.01f) * 0.25f + out_sum * (0.72f + 0.28f * s.swell_gain) * 1.15f;
}

static inline float proc_plate(DspState &s, float x_in)
{
    /* Reduced mono Dattorro-family plate tank: NO room ER */
    float bw = 0.20f + 0.78f * (s.ctrl[2] * 0.01f); /* Input bandwidth */
    s.in_lp = flush_denorm(s.in_lp + bw * (x_in - s.in_lp));

    /* 4 input diffusion allpasses */
    float *inap = s.aux + kOffDiff;
    float gdiff = 0.25f + 0.50f * (s.ctrl[1] * 0.01f);
    float d = s.in_lp;
    for (int i = 0; i < 4; ++i) {
        d = ws_allpass(inap, kPlateInAp[i], s.diff_idx[i], d, gdiff);
        inap += kPlateInAp[i];
    }

    /* Blocker 6 Q4: Plate mod depth trim 50% = unity (0.6 ms), 100% = 2x (1.2 ms) */
    float mod_smp = kWsMachines[WS_M_PLATE].mod_depth_ms * (s.ctrl[4] / 50.0f) *
                    (s.s_mod * 0.01f) * 0.001f * s.sample_rate;
    float tank_damp = ws_clampf(s.s_damp * 0.55f + s.ctrl[3] * 0.003f, WS_DAMP_MIN, WS_DAMP_MAX);
    float sz = 0.99f + 0.01f * (s.ctrl[0] * 0.01f);

    /* Two cross-fed modulated tank loops (L0->AP0->D0->LP->D1->cross, mirror) */
    float *d0 = s.arena;
    float *d1 = s.arena + 2600u;
    float *d2 = s.arena + 5200u;
    float *d3 = s.arena + 7800u;
    float *ap0 = s.aux + kOffExtra;
    float *ap1 = s.aux + kOffExtra + 800u;

    float o0 = ws_read_frac(d0, 2600u, (float)s.line_idx[0] - (float)kPlateDel[0] * sz + mod_smp * s.lfo_cos_blk[0]);
    float o1 = ws_read_frac(d1, 2600u, (float)s.line_idx[1] - (float)kPlateDel[1] * sz);
    float o2 = ws_read_frac(d2, 2600u, (float)s.line_idx[2] - (float)kPlateDel[2] * sz + mod_smp * s.lfo_cos_blk[4]);
    float o3 = ws_read_frac(d3, 2600u, (float)s.line_idx[3] - (float)kPlateDel[3] * sz);

    /* Item 14: Stable cross-fed mono plate with DC blocker, soft loop guard, and damped copies */
    float p_damp = ws_clampf(tank_damp, 0.25f, WS_DAMP_MAX);
    float fb0 = damp_lp(s.lp[0], o0, p_damp) * line_fb(s, 0);
    float fb2 = damp_lp(s.lp[1], o2, p_damp) * line_fb(s, 2);
    float sum_fb = fb0 + fb2;
    float dc_out = sum_fb - s.dc_x + 0.995f * s.dc_y;
    s.dc_x = sum_fb;
    s.dc_y = flush_denorm(dc_out);
    float dc_trim = 0.5f * (dc_out - sum_fb);
    fb0 = fast_tanh_approx((fb0 + dc_trim) * 0.55f) * 1.45f;
    fb2 = fast_tanh_approx((fb2 + dc_trim) * 0.55f) * 1.45f;

    float tA = ws_allpass(ap0, kPlateAp[0], s.ap_idx[0], d * 0.45f + fb2 * 0.88f, 0.62f);
    float tB = ws_allpass(ap1, kPlateAp[1], s.ap_idx[1], d * 0.45f + fb0 * 0.88f, 0.62f);

    float od1 = damp_lp(s.lp[2], o0, p_damp) * (line_fb(s, 1) * 0.72f);
    float od3 = damp_lp(s.lp[3], o2, p_damp) * (line_fb(s, 3) * 0.72f);
    d0[s.line_idx[0]] = flush_denorm(ws_clampf(tA, -3.0f, 3.0f));
    d1[s.line_idx[1]] = flush_denorm(ws_clampf(od1, -3.0f, 3.0f));
    d2[s.line_idx[2]] = flush_denorm(ws_clampf(tB, -3.0f, 3.0f));
    d3[s.line_idx[3]] = flush_denorm(ws_clampf(od3, -3.0f, 3.0f));
    for (int i = 0; i < 4; ++i) if (++s.line_idx[i] >= 2600u) s.line_idx[i] = 0u;

    /* Light 2-tap early-reflection cue (7.5 ms, 12.5 ms) for immediate Plate pluck onset; tail intact */
    float *er = s.aux + kOffEr;
    er[s.er_write] = x_in;
    float p_er1 = ws_read_frac(er, kErBufLen, (float)s.er_write - 0.0075f * s.sample_rate);
    float p_er2 = ws_read_frac(er, kErBufLen, (float)s.er_write - 0.0125f * s.sample_rate);
    if (++s.er_write >= kErBufLen) s.er_write = 0u;
    float plate_er = (p_er1 * 0.65f + p_er2 * 0.45f) * 0.055f;

    return (o0 + o1 * 0.6f - o2 - o3 * 0.6f) * 0.45f + plate_er;
}

static inline float proc_spring(DspState &s, float x_in)
{
    /* Dispersive allpass approximation (explicitly labelled approximation!) */
    float drive = 1.0f + s.ctrl[3] * 0.025f;
    float driven = fast_tanh_approx(x_in * drive) / (0.6f + 0.4f * drive);
    /* Band-limit input like a physical piezo/transducer spring coil */
    s.in_lp = flush_denorm(s.in_lp + 0.42f * (driven - s.in_lp));

    /* 16-stage dispersive chirp chain */
    float tension = 0.50f + 0.35f * (s.ctrl[1] * 0.01f);
    float chirp = s.in_lp;
    float *apb = s.aux + kOffExtra;
    for (uint32_t i = 0; i < kSpringStages; ++i) {
        chirp = ws_allpass(apb, kSpringApLen[i], s.ap_idx[i], chirp, tension);
        apb += kSpringApLen[i];
    }
    float drip = s.ctrl[0] * 0.01f; /* 0..2.0 */
    float fed = s.in_lp * (1.0f - 0.35f * ws_clampf(drip, 0.0f, 1.0f)) + chirp * drip * 0.65f;

    /* Dual feedback spring tank with strong darkening & vintage flutter */
    float len_sc = 0.96f + 0.04f * (s.ctrl[2] * 0.01f);
    float flutter_ms = (kWsMachines[WS_M_SPRING].mod_depth_ms * (s.s_mod * 0.01f) + s.ctrl[4] * 0.008f);
    float flut_smp = flutter_ms * 0.001f * s.sample_rate;
    float *t0 = s.arena;
    float *t1 = s.arena + 2400u;

    float y0 = ws_read_frac(t0, 2400u, (float)s.line_idx[0] - (float)kSpringTank[0] * len_sc + flut_smp * s.lfo_cos_blk[0]);
    float y1 = ws_read_frac(t1, 2400u, (float)s.line_idx[1] - (float)kSpringTank[1] * len_sc + flut_smp * s.lfo_cos_blk[3]);

    float d0 = damp_lp(s.lp[0], y0, ws_clampf(s.s_damp * 1.15f, WS_DAMP_MIN, WS_DAMP_MAX));
    float d1 = damp_lp(s.lp[1], y1, ws_clampf(s.s_damp * 1.15f, WS_DAMP_MIN, WS_DAMP_MAX));

    t0[s.line_idx[0]] = flush_denorm(ws_clampf(fed * 0.55f + (d0 * 0.72f + d1 * 0.28f) * line_fb(s, 0), -6.0f, 6.0f));
    t1[s.line_idx[1]] = flush_denorm(ws_clampf(fed * 0.45f + (d1 * 0.72f - d0 * 0.28f) * line_fb(s, 1), -6.0f, 6.0f));
    if (++s.line_idx[0] >= 2400u) s.line_idx[0] = 0u;
    if (++s.line_idx[1] >= 2400u) s.line_idx[1] = 0u;

    return (y0 + y1) * 0.55f + chirp * 0.15f * drip;
}

static inline float proc_fdn6(DspState &s, float x_in, const uint32_t lens[6], float diff_amt,
                              float mod_ms, float damp_scale, float er_amt, float body_scale)
{
    float er_out = 0.0f;
    if (er_amt > 0.001f) {
        float *er = s.aux + kOffEr;
        er[s.er_write] = x_in;
        er_out = (ws_read_frac(er, kErBufLen, (float)s.er_write - 720.0f) +
                  ws_read_frac(er, kErBufLen, (float)s.er_write - 1680.0f) * 0.7f) * 0.5f * er_amt;
        if (++s.er_write >= kErBufLen) s.er_write = 0u;
    }
    float diff = run_diffusers(s, x_in + er_out * 0.3f, diff_amt);
    float mod_smp = mod_ms * 0.001f * s.sample_rate;
    static constexpr uint32_t kStride = 3200u;

    float f_alpha = 1.0f - ws_clampf(s.s_damp * damp_scale, WS_DAMP_MIN, WS_DAMP_MAX) * 0.90f;
    float v[6];
    float *base = s.arena;
    for (int i = 0; i < 6; ++i) {
        float rd = (float)lens[i] + mod_smp * s.lfo_cos_blk[i];
        float r = ws_read_frac(base + i * kStride, kStride, (float)s.line_idx[i] - rd);
        s.lp[i] = flush_denorm(s.lp[i] + f_alpha * (r - s.lp[i]));
        v[i] = s.lp[i] * line_fb(s, i);
    }
    float out_sum = (v[0] - v[1] + v[2] - v[3] + v[4] - v[5]) * 0.45f * body_scale;
    householder6(v);
    for (int i = 0; i < 6; ++i) {
        base[i * kStride + s.line_idx[i]] = flush_denorm(ws_clampf(v[i] + diff * 0.25f, -6.0f, 6.0f));
        if (++s.line_idx[i] >= kStride) s.line_idx[i] = 0u;
    }
    return out_sum + er_out * 0.35f;
}

static inline float proc_swell(DspState &s, float x_in)
{
    /* Item 6: Smooth 2-pole bell envelope (rounded crest, release coupled to Decay, zero sawtooth!) */
    float ax = x_in < 0.0f ? -x_in : x_in;
    float sens = 0.004f + 0.06f * (1.0f - s.ctrl[1] * 0.01f);
    float atk_ms = ws_clampf(s.ctrl[0], 50.0f, 2000.0f);
    float rel_ms = ws_clampf(s.params[WS_P_DECAY] * 0.70f, 400.0f, 8000.0f);
    float hold_dec = 1.0f - (1.0f / (atk_ms * 0.00090f * s.sample_rate + 1.0f));
    if (ax > sens) s.env = 1.0f;
    else s.env *= hold_dec;

    float atk_c = 1.0f / (atk_ms * 0.00045f * s.sample_rate + 1.0f);
    float rel_c = 1.0f / (rel_ms * 0.00050f * s.sample_rate + 1.0f);
    float c1 = (s.env > s.bell_env1) ? atk_c : rel_c;
    s.bell_env1 += (s.env - s.bell_env1) * c1;
    float c2 = (s.bell_env1 > s.bell_env2) ? atk_c : rel_c;
    s.bell_env2 += (s.bell_env1 - s.bell_env2) * c2;
    s.swell_gain = s.bell_env2;

    float shape = s.ctrl[2] * 0.01f;
    float shaped = s.bell_env2 * (1.0f - 0.55f * shape) + (s.bell_env2 * s.bell_env2) * (0.55f * shape);
    float mod_ms = kWsMachines[WS_M_SWELL].mod_depth_ms * (s.s_mod * 0.01f);
    float wash = proc_fdn6(s, x_in, kSwellLen, s.ctrl[3] * 0.01f, mod_ms, 0.85f, s.ctrl[4] * 0.01f, 1.15f);
    return wash * (0.04f + 0.96f * shaped);
}

static inline float proc_bloom(DspState &s, float x_in)
{
    /* Item 7: Smooth 2-pole bell envelope (rounded crest, release coupled to Decay, zero sawtooth!) */
    float bloom_ms = ws_clampf(s.ctrl[0], 100.0f, 3000.0f);
    float rel_ms = ws_clampf(s.params[WS_P_DECAY] * 0.75f, 500.0f, 9000.0f);
    float hold_dec = 1.0f - (1.0f / (bloom_ms * 0.00095f * s.sample_rate + 1.0f));
    float ax = x_in < 0.0f ? -x_in : x_in;
    if (ax > 0.005f) s.env = 1.0f;
    else s.env *= hold_dec;

    float atk_c = 1.0f / (bloom_ms * 0.00048f * s.sample_rate + 1.0f);
    float rel_c = 1.0f / (rel_ms * 0.00050f * s.sample_rate + 1.0f);
    float c1 = (s.env > s.bell_env1) ? atk_c : rel_c;
    s.bell_env1 += (s.env - s.bell_env1) * c1;
    float c2 = (s.bell_env1 > s.bell_env2) ? atk_c : rel_c;
    s.bell_env2 += (s.bell_env1 - s.bell_env2) * c2;
    s.swell_gain = s.bell_env2;

    /* Blocker 6 Q4: Bloom mod trim 50% = unity (1.2 ms), 100% = 2x (2.4 ms) */
    float mod_ms = kWsMachines[WS_M_BLOOM].mod_depth_ms * (s.ctrl[4] / 50.0f) * (s.s_mod * 0.01f);
    float body = 0.65f + 0.70f * (s.ctrl[2] * 0.01f);
    float wash = proc_fdn6(s, x_in, kBloomLen, s.ctrl[1] * 0.01f, mod_ms, 0.85f, s.ctrl[3] * 0.01f, body);
    return wash * (0.04f + 0.96f * s.bell_env2);
}

static inline float proc_cloud(DspState &s, float x_in)
{
    /* Massive 8-line FDN sized for 50.0 s @ Guard 3 g <= 0.98! */
    float swell_ms = ws_clampf(s.ctrl[0], 100.0f, 3000.0f);
    float atk_c = 1.0f / (swell_ms * 0.00050f * s.sample_rate + 1.0f);
    float ax = x_in < 0.0f ? -x_in : x_in;
    if (ax > 0.005f) s.env = 1.0f;
    else s.env *= 0.99995f;
    if (s.env > 0.20f) s.swell_gain += (1.0f - s.swell_gain) * atk_c;
    else s.swell_gain *= 0.99990f;

    /* Light 2-tap early-reflection cue (8.0 ms, 13.5 ms) blended gently into wet output; full tail intact */
    float *er = s.aux + kOffEr;
    er[s.er_write] = x_in;
    float er_early = (ws_read_frac(er, kErBufLen, (float)s.er_write - 0.0080f * s.sample_rate) * 0.65f +
                      ws_read_frac(er, kErBufLen, (float)s.er_write - 0.0135f * s.sample_rate) * 0.45f) *
                     (0.55f + 0.45f * (s.ctrl[3] * 0.01f)) * 0.025f;
    float er_out = (s.ctrl[3] > 0.5f)
        ? ws_read_frac(er, kErBufLen, (float)s.er_write - 1400.0f) * (s.ctrl[3] * 0.01f) * 0.2f
        : 0.0f;
    if (++s.er_write >= kErBufLen) s.er_write = 0u;

    float diff = run_diffusers(s, (x_in + er_out) * (0.03f + 0.97f * s.swell_gain), s.ctrl[1] * 0.01f);
    /* Blocker 6 Q4: Cloud mod trim 50% = unity (1.5 ms), 100% = 2x (3.0 ms = 144 smp) */
    float mod_smp = kWsMachines[WS_M_CLOUD].mod_depth_ms * (s.ctrl[4] / 50.0f) *
                    (s.s_mod * 0.01f) * 0.001f * s.sample_rate;
    if (mod_smp > 160.0f) mod_smp = 160.0f;

    float c_alpha = 1.0f - ws_clampf(s.s_damp * 0.85f, WS_DAMP_MIN, WS_DAMP_MAX) * 0.90f;
    float v[8];
    float *base = s.arena;
    for (int i = 0; i < 8; ++i) {
        float rd = (float)kCloudLen[i] + mod_smp * s.lfo_cos_blk[i];
        float r = ws_read_frac(base + i * kCloudStride, kCloudStride, (float)s.line_idx[i] - rd);
        s.lp[i] = flush_denorm(s.lp[i] + c_alpha * (r - s.lp[i]));
        v[i] = s.lp[i] * line_fb(s, i);
    }
    float out_sum = (v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7]) * 0.42f;
    hadamard8(v);
    float density = 0.65f + 0.70f * (s.ctrl[2] * 0.01f);
    for (int i = 0; i < 8; ++i) {
        base[i * kCloudStride + s.line_idx[i]] = flush_denorm(ws_clampf(v[i] + diff * 0.22f, -6.0f, 6.0f));
        if (++s.line_idx[i] >= kCloudStride) s.line_idx[i] = 0u;
    }
    return out_sum * density + er_early;
}

static inline float proc_chorale(DspState &s, float x_in)
{
    /* Dark vocal-formant FDN (§8.10 darkest spectral centroid) */
    float mod_ms = kWsMachines[WS_M_CHORALE].mod_depth_ms * (s.s_mod * 0.01f);
    float wash = proc_fdn6(s, x_in, kChoraleLen, s.ctrl[4] * 0.01f, mod_ms, 1.15f, 0.10f, 1.15f);

    /* Dual-pole resonant formant approximation (A-O-U-E-I morph via Vowel shape + Formant rate) */
    float rate_hz = 0.05f + 1.2f * (s.ctrl[3] * 0.01f);
    s.lfo2_phase += rate_hz / s.sample_rate;
    if (s.lfo2_phase >= 1.0f) s.lfo2_phase -= 1.0f;

    float vpos = ws_clampf(s.ctrl[2] * 0.01f + 0.20f * fast_sin_norm(s.lfo2_phase), 0.0f, 1.0f);
    /* Formant 1 (280..750 Hz), Formant 2 (700..1900 Hz) */
    float f1 = 280.0f + vpos * 470.0f;
    float f2 = 700.0f + (1.0f - vpos) * 1100.0f;
    float res = 0.08f + 0.14f * (s.ctrl[1] * 0.01f);

    /* Lightweight 1-pole-pair bandpass approximation in extra/lp slots */
    float c1 = 2.0f * RESONA_PI * f1 / s.sample_rate;
    float c2 = 2.0f * RESONA_PI * f2 / s.sample_rate;
    s.lp[6] = flush_denorm(s.lp[6] + c1 * (wash - s.lp[6]));
    s.lp[7] = flush_denorm(s.lp[7] + c2 * (wash - s.lp[7]));
    float bp1 = s.lp[6] * (1.0f + res * 3.0f);
    float bp2 = (s.lp[7] - s.lp[6]) * (0.8f + res * 2.5f);
    float formant = (bp1 + bp2) * 0.72f;
    float vamt = s.ctrl[0] * 0.01f;
    return wash * (1.0f - vamt * 0.65f) + formant * vamt;
}

static inline float proc_shimmer(DspState &s, float x_in)
{
    /* Pitch-shifted feedback FDN (§8.10 brightest spectral centroid!)
     * Part A-1: hoisted resona_exp2f to dsp_update_coeffs; grain_smp derived from sample_rate. */
    s.s_pitch_ratio += (s.shimmer_target_ratio - s.s_pitch_ratio) * s.c_choice; /* 8 ms click smooth! */

    /* Dual-grain Hann-windowed pitch shifter inside aux[kOffSpec..] */
    float *sb = s.aux + kOffSpec;
    float sh_amt = s.ctrl[1] * 0.01f;
    float sh_fb  = s.ctrl[2] * 0.01f;
    float grain_smp = s.shimmer_grain_smp;

    float step = (1.0f - s.s_pitch_ratio) * s.shimmer_inv_grain;
    s.sh_phase += step;
    s.sh_phase -= (float)(int)s.sh_phase;
    if (s.sh_phase < 0.0f) s.sh_phase += 1.0f;
    float ph2 = s.sh_phase + 0.5f;
    if (ph2 >= 1.0f) ph2 -= 1.0f;
    /* Smooth triangular window (Hann-like, zero libm) */
    float w1 = s.sh_phase < 0.5f ? (2.0f * s.sh_phase) : (2.0f - 2.0f * s.sh_phase);
    float w2 = ph2 < 0.5f ? (2.0f * ph2) : (2.0f - 2.0f * ph2);
    float shifted = w1 * ws_read_frac(sb, kShimmerBufLen, (float)s.spec_write - s.sh_phase * grain_smp) +
                    w2 * ws_read_frac(sb, kShimmerBufLen, (float)s.spec_write - ph2 * grain_smp);
    /* Brightness trim */
    float br = 0.25f + 0.72f * (s.ctrl[4] * 0.01f);
    s.sh_lp = flush_denorm(s.sh_lp + br * (shifted - s.sh_lp));

    float mod_ms = kWsMachines[WS_M_SHIMMER].mod_depth_ms * (s.s_mod * 0.01f);
    float wash = proc_fdn6(s, x_in + s.sh_lp * sh_fb * 0.42f, kShimmerLen, s.ctrl[3] * 0.01f, mod_ms, 0.50f, 0.05f, 1.10f);
    sb[s.spec_write] = flush_denorm(ws_clampf(wash + x_in * 0.35f, -6.0f, 6.0f));
    if (++s.spec_write >= kShimmerBufLen) s.spec_write = 0u;

    return wash * (1.0f - sh_amt * 0.25f) + s.sh_lp * sh_amt * 0.85f;
}

static inline float proc_magneto(DspState &s, float x_in)
{
    /* Multi-head tape echo (2-4 heads across up to 1.5s inside arena!) */
    static constexpr uint32_t kTapeLen = 73728u; /* 1.536 s */
    float max_ms = ws_clampf(s.params[WS_P_DECAY], 200.0f, 1500.0f);
    float spacing = 0.35f + 0.65f * (s.ctrl[0] * 0.01f);
    int heads = (int)(ws_clampf(s.ctrl[2], 2.0f, 4.0f) + 0.5f);
    float wow_ms = (s.ctrl[4] * 0.008f) + kWsMachines[WS_M_MAGNETO].mod_depth_ms * (s.s_mod * 0.01f);
    float wow_smp = wow_ms * 0.001f * s.sample_rate * s.lfo_cos_blk[0];

    float sum = 0.0f;
    float norm = 0.0f;
    float base_delay = max_ms * spacing * 0.001f * s.sample_rate * s.mag_inv_heads;
    for (int h = 0; h < 4; ++h) {
        float tg = (h < heads) ? 1.0f : 0.0f;
        s.s_head_gains[h] += (tg - s.s_head_gains[h]) * s.c_choice; /* 8 ms smooth */
        if (s.s_head_gains[h] > 0.001f) {
            float delay_smp = base_delay * (float)(h + 1) + wow_smp;
            if (delay_smp < 24.0f) delay_smp = 24.0f;
            if (delay_smp > (float)(kTapeLen - 64u)) delay_smp = (float)(kTapeLen - 64u);
            sum += s.s_head_gains[h] * ws_read_frac(s.arena, kTapeLen, (float)s.line_idx[0] - delay_smp);
            norm += s.s_head_gains[h];
        }
    }
    if (norm > 0.1f) sum /= (norm * 0.72f);

    /* Strong darkening tape head LP + soft saturation */
    float damped = damp_lp(s.lp[0], sum, ws_clampf(s.s_damp * 1.15f, WS_DAMP_MIN, WS_DAMP_MAX));
    float drive = 1.0f + s.ctrl[3] * 0.025f;
    float sat = fast_tanh_approx(damped * drive) * s.mag_inv_drive;

    float hold = s.s_freeze > s.s_infinite ? s.s_freeze : s.s_infinite;
    if (s.hold_releasing) hold *= s.hold_fade;
    float fb = s.fb_gain[0] + hold * (WS_FB_HELD - s.fb_gain[0]);
    fb = (hold < 0.001f || s.hold_releasing) ? ws_clampf(fb, 0.0f, WS_FB_MAX_NORMAL) : ws_clampf(fb, 0.0f, WS_FB_HELD);
    float in_eff = x_in * s.s_feed_gate;

    s.arena[s.line_idx[0]] = flush_denorm(ws_clampf(in_eff + sat * fb, -6.0f, 6.0f));
    if (++s.line_idx[0] >= kTapeLen) s.line_idx[0] = 0u;

    /* Subtle diffusion smear on tape output */
    return run_diffusers(s, sat, 0.25f);
}

static inline float proc_nonlinear(DspState &s, float x_in)
{
    /* 4-line dense wash + 3-mode envelope shaper (Gated / Reverse / Swell) */
    float diff = run_diffusers(s, x_in, s.ctrl[2] * 0.01f);
    float mod_smp = kWsMachines[WS_M_NONLINEAR].mod_depth_ms * (s.s_mod * 0.01f) * 0.001f * s.sample_rate;
    static constexpr uint32_t kStride = 2048u;
    float v[4];
    for (int i = 0; i < 4; ++i) {
        float rd = (float)kNonlinLen[i] + mod_smp * s.lfo_cos_blk[i * 2];
        v[i] = ws_read_frac(s.arena + i * kStride, kStride, (float)s.line_idx[i] - rd);
        v[i] = damp_lp(s.lp[i], v[i], s.s_damp * 0.85f) * line_fb(s, i);
    }
    float wash = (v[0] - v[1] + v[2] - v[3]) * 0.55f;
    hadamard4(v);
    for (int i = 0; i < 4; ++i) {
        s.arena[i * kStride + s.line_idx[i]] = flush_denorm(ws_clampf(v[i] + diff * 0.35f, -6.0f, 6.0f));
        if (++s.line_idx[i] >= kStride) s.line_idx[i] = 0u;
    }

    int shape = (int)(ws_clampf(s.ctrl[0], 0.0f, 2.0f) + 0.5f);
    for (int i = 0; i < 3; ++i) {
        float t = (i == shape) ? 1.0f : 0.0f;
        s.s_shape_mix[i] += (t - s.s_shape_mix[i]) * s.c_choice; /* 8 ms smooth */
    }

    /* Gated */
    float ax = wash < 0.0f ? -wash : wash;
    s.env = ax > s.env ? ax : (s.env * 0.9992f);
    float thresh = 0.002f + 0.08f * (s.ctrl[4] * 0.01f);
    float gate_t = (s.env > thresh) ? 1.0f : 0.0f;
    float gc = gate_t > s.gate_gain ? 0.01f : s.nonlin_gc_rel;
    s.gate_gain += (gate_t - s.gate_gain) * gc;
    float y_gated = wash * s.gate_gain;

    /* Reverse grain buffer (Part A-1: hoisted win/inv_win, counter wrap eliminates % win) */
    float *rb = s.aux + kOffSpec;
    rb[s.spec_write] = flush_denorm(wash);
    uint32_t win = s.nonlin_win;
    uint32_t rcnt = s.rev_count;
    if (rcnt >= win) rcnt = 0u;
    float rpos = (float)s.spec_write - (float)(win - rcnt);
    float y_rev = ws_read_frac(rb, kNonlinRevLen, rpos);
    float ph = (float)rcnt * s.nonlin_inv_win;
    y_rev *= ph < 0.1f ? (ph * 10.0f) : (ph > 0.9f ? ((1.0f - ph) * 10.0f) : 1.0f);
    if (++s.spec_write >= kNonlinRevLen) s.spec_write = 0u;
    if (++rcnt >= win) rcnt = 0u;
    s.rev_count = rcnt;

    /* Swell */
    s.swell_gain += ((s.env > 0.005f ? 1.0f : 0.0f) - s.swell_gain) * s.nonlin_sw_atk;
    float y_swell = wash * s.swell_gain;

    return y_gated * s.s_shape_mix[0] + y_rev * s.s_shape_mix[1] + y_swell * s.s_shape_mix[2] +
           diff * (s.ctrl[3] * 0.01f) * 0.15f;
}

static inline float proc_reflections(DspState &s, float x_in)
{
    /* 16-tap discrete wall cluster inside s.arena (kReflBufLen = 24,576 = 512 ms @ 48 kHz,
     * fixing the 128 ms aux kErBufLen clamp with 0 B extra RAM), FIXED mod (MOD knob dimmed!) */
    float *er = s.arena;
    er[s.line_idx[0]] = x_in;

    float decay_ms = ws_clampf(s.params[WS_P_DECAY], 133.0f, 400.0f);
    float dist_ms  = 2.0f + 45.0f * (s.ctrl[1] * 0.01f);
    float spread_ms = decay_ms * (0.35f + 0.65f * (s.ctrl[2] * 0.01f));
    float dist_smp = dist_ms * 0.001f * s.sample_rate;
    float spr_smp  = spread_ms * 0.001f * s.sample_rate;

    float sum = 0.0f;
    for (int i = 0; i < 16; ++i) {
        float rd = dist_smp + kReflFrac[i] * spr_smp;
        if (rd > (float)(kReflBufLen - 4u)) rd = (float)(kReflBufLen - 4u);
        sum += kReflGain[i] * ws_read_frac(er, kReflBufLen, (float)s.line_idx[0] - rd);
    }
    if (++s.line_idx[0] >= kReflBufLen) s.line_idx[0] = 0u;

    float damp = ws_clampf(s.s_damp * 0.50f + s.ctrl[3] * 0.0045f, WS_DAMP_MIN, WS_DAMP_MAX);
    float out = damp_lp(s.er_lp, sum * 0.30f, damp);
    out = run_diffusers(s, out, s.ctrl[4] * 0.01f * 0.65f);
    return out * (s.ctrl[0] * 0.01f) * 1.15f;
}

/* ---- Block Audio Process -------------------------------------------------- */
static inline void dsp_process(DspState &s, const float *in, float *out, uint32_t frames)
{
    if (!in || !out) return;
    s.process_calls++;
    /* Tank arena and aux scratch are required; missing pre-delay falls back to 0 ms only. */
    if (!s.arena || !s.aux) {
        for (uint32_t i = 0; i < frames; ++i) out[i] = in[i]; /* never silence dry */
        return;
    }

    const ws_machine_spec &ms = kWsMachines[s.machine];
    float trim = s.use_trim_override ? s.wet_trim_override[s.machine] : kCalibratedWetTrim[s.machine];
    float lfo_inc = ms.mod_fixed ? 0.0f : (ms.mod_rate_hz / s.sample_rate);
    float target_pd_smp = s.params[WS_P_PREDELAY] * 0.001f * s.sample_rate;
    float t_on     = (s.packed_state & WS_STATE_REVERB_ON) ? 1.0f : 0.0f;
    float t_freeze = (s.packed_state & WS_STATE_FREEZE)    ? 1.0f : 0.0f;
    float t_inf    = (s.packed_state & WS_STATE_INFINITE)  ? 1.0f : 0.0f;

    /* Item 4: Cache LFO sines once per block (cuts LFO math 64x with negligible phase error). */
    for (int li = 0; li < 8; ++li) {
        s.lfo_cos_blk[li] = fast_sin_norm(s.lfo_phase + (float)li * 0.125f);
    }

    /* Bounded incremental clear on init / machine switch / hold release: <= kClearChunkFloats/block.
     * Item 5 Option A: old decayed wet tail continues playing seamlessly during tank clear! */
    int clearing = (s.clear_pd_pos < s.clear_pd_end) ||
                   (s.clear_arena_pos < s.clear_arena_end) ||
                   (s.clear_aux_pos < s.clear_aux_end);
    if (clearing) {
        uint32_t budget = kClearChunkFloats;
        uint32_t cleared = 0u;
        while (budget > 0u && s.clear_pd_pos < s.clear_pd_end) {
            s.predelay_buf[s.clear_pd_pos++] = 0.0f;
            budget--; cleared++;
        }
        while (budget > 0u && s.clear_arena_pos < s.clear_arena_end) {
            s.arena[s.clear_arena_pos++] = 0.0f;
            budget--; cleared++;
        }
        while (budget > 0u && s.clear_aux_pos < s.clear_aux_end) {
            s.aux[s.clear_aux_pos++] = 0.0f;
            budget--; cleared++;
        }
        if (cleared > s.max_clear_per_block) s.max_clear_per_block = cleared;
        for (uint32_t i = 0; i < frames; ++i) {
            float dry = in[i];
            if (!(dry == dry)) dry = 0.0f;
            s.s_mix          += (s.params[WS_P_MIX]  - s.s_mix)          * s.c_cont;
            s.s_damp         += (s.target_damp       - s.s_damp)         * s.c_cont;
            s.s_predelay_smp += (target_pd_smp       - s.s_predelay_smp) * s.c_cont;
            s.s_mod          += (s.params[WS_P_MOD]  - s.s_mod)          * s.c_cont;
            s.s_reverb_on    += (t_on                - s.s_reverb_on)    * s.c_hold;
            s.s_freeze       += (t_freeze            - s.s_freeze)       * s.c_hold;
            s.s_infinite     += (t_inf               - s.s_infinite)     * s.c_hold;
            if (s.predelay_buf && s.clear_pd_pos >= s.clear_pd_end) {
                s.predelay_buf[s.pd_write] = flush_denorm(dry * (1.0f - s.s_freeze));
                if (++s.pd_write >= kPreDelaySamples) s.pd_write = 0u;
            }
            float old_t = 0.0f;
            if (s.tail_active && s.hist) {
                float raw_t = s.hist[s.tail_read];
                s.tail_read = (s.tail_read + kHistSamples - 1u) & kHistMask;
                s.tail_lp = flush_denorm(s.tail_lp + 0.18f * (raw_t - s.tail_lp));
                float u = 1.0f - ((float)s.tail_pos / (float)(s.tail_len > 0u ? s.tail_len : 1u));
                old_t = s.tail_lp * ws_smoothstep(u);
                if (++s.tail_pos >= s.tail_len) s.tail_active = 0u;
            }
            if (s.switch_env > 0.0f) {
                old_t += s.switch_bridge * ws_smoothstep(s.switch_env);
                s.switch_env -= 1.0f / (0.025f * s.sample_rate);
                if (s.switch_env < 0.0f) { s.switch_env = 0.0f; s.switch_bridge = 0.0f; }
            }
            s.last_wet = flush_denorm(old_t);
            float dry_g = 1.0f, wet_g = 0.0f;
            ws_mix_gains(s.s_mix, 1.0f, &dry_g, &wet_g);
            wet_g *= s.s_reverb_on;
            float dry_eff = dry_g + (1.0f - s.s_reverb_on) * (1.0f - dry_g);
            s.lim_gr *= s.lim_gr_decay;
            s.lfo_phase += lfo_inc;
            if (s.lfo_phase >= 1.0f) s.lfo_phase -= 1.0f;
            out[i] = flush_denorm(dry * dry_eff + old_t * wet_g);
        }
        return;
    }

    /* Item 5: Skip heavy PSRAM proc_*() when Reverb is OFF and tank is already silent/cleared. */
    if (t_on < 0.5f && !s.hold_releasing && s.tank_silent) {
        for (uint32_t i = 0; i < frames; ++i) {
            float dry = in[i];
            if (!(dry == dry)) dry = 0.0f;
            s.s_mix          += (s.params[WS_P_MIX]  - s.s_mix)          * s.c_cont;
            s.s_damp         += (s.target_damp       - s.s_damp)         * s.c_cont;
            s.s_predelay_smp += (target_pd_smp       - s.s_predelay_smp) * s.c_cont;
            s.s_mod          += (s.params[WS_P_MOD]  - s.s_mod)          * s.c_cont;
            s.s_reverb_on     = 0.0f;
            s.s_freeze        = 0.0f;
            s.s_infinite      = 0.0f;
            s.lim_gr         *= s.lim_gr_decay;
            s.lfo_phase      += lfo_inc;
            if (s.lfo_phase >= 1.0f) s.lfo_phase -= 1.0f;
            out[i] = flush_denorm(dry);
        }
        return;
    }

    for (uint32_t i = 0; i < frames; ++i) {
        float dry = in[i];
        if (!(dry == dry)) dry = 0.0f; /* safety: never propagate NaN */

        /* Guard 6: smooth continuous controls & hold flags */
        s.s_mix          += (s.params[WS_P_MIX]  - s.s_mix)          * s.c_cont;
        s.s_damp         += (s.target_damp       - s.s_damp)         * s.c_cont;
        s.s_predelay_smp += (target_pd_smp       - s.s_predelay_smp) * s.c_cont;
        s.s_mod          += (s.params[WS_P_MOD]  - s.s_mod)          * s.c_cont;
        s.s_reverb_on    += (t_on                - s.s_reverb_on)    * s.c_hold;
        s.s_freeze       += (t_freeze            - s.s_freeze)       * s.c_hold;
        s.s_infinite     += (t_inf               - s.s_infinite)     * s.c_hold;

        /* Pre-delay (Item 4: skip PSRAM write when pre-delay is 0 ms and settled). */
        float t_feed = (s.hold_releasing || t_on < 0.5f) ? 0.0f : (1.0f - t_freeze);
        s.s_feed_gate += (t_feed - s.s_feed_gate) * s.c_hold;
        float wet_feed = dry * s.s_feed_gate;
        float pd_out = wet_feed;
        if (s.predelay_buf && (s.s_predelay_smp >= 1.0f || target_pd_smp >= 1.0f)) {
            s.predelay_buf[s.pd_write] = flush_denorm(wet_feed);
            float pd_rd = (float)s.pd_write - s.s_predelay_smp;
            pd_out = s.s_predelay_smp < 1.0f
                     ? wet_feed
                     : ws_read_frac(s.predelay_buf, kPreDelaySamples, pd_rd);
            if (++s.pd_write >= kPreDelaySamples) s.pd_write = 0u;
        }

        /* Run selected machine */
        float wet = 0.0f;
        switch (s.machine) {
            case WS_M_ROOM:        wet = proc_room(s, pd_out); break;
            case WS_M_HALL:        wet = proc_hall(s, pd_out); break;
            case WS_M_PLATE:       wet = proc_plate(s, pd_out); break;
            case WS_M_SPRING:      wet = proc_spring(s, pd_out); break;
            case WS_M_SWELL:       wet = proc_swell(s, pd_out); break;
            case WS_M_BLOOM:       wet = proc_bloom(s, pd_out); break;
            case WS_M_CLOUD:       wet = proc_cloud(s, pd_out); break;
            case WS_M_CHORALE:     wet = proc_chorale(s, pd_out); break;
            case WS_M_SHIMMER:     wet = proc_shimmer(s, pd_out); break;
            case WS_M_MAGNETO:     wet = proc_magneto(s, pd_out); break;
            case WS_M_NONLINEAR:   wet = proc_nonlinear(s, pd_out); break;
            case WS_M_REFLECTIONS: wet = proc_reflections(s, pd_out); break;
            default:               wet = proc_room(s, pd_out); break;
        }
        s.tank_silent = 0u;

        /* Advance global phase accumulator (keeps running across machine switches!) */
        s.lfo_phase += lfo_inc;
        if (s.lfo_phase >= 1.0f) s.lfo_phase -= 1.0f;

        /* Guard 6: 50 ms smoothstep wet fade-in on machine switch */
        if (s.fading) {
            float g = (float)s.fade_pos / (float)(s.fade_len > 0u ? s.fade_len : 1u);
            wet *= ws_smoothstep(g);
            if (++s.fade_pos >= s.fade_len) s.fading = 0;
        }

        /* Items 9 & 17: smooth zero-slope dynamic wet fade-to-silence on release & click-free fade-in on engage */
        float env_wet = ws_smoothstep(s.hold_fade);
        if (s.hold_releasing) {
            s.hold_fade -= s.hold_fade_step;
            if (s.hold_fade <= 0.0f) {
                s.hold_fade = 0.0f;
                env_wet = 0.0f;
                s.hold_releasing = 0u;
                s.s_freeze = 0.0f;
                s.s_infinite = 0.0f;
                dsp_begin_tank_clear(s);
                if (t_on < 0.5f) {
                    s.s_reverb_on = 0.0f;
                    s.s_feed_gate = 0.0f;
                    out[i] = flush_denorm(dry);
                    for (uint32_t j = i + 1u; j < frames; ++j) {
                        float d2 = in[j];
                        if (!(d2 == d2)) d2 = 0.0f;
                        out[j] = flush_denorm(d2);
                    }
                    return;
                }
                /* Reverb stays ON (Freeze/Infinite finished releasing): zero remaining wet in this
                 * block without running proc_*() on the uncleared tank or polluting s.lp[]. */
                s.hold_fade_step = 1.0f / (0.045f * s.sample_rate);
                s.s_feed_gate = 0.0f;
                for (uint32_t j = i; j < frames; ++j) {
                    float d2 = in[j];
                    if (!(d2 == d2)) d2 = 0.0f;
                    s.s_mix += (s.params[WS_P_MIX] - s.s_mix) * s.c_cont;
                    float dg = 1.0f, wg = 0.0f;
                    ws_mix_gains(s.s_mix, 1.0f, &dg, &wg);
                    out[j] = flush_denorm(d2 * dg);
                }
                return;
            } else {
                env_wet = ws_smoothstep(s.hold_fade);
            }
        } else if (s.hold_fade < 1.0f && t_on >= 0.5f) {
            s.hold_fade += s.hold_fade_step;
            if (s.hold_fade > 1.0f) s.hold_fade = 1.0f;
            env_wet = ws_smoothstep(s.hold_fade);
        }

        /* Items 3 & 8: Apply calibrated wet trim FIRST so limiter operates in true ±1.0 units across all 12 machines */
        wet *= trim * env_wet;

        /* Guard 2: wet bound ±2.0 soft (dry untouched!) */
        wet = ws_soft_bound_wet(wet, &s.wet_bound_hits);

        float aw_pre = wet < 0.0f ? -wet : wet;
        if (aw_pre > s.wet_peak_pre) s.wet_peak_pre = aw_pre;

        /* Dynamic wet-path limiter (default OFF 95%/70%; ~250ms hold + ~600ms release for Hit meter) */
        if (s.lim_gr_hold_smp > 0u) s.lim_gr_hold_smp--;
        else s.lim_gr *= s.lim_gr_decay;
        float prev_gr = s.lim_gr;
        wet = ws_wet_limiter(wet, s.limiter_enabled, s.lim_ceiling_lin, s.lim_knee,
                             &s.limiter_hits, &s.clip_over_95_hits, &s.lim_gr);
        if (s.lim_gr > prev_gr) s.lim_gr_hold_smp = (uint32_t)(0.250f * s.sample_rate);

        /* Item 5: record wet history & blend click-free tail (seeded from last wet sample + smoothstep fade-out) */
        if (s.hist && !s.tail_active) {
            s.hist[s.hist_write] = flush_denorm(wet);
            s.hist_write = (s.hist_write + 1u) & kHistMask;
        } else if (s.tail_active && s.hist) {
            float raw_t = s.hist[s.tail_read];
            s.tail_read = (s.tail_read + kHistSamples - 1u) & kHistMask;
            s.tail_lp = flush_denorm(s.tail_lp + 0.18f * (raw_t - s.tail_lp));
            float u = 1.0f - ((float)s.tail_pos / (float)(s.tail_len > 0u ? s.tail_len : 1u));
            wet += s.tail_lp * ws_smoothstep(u);
            if (++s.tail_pos >= s.tail_len) s.tail_active = 0u;
        }
        if (s.switch_env > 0.0f) {
            wet += s.switch_bridge * ws_smoothstep(s.switch_env);
            s.switch_env -= 1.0f / (0.025f * s.sample_rate);
            if (s.switch_env < 0.0f) { s.switch_env = 0.0f; s.switch_bridge = 0.0f; }
        }
        s.last_wet = flush_denorm(wet);

        /* Truthful post-limiter peak tracking */
        float aw = wet < 0.0f ? -wet : wet;
        if (aw > s.wet_peak) s.wet_peak = aw;

        /* Blocker 6 Q1: mix knob travel law (trim already applied above, pass 1.0f) */
        float dry_g = 1.0f, wet_g = 0.0f;
        ws_mix_gains(s.s_mix, 1.0f, &dry_g, &wet_g);
        if (!s.hold_releasing && t_on >= 0.5f) wet_g *= s.s_reverb_on;
        /* Item 13: Freeze ON keeps dry signal at unity (1.0) even when Mix > 75% (e.g. Mix 100%)! */
        float dry_rev_blend = (t_on < 0.5f && s.hold_releasing) ? (1.0f - env_wet) : (1.0f - s.s_reverb_on);
        float dry_force_unity = (s.s_freeze > dry_rev_blend) ? s.s_freeze : dry_rev_blend;
        float dry_eff = dry_g + dry_force_unity * (1.0f - dry_g);

        out[i] = flush_denorm(dry * dry_eff + wet * wet_g);
    }
}

} /* namespace widesky */

#endif /* WIDESKY_DSP_CORE_H */
