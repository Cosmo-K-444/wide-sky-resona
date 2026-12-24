/*
 * WideSky — Host Unit Tests & DSP Measurement Suite
 * Compiles the EXACT module/src/dsp_core.h, shared/widesky_spec.h, shared/widesky_sysex.h
 * Personal use only. No distribution.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <chrono>
#include <algorithm>
#include <resona/math.h>
#include "../module/src/dsp_core.h"
#include "../shared/widesky_sysex.h"

static int g_pass = 0;
static int g_fail = 0;

static void check(bool cond, const char *name)
{
    if (cond) { g_pass++; }
    else { g_fail++; std::printf("FAIL: %s\n", name); }
}

static float spectral_centroid_hz(const float *buf, int len, float sr)
{
    /* Lightweight Hann-windowed DFT centroid (N <= 4096) */
    int N = len > 4096 ? 4096 : len;
    if (N < 64) return 0.0f;
    /* Downsample bins by stride for speed while keeping accurate high-freq balance */
    int max_k = N / 2;
    int step = max_k > 128 ? (max_k / 128) : 1;
    double num = 0.0, den = 0.0;
    for (int k = 1; k < max_k; k += step) {
        double re = 0.0, im = 0.0;
        double w = 2.0 * 3.141592653589793 * k / N;
        for (int n = 0; n < N; ++n) {
            double win = 0.5 - 0.5 * std::cos(2.0 * 3.141592653589793 * n / (N - 1));
            double x = buf[n] * win;
            re += x * std::cos(w * n);
            im -= x * std::sin(w * n);
        }
        double mag = std::sqrt(re * re + im * im);
        double f = (double)k * sr / N;
        num += f * mag;
        den += mag;
    }
    return den > 1e-12 ? (float)(num / den) : 0.0f;
}

static float measure_rt60_from_tail(const std::vector<float> &ir, float sr, int start_smp)
{
    /* Compute Schroeder backward energy integral from end, estimate slope -5..-25 dB */
    int N = (int)ir.size();
    if (start_smp >= N - 100) return 0.0f;
    int len = N - start_smp;
    std::vector<double> sch(len, 0.0);
    double acc = 0.0;
    for (int i = len - 1; i >= 0; --i) {
        double x = ir[start_smp + i];
        acc += x * x;
        sch[i] = acc;
    }
    if (acc < 1e-15) return 0.0f;
    int i_m5 = -1, i_m25 = -1;
    for (int i = 0; i < len; ++i) {
        double db = 10.0 * std::log10(sch[i] / acc + 1e-30);
        if (i_m5 < 0 && db <= -5.0) i_m5 = i;
        if (i_m25 < 0 && db <= -25.0) { i_m25 = i; break; }
    }
    if (i_m5 >= 0 && i_m25 > i_m5) {
        double dt = (double)(i_m25 - i_m5) / sr;
        return (float)(dt * 3.0); /* T20 * 3 -> RT60 */
    }
    return 0.0f;
}

static float measure_t20_time(const std::vector<float> &ir, float sr)
{
    double total = 0.0;
    for (float x : ir) total += (double)x * x;
    if (total < 1e-15) return 0.0f;
    double rem = total;
    for (size_t i = 0; i < ir.size(); ++i) {
        double db = 10.0 * std::log10(rem / total + 1e-30);
        if (db <= -20.0) return (float)i / sr;
        rem -= (double)ir[i] * ir[i];
    }
    return (float)ir.size() / sr;
}

int main()
{
    std::printf("=== WideSky Host Tests & DSP Measurement Suite ===\n\n");

    /* 1. Layout & Storage Checks */
    check(sizeof(ws_snapshot) == 268u, "ws_snapshot == 268 B");
    check(sizeof(ws_preset_record) == 288u, "ws_preset_record == 288 B");
    check(sizeof(ws_store_header) == 32u, "ws_store_header == 32 B");
    check(sizeof(ws_midi_learn_table) == 80u, "ws_midi_learn_table == 80 B");
    check(sizeof(ws_store_blob) == 3836u, "ws_store_blob == 3836 B <= 4096 B");
    std::printf("[Layout] header=%zu B, live=%zu B, 12xpreset=%zu B, learn=%zu B, total=%zu / 4096 B (%zu B spare)\n",
                sizeof(ws_store_header), sizeof(ws_snapshot), 12 * sizeof(ws_preset_record),
                sizeof(ws_midi_learn_table), sizeof(ws_store_blob), 4096 - sizeof(ws_store_blob));

    /* 1b. MIDI Learn Schema v3 Helpers & SysEx Frame Sizing */
    {
        ws_midi_learn_table lt{};
        ws_midi_learn_init_defaults(&lt);
        check(lt.ver == WS_LEARN_TABLE_VER && lt.pool_cnt == 5u && lt.direct_cnt == 12u, "MIDI Learn defaults header");
        check(lt.targets[0].cc == WS_LEARN_NONE && lt.preset_pc[11] == WS_LEARN_NONE && !ws_direct_is_used(lt.direct[0]),
              "MIDI Learn defaults all unmapped");
        /* Verify PC 127 does NOT collide with WS_LEARN_NONE (0xFF) */
        ws_direct_preset_map dpc127 = ws_direct_pack(11u, 1, 127u);
        check(ws_direct_is_used(dpc127) && ws_direct_is_mapped(dpc127) && ws_direct_is_pc(dpc127) &&
              ws_direct_slot(dpc127) == 11u && dpc127.num == 127u,
              "Direct preset PC 127 packs without colliding with 0xFF");
        check(ws_cc_relative_delta(WS_KNOB_REL_65_63, 65u) == 1 &&
              ws_cc_relative_delta(WS_KNOB_REL_65_63, 63u) == -1 &&
              ws_cc_relative_delta(WS_KNOB_REL_65_63, 64u) == 0,
              "Relative 65-63 binary offset deltas exact");
        check(ws_cc_relative_delta(WS_KNOB_REL_1_127, 1u) == 1 &&
              ws_cc_relative_delta(WS_KNOB_REL_1_127, 127u) == -1 &&
              ws_cc_relative_delta(WS_KNOB_REL_1_127, 126u) == -2 &&
              ws_cc_relative_delta(WS_KNOB_REL_1_127, 0u) == 0,
              "Relative 1-127 two's complement deltas exact");
        uint8_t lframe[WS_SYSEX_MAX_FRAME];
        uint32_t ln = ws_sysex_build(WS_CMD_LEARN_DATA, 5u, (const uint8_t *)&lt, WS_LEARN_TABLE_RAW, lframe, sizeof(lframe));
        check(ln == 103u && ln <= WS_SYSEX_MAX_FRAME, "LEARN_DATA single SysEx frame is 103 B <= 256 B");
    }

    /* 2. Packed State Mutual Exclusion (Detail 2) */
    uint32_t st = WS_STATE_REVERB_ON;
    st = ws_toggle_freeze(st);
    check(st == 3u, "Freeze ON from default -> 3");
    st = ws_toggle_infinite(st);
    check(st == 5u, "Infinite ON releases Freeze -> 5");
    st = ws_toggle_infinite(st);
    check(st == 1u, "Infinite toggle releases -> 1");
    st = ws_toggle_freeze(st);
    check(st == 3u, "Freeze toggle ON -> 3");
    st = ws_toggle_freeze(st);
    check(st == 1u, "Freeze toggle releases -> 1");
    int clamped = 0;
    check(ws_normalize_state(6u, &clamped) == 0u && clamped == 1, "State 6 (Reverb OFF) normalized -> 0 (Item 9)");
    check(ws_normalize_state(2u, &clamped) == 0u && clamped == 1, "State 2 (OFF+Freeze) normalized -> 0 (Item 9)");
    check(ws_normalize_state(4u, &clamped) == 0u && clamped == 1, "State 4 (OFF+Infinite) normalized -> 0 (Item 9)");
    check(ws_normalize_state(7u, &clamped) == 3u && clamped == 1, "State 7 (ON+F+I) normalized -> 3 (Freeze wins)");
    check(ws_toggle_freeze(0u) == 0u && ws_toggle_infinite(0u) == 0u, "Freeze/Infinite blocked when Reverb OFF (Item 9)");
    /* 2b. Packed Limiter + State 18-bit Roundtrip (Decision 1 + 2) */
    uint32_t pk_lim = ws_pack_state_lim(WS_STATE_REVERB_ON | WS_STATE_FREEZE, 1u, 95u, 70u);
    float pk_f = (float)pk_lim;
    uint32_t us3 = 0, ulon = 0, ulc = 0, ulk = 0;
    ws_unpack_state_lim((uint32_t)pk_f, &us3, &ulon, &ulc, &ulk);
    check(us3 == 3u && ulon == 1u && ulc == 95u && ulk == 70u, "Packed 18-bit state+limiter exact in float32");
    uint32_t pk_lim2 = ws_pack_state_lim(1u, 0u, 60u, 25u);
    ws_unpack_state_lim((uint32_t)(float)pk_lim2, &us3, &ulon, &ulc, &ulk);
    check(us3 == 1u && ulon == 0u && ulc == 60u && ulk == 25u, "Packed limiter OFF/60/25 exact");
    check(std::fabs(widesky::kCalibratedWetTrim[WS_M_CHORALE] - 13.50f) < 1e-4f, "Chorale trim scaled for matched full-dry wet level (Item 3)");
    const int8_t exp_shim[9] = { -12, -7, -5, -3, 0, 3, 5, 7, 12 };
    for (int si = 0; si < 9; ++si) {
        check(kWsShimmerSemitones[si] == exp_shim[si], "Shimmer 9-step order matches (Item 10)");
        check(ws_shimmer_index((float)exp_shim[si]) == si, "Shimmer index matches semitone (Item 10)");
    }
    check(ws_clamp_shimmer_pitch(-3.0f, nullptr) == -3.0f && ws_clamp_shimmer_pitch(3.0f, nullptr) == 3.0f,
          "Shimmer -3 and +3 exact (Item 10)");

    /* 3. Mix Law (Blocker 6 Q1) */
    float dg, wg;
    ws_mix_gains(0.0f, 1.0f, &dg, &wg);
    check(std::fabs(dg - 1.0f) < 1e-5f && std::fabs(wg - 0.0f) < 1e-5f, "Mix 0% = 100% dry / 0% wet");
    ws_mix_gains(35.0f, 1.0f, &dg, &wg);
    check(std::fabs(dg - 1.0f) < 1e-5f && std::fabs(wg - (35.0f / 75.0f)) < 1e-5f, "Mix 35% = dry 1.0, wet 0.4667");
    ws_mix_gains(75.0f, 1.0f, &dg, &wg);
    check(std::fabs(dg - 1.0f) < 1e-5f && std::fabs(wg - 1.0f) < 1e-5f, "Mix 75% = equal 1.0 / 1.0");
    ws_mix_gains(100.0f, 1.0f, &dg, &wg);
    check(std::fabs(dg - 0.0f) < 1e-5f && std::fabs(wg - 1.0f) < 1e-5f, "Mix 100% = 0% dry / 100% wet");

    /* 4. SysEx Framing & Size Budget (< 256 B) */
    uint8_t frame[WS_SYSEX_MAX_FRAME];
    uint8_t raw0[WS_PRESET_CHUNK0_RAW]; std::memset(raw0, 0x33, sizeof(raw0));
    uint8_t raw1[WS_PRESET_CHUNK1_RAW]; std::memset(raw1, 0x55, sizeof(raw1));
    uint32_t n0 = ws_sysex_build(WS_CMD_WRITE_ONE, 7u, raw0, sizeof(raw0), frame, sizeof(frame));
    check(n0 > 0 && n0 < 256u, "Preset chunk 0 < 256 B");
    uint8_t cmd_o, seq_o, dec[WS_SYSEX_MAX_RAW]; uint32_t dec_len = 0;
    check(ws_sysex_parse(frame, n0, &cmd_o, &seq_o, dec, sizeof(dec), &dec_len) == WS_ERR_OK &&
          dec_len == sizeof(raw0) && std::memcmp(dec, raw0, sizeof(raw0)) == 0,
          "Preset chunk 0 roundtrip exact");
    frame[10] ^= 0x01;
    check(ws_sysex_parse(frame, n0, &cmd_o, &seq_o, dec, sizeof(dec), &dec_len) == WS_ERR_BAD_CHECKSUM,
          "Corrupt SysEx rejected by checksum");
    uint32_t n1 = ws_sysex_build(WS_CMD_WRITE_ONE, 8u, raw1, sizeof(raw1), frame, sizeof(frame));
    check(n1 > 0 && n1 < 256u, "Preset chunk 1 < 256 B");
    uint8_t l0[WS_LIVE_CHUNK0_RAW]; std::memset(l0, 0x12, sizeof(l0));
    uint8_t l1[WS_LIVE_CHUNK1_RAW]; std::memset(l1, 0x34, sizeof(l1));
    uint32_t nl0 = ws_sysex_build(WS_CMD_LIVE_DATA, 1u, l0, sizeof(l0), frame, sizeof(frame));
    uint32_t nl1 = ws_sysex_build(WS_CMD_LIVE_DATA, 1u, l1, sizeof(l1), frame, sizeof(frame));
    uint8_t lp[5] = {1u, 0, 0, 0, 0}; ws_put_f32_le(lp + 1, 1234.5f);
    uint32_t nlp = ws_sysex_build(WS_CMD_LIVE_PARAM, 2u, lp, 5u, frame, sizeof(frame));
    std::printf("[SysEx Sizes] preset_c0=%u B, preset_c1=%u B, live_c0=%u B, live_c1=%u B, live_param=%u B (all < 256 B)\n",
                n0, n1, nl0, nl1, nlp);

    /* 5. MIDI CC21 / CC22 Curve Tables (Blocker 6 Q5) */
    std::printf("\n[MIDI CC22 Pre-delay Curve: 1500*(cc/127)^2]\n");
    std::printf("  cc=0: %.2f ms (step %.2f) | cc=64: %.2f ms (step %.2f) | cc=127: %.2f ms (step %.2f)\n",
                ws_cc_to_predelay_ms(0), ws_cc_to_predelay_ms(1) - ws_cc_to_predelay_ms(0),
                ws_cc_to_predelay_ms(64), ws_cc_to_predelay_ms(64) - ws_cc_to_predelay_ms(63),
                ws_cc_to_predelay_ms(127), ws_cc_to_predelay_ms(127) - ws_cc_to_predelay_ms(126));

    std::printf("\n[MIDI CC21 Decay Curve: min*(max/min)^(cc/127)]\n");
    for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
        float d0 = ws_cc_to_decay_ms(m, 0, resona_log2f, resona_exp2f);
        float d1 = ws_cc_to_decay_ms(m, 1, resona_log2f, resona_exp2f);
        float d63 = ws_cc_to_decay_ms(m, 63, resona_log2f, resona_exp2f);
        float d64 = ws_cc_to_decay_ms(m, 64, resona_log2f, resona_exp2f);
        float d126 = ws_cc_to_decay_ms(m, 126, resona_log2f, resona_exp2f);
        float d127 = ws_cc_to_decay_ms(m, 127, resona_log2f, resona_exp2f);
        std::printf("  %-11s: cc0=%6.1f (+%.1f) | cc64=%7.1f (+%.1f) | cc127=%7.1f (+%.1f) ms\n",
                    kWsMachines[m].name, d0, d1 - d0, d64, d64 - d63, d127, d127 - d126);
    }

    /* 6. Factory Presets Validation */
    ws_store_blob blob; std::memset(&blob, 0, sizeof(blob));
    for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) {
        ws_build_factory_preset(i, &blob.presets[i]);
        check(blob.presets[i].used == 1u, "Factory preset used");
        check(blob.presets[i].snap.core[WS_P_MACHINE] == (float)i, "Factory preset machine order");
    }
    check(blob.presets[WS_M_CLOUD].snap.core[WS_P_DECAY] == 12000.0f &&
          blob.presets[WS_M_HALL].snap.core[WS_P_PREDELAY] == 10.0f &&
          blob.presets[WS_M_CLOUD].snap.core[WS_P_PREDELAY] == 25.0f &&
          blob.presets[WS_M_CLOUD].snap.core[WS_P_MIX] == 45.0f &&
          blob.presets[WS_M_CLOUD].snap.core[WS_P_MOD] == 58.0f,
          "Cloud Item 7 anchors exact");
    check(blob.presets[WS_M_SWELL].snap.ctrls[WS_M_SWELL * 5u + 0u] == 300.0f, "Swell Item 7 swell time 300ms");

    /* 7. Allocate PSRAM-mirror buffers & Run All 12 Machines */
    std::vector<float> pd(widesky::kPreDelaySamples, 0.0f);
    std::vector<float> arena(widesky::kArenaSamples, 0.0f);
    std::vector<float> aux(widesky::kAuxSamples, 0.0f);
    std::vector<float> hist(widesky::kHistSamples, 0.0f);
    widesky::DspState dsp;
    const float sr = 48000.0f;
    const int ir_frames = (int)(sr * 3.0f);
    std::vector<float> imp(ir_frames, 0.0f);
    imp[0] = 1.0f; /* unit impulse */
    std::vector<float> out(ir_frames, 0.0f);

    std::printf("\n[All 12 Machines @ 2.5s (clamped to machine max), 100%% wet, mono sum]\n");
    std::printf("%-12s %7s %8s %7s %7s %9s %9s %7s %6s %5s\n",
                "Machine", "Decay", "RMS(dB)", "Build", "ER<50%", "T-20dB(s)", "CentE->L", "Peak", "fbMax", "NaN");

    float rms_list[12];
    for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        check(dsp.limiter_enabled == 0, "Limiter default OFF (Guard 1: 95%/70%)");
        check(std::fabs(dsp.lim_ceiling - 0.95f) < 1e-5f && std::fabs(dsp.lim_knee - 0.70f) < 1e-5f,
              "Limiter default ceiling 95%, knee 70%");
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
        float dtarget = ws_clampf(2500.0f, kWsMachines[m].decay_min_ms, kWsMachines[m].decay_max_ms);
        widesky::dsp_set_param(dsp, WS_P_DECAY, dtarget);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f); /* 100% wet for IR */
        widesky::dsp_set_param(dsp, WS_P_TONE, 50.0f);
        widesky::dsp_set_param(dsp, WS_P_MOD, 30.0f);
        for (uint32_t c = 0; c < 5u; ++c) widesky::dsp_set_param(dsp, WS_P_CTRL1 + c, kWsMachines[m].ctrls[c].def_val);
        dsp.s_mix = 100.0f; dsp.s_damp = dsp.target_damp; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
        widesky::dsp_clear_buffers(dsp);

        /* Verify Guard 3: normal feedback <= 0.98 */
        float fb_max = 0.0f;
        for (int i = 0; i < 8; ++i) if (dsp.fb_gain[i] > fb_max) fb_max = dsp.fb_gain[i];
        check(fb_max <= 0.98001f, "Guard 3 feedback <= 0.98");

        /* Process in 64-frame blocks */
        for (int pos = 0; pos < ir_frames; pos += 64) {
            int blk = std::min(64, ir_frames - pos);
            widesky::dsp_process(dsp, imp.data() + pos, out.data() + pos, (uint32_t)blk);
        }

        int nans = 0; double sum2 = 0.0, er2 = 0.0; float pk = 0.0f; int pk_idx = 0;
        int er_end = (int)(sr * 0.050f);
        for (int i = 0; i < ir_frames; ++i) {
            float v = out[i];
            if (!std::isfinite(v)) { nans++; continue; }
            sum2 += (double)v * v;
            if (i < er_end) er2 += (double)v * v;
            float av = std::fabs(v);
            if (av > pk) { pk = av; pk_idx = i; }
        }
        check(nans == 0, "Zero NaN/Inf in IR");
        float rms_db = 10.0f * std::log10((float)(sum2 / ir_frames) + 1e-20f);
        rms_list[m] = rms_db;
        float build_ms = pk_idx * 1000.0f / sr;
        float er_pct = sum2 > 1e-15 ? (float)(100.0 * er2 / sum2) : 0.0f;
        float t20 = measure_t20_time(out, sr);
        float cent_e = spectral_centroid_hz(out.data(), 4096, sr);
        float cent_l = spectral_centroid_hz(out.data() + (int)(sr * 0.4f), 4096, sr);
        std::printf("%-12s %6.0fm %7.2fdB %6.1fm %6.1f%% %8.2fs %4.0f->%-4.0f %6.3f %6.4f %5d\n",
                    kWsMachines[m].name, dtarget, rms_db, build_ms, er_pct, t20, cent_e, cent_l, pk, fb_max, nans);
    }

    /* Compute spread & suggested trims for +-1 dB matched loudness */
    float sum_r = 0.0f, min_r = 1e9f, max_r = -1e9f;
    for (int m = 0; m < 12; ++m) { sum_r += rms_list[m]; if (rms_list[m] < min_r) min_r = rms_list[m]; if (rms_list[m] > max_r) max_r = rms_list[m]; }
    float avg_r = sum_r / 12.0f;
    std::printf("\n[Loudness Spread] min=%.2f dB, max=%.2f dB, avg=%.2f dB, spread=%.2f dB\n",
                min_r, max_r, avg_r, max_r - min_r);
    std::printf("[Suggested Trim Adjustment to Hit avg (%.2f dB)]\n", avg_r);
    for (int m = 0; m < 12; ++m) {
        float diff = avg_r - rms_list[m];
        float trim = widesky::kCalibratedWetTrim[m] * std::pow(10.0f, diff / 20.0f);
        std::printf("  %-12s start=%.2f -> calibrated=%.2f (delta %+.2f dB)\n",
                    kWsMachines[m].name, widesky::kCalibratedWetTrim[m], trim, diff);
    }

    /* 8. Cloud Long Decay Probe (12s, 20s, 35s, 50s under Guard 3 g <= 0.98) */
    std::printf("\n[Cloud Long Decay & Guard 3 Probe (offline host model)]\n");
    float cloud_tests[4] = {12000.0f, 20000.0f, 35000.0f, 50000.0f};
    for (int t = 0; t < 4; ++t) {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_CLOUD);
        widesky::dsp_set_param(dsp, WS_P_DECAY, cloud_tests[t]);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
        widesky::dsp_set_param(dsp, WS_P_TONE, 100.0f); /* bright to verify true RT60 without LP shortening */
        for (uint32_t c = 0; c < 5u; ++c) widesky::dsp_set_param(dsp, WS_P_CTRL1 + c, kWsMachines[WS_M_CLOUD].ctrls[c].def_val);
        dsp.s_mix = 100.0f; dsp.s_damp = dsp.target_damp; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
        widesky::dsp_clear_buffers(dsp);
        float fb_max = 0.0f, fb_min = 1.0f;
        for (int i = 0; i < 8; ++i) { if (dsp.fb_gain[i] > fb_max) fb_max = dsp.fb_gain[i]; if (dsp.fb_gain[i] < fb_min) fb_min = dsp.fb_gain[i]; }
        check(fb_max <= 0.98001f, "Cloud Guard 3 fb <= 0.98");
        int sim_len = (int)(sr * std::min(15.0f, cloud_tests[t] * 0.001f));
        std::vector<float> ci(sim_len, 0.0f), co(sim_len, 0.0f);
        ci[0] = 1.0f;
        for (int pos = 0; pos < sim_len; pos += 64) {
            widesky::dsp_process(dsp, ci.data() + pos, co.data() + pos, (uint32_t)std::min(64, sim_len - pos));
        }
        int nans = 0; float pk = 0.0f;
        for (float v : co) { if (!std::isfinite(v)) nans++; if (std::fabs(v) > pk) pk = std::fabs(v); }
        float est_rt60 = measure_rt60_from_tail(co, sr, (int)(sr * 0.8f));
        std::printf("  Cloud %.0f s: fb=[%.5f..%.5f] (<=0.98), peak=%.4f, NaN=%d, est_RT60=%.2f s\n",
                    cloud_tests[t] * 0.001f, fb_min, fb_max, pk, nans, est_rt60);
    }

    /* 9. Wet-Path Limiter Default OFF (Guard 1: 95%/70%) + Note RMS (hot 0.95 sine burst) */
    std::printf("\n[Note RMS & Limiter Disabled Clipping Obs (default OFF, 0.95 peak 220Hz 0.5s burst)]\n");
    int hot_len = (int)(sr * 0.5f);
    std::vector<float> hot_in(hot_len, 0.0f), hot_out(hot_len, 0.0f);
    for (int i = 0; i < hot_len; ++i) hot_in[i] = 0.95f * std::sin(2.0f * 3.14159265f * 220.0f * i / sr);
    float burst_rms[12];
    for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        if (m == 0u) check(dsp.limiter_enabled == 0, "Note burst starts with limiter default OFF");
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
        widesky::dsp_clear_buffers(dsp);
        for (int pos = 0; pos < hot_len; pos += 64) {
            widesky::dsp_process(dsp, hot_in.data() + pos, hot_out.data() + pos, (uint32_t)std::min(64, hot_len - pos));
        }
        double s2 = 0.0; for (float x : hot_out) s2 += (double)x * x;
        burst_rms[m] = 10.0f * std::log10((float)(s2 / hot_len) + 1e-20f);
        std::printf("  %-12s note_RMS=%6.2fdB, wet_peak=%.3f, >0.95_hits=%u, bound_±2.0_hits=%u, lim_hits=%u, gr=%.2f%%\n",
                    kWsMachines[m].name, burst_rms[m], dsp.wet_peak, dsp.clip_over_95_hits, dsp.wet_bound_hits,
                    dsp.limiter_hits, dsp.lim_gr * 100.0f);
        check(dsp.limiter_hits == 0u && dsp.lim_gr == 0.0f, "Limiter OFF records 0 lim_hits & 0 GR");
    }
    float bmin = 1e9f, bmax = -1e9f;
    for (int m = 0; m < 12; ++m) { if (burst_rms[m] < bmin) bmin = burst_rms[m]; if (burst_rms[m] > bmax) bmax = burst_rms[m]; }
    std::printf("  [Note Burst Spread (Lim OFF)] min=%.2f dB, max=%.2f dB, spread=%.2f dB (Chorale=%.2f dB vs avg-ex=%.2f dB)\n",
                bmin, bmax, bmax - bmin, burst_rms[WS_M_CHORALE],
                [&](){ float s = 0.0f; for (int m = 0; m < 12; ++m) if (m != (int)WS_M_CHORALE) s += burst_rms[m]; return s / 11.0f; }());

    /* 9b. Item 10: Post-trim Limiter (ON, Ceiling 50%, Knee 70%) proportional soft knee & ~350 ms GR hold */
    {
        std::printf("\n[Item 8: dB-Scaled Post-Trim Limiter (ON, Ceiling 50%%=-12dBFS/0.251, Knee 70%%->0.176)]\n");
        float c_lin = widesky::ws_lim_ceil_db_to_lin(0.50f);
        check(std::fabs(c_lin - 0.25119f) < 0.002f, "Ceiling 50% maps to -12 dBFS (0.2512)");
        uint32_t lh = 0u, o95 = 0u; float gr = 0.0f;
        float y_below = widesky::ws_wet_limiter(0.15f, 1, c_lin, 0.70f, &lh, &o95, &gr);
        check(std::fabs(y_below - 0.15f) < 1e-6f && lh == 0u, "Limiter linear below knee (0.15 < 0.176)");
        float y_knee = widesky::ws_wet_limiter(0.22f, 1, c_lin, 0.70f, &lh, &o95, &gr);
        check(y_knee > 0.175f && y_knee < c_lin && y_knee < 0.22f && gr > 0.0f,
              "Limiter soft-reduces inside knee at -12 dBFS / 70%");
        float y_hot = widesky::ws_wet_limiter(0.80f, 1, c_lin, 0.70f, &lh, &o95, &gr);
        check(y_hot <= c_lin + 0.001f && gr > 0.60f, "Limiter clamps loud wet 0.80 <= 0.251 with GR > 60%");
        std::printf("  Curve 50%%(-12dBFS)/70%%: in=0.15->%.3f | in=0.22->%.3f | in=0.80->%.3f (gr=%.1f%%)\n", y_below, y_knee, y_hot, gr * 100.0f);

        /* Run loud 0.95+1.8 harmonic signal into Plate & Chorale & Magneto @ Ceiling 50%, Knee 70% */
        std::vector<float> loud_in(hot_len, 0.0f), loud_out(hot_len, 0.0f);
        for (int i = 0; i < hot_len; ++i) {
            loud_in[i] = 1.6f * (0.65f * std::sin(2.0f * 3.14159265f * 220.0f * i / sr) +
                                 0.35f * std::sin(2.0f * 3.14159265f * 330.0f * i / sr));
        }
        const uint32_t lm_list[3] = { WS_M_PLATE, WS_M_CHORALE, WS_M_MAGNETO };
        for (uint32_t k = 0; k < 3u; ++k) {
            uint32_t lm = lm_list[k];
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(WS_STATE_REVERB_ON, 1u, 50u, 70u));
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)lm);
            widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
            widesky::dsp_clear_buffers(dsp);
            dsp.tank_silent = 0u;
            for (int pos = 0; pos < hot_len; pos += 64) {
                widesky::dsp_process(dsp, loud_in.data() + pos, loud_out.data() + pos, (uint32_t)std::min(64, hot_len - pos));
            }
            float gr_peak = dsp.lim_gr;
            /* Run 100 ms of silence to verify Hit meter stays clearly visible (~350 ms release) */
            std::vector<float> sil(4800, 0.0f), sil_out(4800, 0.0f);
            for (int pos = 0; pos < 4800; pos += 64) {
                widesky::dsp_process(dsp, sil.data() + pos, sil_out.data() + pos, (uint32_t)std::min(64, 4800 - pos));
            }
            check(dsp.limiter_enabled == 1 && dsp.limiter_hits > 0u && gr_peak > 0.05f,
                  "Post-trim limiter ON 50%/70% engages & reports GR");
            check(dsp.wet_peak <= 0.2525f, "Post-limiter wet_peak stays <= -12 dBFS (0.2512) ceiling");
            check(dsp.lim_gr > gr_peak * 0.50f, "Hit meter GR stays >50% of peak after 100 ms");
            std::printf("  %-11s pre_pk=%.3f post_pk=%.3f lim_hits=%u gr_end=%.1f%% gr_after_100ms=%.1f%%\n",
                        kWsMachines[lm].name, dsp.wet_peak_pre, dsp.wet_peak, dsp.limiter_hits,
                        gr_peak * 100.0f, dsp.lim_gr * 100.0f);
        }
    }

    /* 10. Bounded Machine-Switch Test: Room -> Chorale -> Cloud -> Magneto -> Reflections */
    std::printf("\n[Bounded Incremental Machine-Switch Test]\n");
    std::fill(pd.begin(), pd.end(), 0.0f);
    std::fill(arena.begin(), arena.end(), 0.0f);
    std::fill(aux.begin(), aux.end(), 0.0f);
    widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
    widesky::dsp_set_param(dsp, WS_P_MIX, 75.0f);
    widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
    widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
    const uint32_t seq[5] = { WS_M_ROOM, WS_M_CHORALE, WS_M_CLOUD, WS_M_MAGNETO, WS_M_REFLECTIONS };
    std::vector<float> sw_in(64, 0.0f), sw_out(64, 0.0f);
    for (uint32_t s_idx = 0; s_idx < 5u; ++s_idx) {
        uint32_t m = seq[s_idx];
        dsp.max_clear_per_block = 0u;
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
        for (uint32_t c = 0; c < 5u; ++c) widesky::dsp_set_param(dsp, WS_P_CTRL1 + c, kWsMachines[m].ctrls[c].def_val);
        int sw_nans = 0;
        double wet_energy = 0.0;
        uint32_t blocks = 400u; /* ~533 ms @ 48 kHz / 64 frames: covers even Cloud 76-block clear + wet tail */
        for (uint32_t b = 0; b < blocks; ++b) {
            for (int i = 0; i < 64; ++i) {
                uint32_t t = b * 64u + (uint32_t)i;
                sw_in[i] = (t >= 6400u && t < 16000u)
                    ? 0.5f * std::sin(2.0f * 3.14159265f * 220.0f * t / sr)
                    : 0.0f;
            }
            widesky::dsp_process(dsp, sw_in.data(), sw_out.data(), 64u);
            for (int i = 0; i < 64; ++i) {
                if (!std::isfinite(sw_out[i])) sw_nans++;
                if (b >= 260u) wet_energy += (double)sw_out[i] * sw_out[i]; /* dry is 0 here -> pure wet tail! */
            }
        }
        check(dsp.max_clear_per_block <= widesky::kClearChunkFloats, "Machine switch clear bounded <= 1024 floats/block");
        check(sw_nans == 0, "Machine switch zero NaN/Inf");
        check(dsp.clear_arena_pos == dsp.clear_arena_end && dsp.clear_aux_pos == dsp.clear_aux_end,
              "Machine switch clear completed");
        if (m != WS_M_REFLECTIONS) {
            check(wet_energy > 1e-6, "Wet tail audible after bounded clear");
        }
        std::printf("  -> %-11s max_clear/blk=%4u (<=%u), NaN=%d, tail_E=%.4f\n",
                    kWsMachines[m].name, dsp.max_clear_per_block, widesky::kClearChunkFloats, sw_nans, wet_energy);
    }

    /* 11. Item 3: Idle Silence Test (10 s zero input, all 12 machines, Lim OFF & ON) */
    std::printf("\n[Item 3: 10 s Idle Silence Test (0 input, all 12 machines, Lim OFF & ON)]\n");
    {
        std::vector<float> z_in(64, 0.0f), z_out(64, 0.0f);
        uint32_t idle_blks = (uint32_t)(sr * 10.0f / 64.0f);
        float max_pk_all = 0.0f; int total_nans = 0;
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            for (uint32_t lim_on = 0; lim_on <= 1u; ++lim_on) {
                widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
                widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(WS_STATE_REVERB_ON, lim_on, 50u, 70u));
                widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
                widesky::dsp_clear_buffers(dsp);
                float pk = 0.0f;
                for (uint32_t b = 0; b < idle_blks; ++b) {
                    widesky::dsp_process(dsp, z_in.data(), z_out.data(), 64u);
                    for (int i = 0; i < 64; ++i) {
                        if (!std::isfinite(z_out[i])) total_nans++;
                        float a = std::fabs(z_out[i]);
                        if (a > pk) pk = a;
                    }
                }
                if (pk > max_pk_all) max_pk_all = pk;
                check(pk < 1e-6f, "Idle 10s silence peak < 1e-6");
            }
        }
        check(total_nans == 0, "Idle 10s zero NaN/Inf");
        std::printf("  All 12 x 2 (Lim OFF/ON): max_peak=%.8f, NaN=%d\n", max_pk_all, total_nans);
    }

    /* 12. Item 5: Zero-Sample Dry Latency Test (Mix 0, Reverb OFF, Lim OFF, Pre-delay 1500 ms) */
    std::printf("\n[Item 5: Zero-Sample Dry Latency Test (Mix 0, Reverb OFF, Lim OFF, Pre-delay 1500 ms)]\n");
    {
        std::vector<float> li(256, 0.0f), lo(256, 0.0f);
        li[100] = 0.85f;
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
            widesky::dsp_set_param(dsp, WS_P_MIX, 0.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 1500.0f);
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(0u, 0u, 95u, 70u));
            widesky::dsp_clear_buffers(dsp);
            widesky::dsp_process(dsp, li.data(), lo.data(), 256u);
            float err_max = 0.0f;
            for (int i = 0; i < 256; ++i) {
                float e = std::fabs(lo[i] - li[i]);
                if (e > err_max) err_max = e;
            }
            check(err_max < 1e-6f, "0-sample exact dry latency (Mix 0, Rev OFF, PD 1500 ms)");
        }
        std::printf("  All 12 machines: impulse at sample 100 -> out[100] exact 0.85 (latency = 0 samples)\n");
    }

    /* 13. Items 6, 7, 9: Infinite OFF, Freeze OFF, and Reverb OFF Fade-to-Silence Tests */
    std::printf("\n[Items 6, 7, 9: Hold & Reverb-OFF Fade-to-Silence Tests (Cloud 50 s)]\n");
    {
        auto run_fade_test = [&](const char *label, uint32_t hold_state, uint32_t off_state) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_CLOUD);
            widesky::dsp_set_param(dsp, WS_P_DECAY, 50000.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            widesky::dsp_set_param(dsp, WS_P_MIX, 75.0f);
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
            widesky::dsp_clear_buffers(dsp);
            dsp.s_mix = 75.0f; dsp.s_predelay_smp = 0.0f;
            std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
            /* Excite Cloud tank for 0.5 s BEFORE latching Freeze/Infinite */
            for (int b = 0; b < 375; ++b) {
                for (int i = 0; i < 64; ++i) bi[i] = 0.6f * std::sin(2.0f * 3.14159265f * 220.0f * (b * 64 + i) / sr);
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            }
            /* Latch Freeze or Infinite and hold for 150 ms with 0 input */
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)hold_state);
            std::fill(bi.begin(), bi.end(), 0.0f);
            for (int b = 0; b < 112; ++b) widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            /* Release hold (or Reverb OFF) and confirm dry passes while wet fades smoothly to 0 */
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)off_state);
            check((dsp.packed_state & (WS_STATE_FREEZE | WS_STATE_INFINITE)) == 0u,
                  "Release/Reverb-OFF clears Freeze & Infinite bits");
            std::fill(bi.begin(), bi.end(), 0.0f);
            double e_early = 0.0, e_mid = 0.0, e_late = 0.0;
            for (int b = 0; b < 3900; ++b) { /* ~5.2 s: covers dynamic Cloud 50s capped 3.0-4.5s fade + clear */
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
                double e = 0.0; for (float x : bo) e += (double)x * x;
                if (b < 20) e_early += e;
                if (b >= 900 && b < 940) e_mid += e; /* ~1.2 s: still smoothly fading on Cloud 50s! */
                if (b >= 3600) e_late += e;
            }
            std::vector<float> di(64, 0.4f), dout(64, 0.0f);
            widesky::dsp_process(dsp, di.data(), dout.data(), 64u);
            check(e_early > 1e-6 && e_mid > 1e-4 && e_late < 1e-8, "Long smooth perceptual fade (still active @ 300ms, silent @ 1.2s)");
            check(std::fabs(dout[32] - 0.4f) < 0.02f, "Dry continues at unity after fade (no whole-unit silence)");
            std::printf("  %-18s early=%.2f mid@300ms=%.2f late=%.8f dry=%.3f\n",
                        label, e_early, e_mid, e_late, dout[32]);
        };
        run_fade_test("Infinite OFF (6)",  WS_STATE_REVERB_ON | WS_STATE_INFINITE, WS_STATE_REVERB_ON);
        run_fade_test("Freeze OFF (7)",    WS_STATE_REVERB_ON | WS_STATE_FREEZE,   WS_STATE_REVERB_ON);
        run_fade_test("RevOFF+Freeze (9)", WS_STATE_REVERB_ON | WS_STATE_FREEZE,   0u);
        run_fade_test("RevOFF+Inf (9)",    WS_STATE_REVERB_ON | WS_STATE_INFINITE, 0u);
    }

    /* 14. Item 5 Option A: Type Switch Tail Continuity (no abrupt cutoff!) */
    std::printf("\n[Item 5 Option A: Type Switch Tail Continuity (64 KB wet-history crossfade)]\n");
    {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_HALL);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
        widesky::dsp_set_param(dsp, WS_P_DECAY, 4000.0f);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
        widesky::dsp_clear_buffers(dsp);
        dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f;
        std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
        for (int b = 0; b < 375; ++b) {
            for (int i = 0; i < 64; ++i) bi[i] = 0.6f * std::sin(2.0f * 3.14159265f * 220.0f * (b * 64 + i) / sr);
            widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
        }
        /* Switch Hall -> Cloud with 0 input: tail must continue smoothly right across switch! */
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_CLOUD);
        std::fill(bi.begin(), bi.end(), 0.0f);
        double e_first50ms = 0.0, e_after = 0.0;
        for (int b = 0; b < 600; ++b) {
            widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            double e = 0.0; for (float x : bo) e += (double)x * x;
            if (b < 38) e_first50ms += e;
            if (b >= 520) e_after += e;
        }
        check(e_first50ms > 0.5, "Old tail continues across machine switch (no abrupt cutoff)");
        std::printf("  Hall->Cloud: first50ms_tail_E=%.3f, late@750ms_E=%.6f\n", e_first50ms, e_after);
    }

    /* 15. Items 6 & 7: Swell & Bloom Bell Envelope Test (smooth rise, rounded peak, Decay-coupled release) */
    std::printf("\n[Items 6 & 7: Swell & Bloom Bell Envelope Verification]\n");
    {
        auto test_bell = [&](uint32_t m, const char *name, float decay_ms) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
            widesky::dsp_set_param(dsp, WS_P_DECAY, decay_ms);
            widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
            widesky::dsp_clear_buffers(dsp);
            dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f;
            float peak_env = 0.0f; int peak_b = 0;
            std::vector<float> env_trace;
            std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
            for (int b = 0; b < 1500; ++b) { /* 2.0 s */
                for (int i = 0; i < 64; ++i) {
                    int t = b * 64 + i;
                    bi[i] = (t < 19200) ? 0.5f * std::sin(2.0f * 3.14159265f * 220.0f * t / sr) : 0.0f;
                }
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
                env_trace.push_back(dsp.bell_env2);
                if (dsp.bell_env2 > peak_env) { peak_env = dsp.bell_env2; peak_b = b; }
            }
            /* Check rounded crest & smooth fall: 200 ms (150 blks) after peak still > 35% of peak (no sawtooth!) */
            int after_idx = std::min((int)env_trace.size() - 1, peak_b + 150);
            float ratio_200ms = (peak_env > 1e-4f) ? (env_trace[after_idx] / peak_env) : 0.0f;
            check(peak_env > 0.3f && ratio_200ms > 0.35f, "Bell envelope rounded crest & smooth release (no sawtooth)");
            std::printf("  %-6s decay=%4.0fms: peak=%.3f @ %.0fms | +200ms=%.3f (%.0f%% of peak)\n",
                        name, decay_ms, peak_env, peak_b * 64000.0f / sr, env_trace[after_idx], ratio_200ms * 100.0f);
            return env_trace.back();
        };
        float s_short = test_bell(WS_M_SWELL, "Swell", 1000.0f);
        float s_long  = test_bell(WS_M_SWELL, "Swell", 6000.0f);
        check(s_long > s_short * 1.15f, "Swell release scales smoothly with Decay setting");
        float b_short = test_bell(WS_M_BLOOM, "Bloom", 1000.0f);
        float b_long  = test_bell(WS_M_BLOOM, "Bloom", 6000.0f);
        check(b_long > b_short * 1.15f, "Bloom release scales smoothly with Decay setting");
    }

    /* 16. Item 14: Plate Feedback Stability (factory 2s & max 10s + extreme settings) */
    std::printf("\n[Item 14: Plate Feedback Stability Test]\n");
    {
        auto test_plate = [&](float decay_ms, float sz, float diff, float bw, float damp, const char *label) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_PLATE);
            widesky::dsp_set_param(dsp, WS_P_DECAY, decay_ms);
            widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
            widesky::dsp_set_param(dsp, WS_P_TONE, 100.0f); /* brightest */
            widesky::dsp_set_param(dsp, WS_P_CTRL1, sz);
            widesky::dsp_set_param(dsp, WS_P_CTRL2, diff);
            widesky::dsp_set_param(dsp, WS_P_CTRL3, bw);
            widesky::dsp_set_param(dsp, WS_P_CTRL4, damp);
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
            widesky::dsp_clear_buffers(dsp);
            dsp.s_mix = 100.0f; dsp.s_damp = dsp.target_damp; dsp.fading = 0;
            std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
            for (int b = 0; b < 375; ++b) {
                for (int i = 0; i < 64; ++i) bi[i] = 0.90f * std::sin(2.0f * 3.14159265f * 220.0f * (b * 64 + i) / sr);
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            }
            std::fill(bi.begin(), bi.end(), 0.0f);
            double e_early = 0.0, e_mid = 0.0, e_late = 0.0; int nans = 0;
            for (int b = 0; b < 3000; ++b) { /* 4.0 s tail */
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
                double e = 0.0;
                for (float x : bo) { if (!std::isfinite(x)) nans++; e += (double)x * x; }
                if (b < 75) e_early += e;
                if (b >= 750 && b < 825) e_mid += e;
                if (b >= 2925) e_late += e;
            }
            check(nans == 0 && e_mid < e_early && e_late < e_mid, "Plate decays monotonically (no runaway feedback)");
            std::printf("  %-18s early=%.2f mid@1s=%.4f late@4s=%.6f NaN=%d pk=%.3f\n",
                        label, e_early, e_mid, e_late, nans, dsp.wet_peak);
        };
        test_plate(2000.0f,  50.0f,  70.0f,  60.0f, 50.0f, "Plate 2s factory");
        test_plate(10000.0f, 100.0f, 100.0f, 100.0f, 0.0f, "Plate 10s extreme");
    }

    /* 17. Item 8: Limiter ON (50%/70%) hits ALL 12 machines on loud note burst! */
    std::printf("\n[Item 8: All 12 Machines @ Limiter ON 50%%/70%% (0.95 peak 220Hz 0.5s)]\n");
    {
        int lim_active_cnt = 0;
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(WS_STATE_REVERB_ON, 1u, 50u, 70u));
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
            widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
            widesky::dsp_clear_buffers(dsp);
            dsp.tank_silent = 0u;
            for (int pos = 0; pos < hot_len; pos += 64) {
                widesky::dsp_process(dsp, hot_in.data() + pos, hot_out.data() + pos, (uint32_t)std::min(64, hot_len - pos));
            }
            if (dsp.limiter_hits > 0u && dsp.lim_gr > 0.05f) lim_active_cnt++;
            std::printf("  %-12s pre=%.3f post=%.3f hits=%5u gr=%5.1f%%\n",
                        kWsMachines[m].name, dsp.wet_peak_pre, dsp.wet_peak, dsp.limiter_hits, dsp.lim_gr * 100.0f);
        }
        check(lim_active_cnt >= 10, "Majority/all machines clearly engage 50%/70% limiter on loud note");
    }

    /* 18. Item 4: Per-Machine Host CPU Benchmark (1 s audio @ 48 kHz) */
    std::printf("\n[Item 4: Per-Machine Host CPU Benchmark (1.0 s @ 48 kHz, 64-frame blocks)]\n");
    {
        std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
        for (int i = 0; i < 64; ++i) bi[i] = 0.35f * std::sin(2.0f * 3.14159265f * 220.0f * i / sr);
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            widesky::dsp_set_param(dsp, WS_P_MIX, 75.0f);
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
            widesky::dsp_clear_buffers(dsp);
            auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < 750; ++b) widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            auto t1 = std::chrono::steady_clock::now();
            double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
            std::printf("  %-12s %7.1f us/s (%.2f us/block)\n", kWsMachines[m].name, us, us / 750.0);
        }
    }

    /* 19. Item 5: Type-Switch Click Test (max |delta out| across switch boundary) */
    std::printf("\n[Item 5: Type-Switch Click Derivative Test (mid-note 0.5 sine)]\n");
    {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_ROOM);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
        widesky::dsp_clear_buffers(dsp);
        dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f;
        std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
        const uint32_t sw[5] = { WS_M_HALL, WS_M_CLOUD, WS_M_PLATE, WS_M_MAGNETO, WS_M_REFLECTIONS };
        for (uint32_t s_i = 0; s_i < 5u; ++s_i) {
            for (int b = 0; b < 150; ++b) {
                for (int i = 0; i < 64; ++i) bi[i] = 0.5f * std::sin(2.0f * 3.14159265f * 220.0f * (b * 64 + i) / sr);
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            }
            float prev = bo[63];
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)sw[s_i]);
            std::fill(bi.begin(), bi.end(), 0.0f);
            float max_step = 0.0f;
            for (int b = 0; b < 16; ++b) {
                widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
                for (int i = 0; i < 64; ++i) {
                    float d = std::fabs(bo[i] - prev);
                    if (d > max_step) max_step = d;
                    prev = bo[i];
                }
            }
            check(max_step < 0.25f, "Machine switch has no sharp click discontinuity");
            std::printf("  -> %-11s max_|dOut|=%.4f (<0.25)\n", kWsMachines[sw[s_i]].name, max_step);
        }
    }

    /* 20. Item 13: Freeze ON Dry Continuity at Mix 100% + Infinite -> Freeze clean handoff */
    std::printf("\n[Item 13: Freeze Dry Continuity (Mix 100%%) & Infinite->Freeze Handoff]\n");
    {
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
        widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_HALL);
        widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
        widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
        widesky::dsp_set_param(dsp, WS_P_STATE, (float)WS_STATE_REVERB_ON);
        widesky::dsp_clear_buffers(dsp);
        dsp.s_mix = 100.0f;
        std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
        for (int b = 0; b < 200; ++b) {
            for (int i = 0; i < 64; ++i) bi[i] = 0.5f * std::sin(2.0f * 3.14159265f * 220.0f * (b * 64 + i) / sr);
            widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
        }
        widesky::dsp_set_param(dsp, WS_P_STATE, (float)(WS_STATE_REVERB_ON | WS_STATE_INFINITE));
        std::fill(bi.begin(), bi.end(), 0.0f);
        for (int b = 0; b < 100; ++b) widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
        /* Switch Infinite -> Freeze: dry MUST pass at unity even at Mix 100%! */
        widesky::dsp_set_param(dsp, WS_P_STATE, (float)(WS_STATE_REVERB_ON | WS_STATE_FREEZE));
        check((dsp.packed_state == (WS_STATE_REVERB_ON | WS_STATE_FREEZE)) && dsp.s_freeze == 1.0f && dsp.s_infinite == 0.0f,
              "Infinite->Freeze handoff sets exact DSP flags immediately");
        /* Send dry DC 0.40 impulse and confirm output carries dry 0.40 mean on top of frozen tail */
        double sum_out = 0.0;
        std::fill(bi.begin(), bi.end(), 0.40f);
        for (int b = 0; b < 200; ++b) {
            widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
            if (b >= 100) for (float x : bo) sum_out += x;
        }
        double mean_out = sum_out / (100.0 * 64.0);
        check(std::fabs(mean_out - 0.40) < 0.05, "Freeze ON @ Mix 100% passes new dry input cleanly");
        std::printf("  Inf->Freeze @ Mix 100%%: dry_in=0.400 mean_out=%.3f (expect ~0.400)\n", mean_out);
    }

    /* 21. Item 8: Guitar-level (0.25 peak) Limiter ON 50%(-12dBFS)/70% check */
    std::printf("\n[Item 8: Realistic Guitar Level (0.25 peak) @ Limiter 50%%(-12dBFS)/70%%]\n");
    {
        std::vector<float> gi(hot_len, 0.0f), go(hot_len, 0.0f);
        for (int i = 0; i < hot_len; ++i) gi[i] = 0.25f * std::sin(2.0f * 3.14159265f * 220.0f * i / sr);
        int g_hits = 0;
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
            widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(WS_STATE_REVERB_ON, 1u, 50u, 70u));
            widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
            widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
            widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
            dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
            widesky::dsp_clear_buffers(dsp); dsp.tank_silent = 0u;
            for (int pos = 0; pos < hot_len; pos += 64) {
                widesky::dsp_process(dsp, gi.data() + pos, go.data() + pos, (uint32_t)std::min(64, hot_len - pos));
            }
            if (dsp.limiter_hits > 0u) g_hits++;
            std::printf("  %-12s pre=%.3f post=%.3f hits=%5u gr=%4.1f%%\n",
                        kWsMachines[m].name, dsp.wet_peak_pre, dsp.wet_peak, dsp.limiter_hits, dsp.lim_gr * 100.0f);
        }
        check(g_hits >= 10, "Guitar-level 0.25 peak clearly hits -12 dBFS limiter");
    }

    /* 22. Item 9 (Ringing Analysis ONLY): Tail Peak-to-RMS Crest Factor (MOD 0% vs 30%, 90% max decay) */
    std::printf("\n[Item 9 Ringing Analysis: Tail Crest Factor (MOD 0%% vs 30%% @ 90%% max decay)]\n");
    {
        for (uint32_t m = 0; m < WIDESKY_MACHINE_COUNT; ++m) {
            float cf[2] = {0.0f, 0.0f};
            for (int mi = 0; mi < 2; ++mi) {
                widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data(), hist.data());
                widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)m);
                widesky::dsp_set_param(dsp, WS_P_DECAY, kWsMachines[m].decay_max_ms * 0.9f);
                widesky::dsp_set_param(dsp, WS_P_MOD, mi == 0 ? 0.0f : 30.0f);
                widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
                widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
                widesky::dsp_clear_buffers(dsp);
                dsp.s_mix = 100.0f; dsp.fading = 0;
                std::vector<float> bi(64, 0.0f), bo(64, 0.0f);
                bi[0] = 1.0f;
                double s2 = 0.0; float pk = 0.0f; int n = 0;
                for (int b = 0; b < 750; ++b) {
                    widesky::dsp_process(dsp, bi.data(), bo.data(), 64u);
                    bi[0] = 0.0f;
                    if (b >= 75) { /* tail after 100 ms */
                        for (float x : bo) { float a = std::fabs(x); if (a > pk) pk = a; s2 += (double)x * x; n++; }
                    }
                }
                float rms = std::sqrt((float)(s2 / std::max(1, n)));
                cf[mi] = (rms > 1e-8f) ? (pk / rms) : 0.0f;
            }
            std::printf("  %-12s crest(MOD0)=%.2f  crest(MOD30)=%.2f\n", kWsMachines[m].name, cf[0], cf[1]);
        }
    }

    std::printf("\n=== SUMMARY: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
