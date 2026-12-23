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
    check(sizeof(ws_store_blob) == 3756u, "ws_store_blob == 3756 B <= 4096 B");
    std::printf("[Layout] header=%zu B, live=%zu B, 12xpreset=%zu B, total=%zu / 4096 B (%zu B spare)\n",
                sizeof(ws_store_header), sizeof(ws_snapshot), 12 * sizeof(ws_preset_record),
                sizeof(ws_store_blob), 4096 - sizeof(ws_store_blob));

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
    check(ws_normalize_state(6u, &clamped) == 2u && clamped == 1, "State 6 normalized -> 2 (Freeze wins)");
    /* 2b. Packed Limiter + State 18-bit Roundtrip (Decision 1 + 2) */
    uint32_t pk_lim = ws_pack_state_lim(WS_STATE_REVERB_ON | WS_STATE_FREEZE, 1u, 95u, 70u);
    float pk_f = (float)pk_lim;
    uint32_t us3 = 0, ulon = 0, ulc = 0, ulk = 0;
    ws_unpack_state_lim((uint32_t)pk_f, &us3, &ulon, &ulc, &ulk);
    check(us3 == 3u && ulon == 1u && ulc == 95u && ulk == 70u, "Packed 18-bit state+limiter exact in float32");
    uint32_t pk_lim2 = ws_pack_state_lim(1u, 0u, 60u, 25u);
    ws_unpack_state_lim((uint32_t)(float)pk_lim2, &us3, &ulon, &ulc, &ulk);
    check(us3 == 1u && ulon == 0u && ulc == 60u && ulk == 25u, "Packed limiter OFF/60/25 exact");
    check(std::fabs(widesky::kCalibratedWetTrim[WS_M_CHORALE] - 4.046f) < 1e-5f, "Chorale trim scaled to 4.046 (4.76 * 0.85)");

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
          blob.presets[WS_M_CLOUD].snap.core[WS_P_PREDELAY] == 750.0f &&
          blob.presets[WS_M_CLOUD].snap.core[WS_P_MIX] == 45.0f &&
          blob.presets[WS_M_CLOUD].snap.core[WS_P_MOD] == 58.0f,
          "Cloud Item 7 anchors exact");
    check(blob.presets[WS_M_SWELL].snap.ctrls[WS_M_SWELL * 5u + 0u] == 300.0f, "Swell Item 7 swell time 300ms");

    /* 7. Allocate PSRAM-mirror buffers & Run All 12 Machines */
    std::vector<float> pd(widesky::kPreDelaySamples, 0.0f);
    std::vector<float> arena(widesky::kArenaSamples, 0.0f);
    std::vector<float> aux(widesky::kAuxSamples, 0.0f);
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
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data());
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
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data());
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
        widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data());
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

    /* 9b. Wet-Path Limiter Explicitly Enabled (ON 95%/70%) verification on Plate */
    widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data());
    widesky::dsp_set_param(dsp, WS_P_STATE, (float)ws_pack_state_lim(WS_STATE_REVERB_ON, 1u, 95u, 70u));
    widesky::dsp_set_param(dsp, WS_P_MACHINE, (float)WS_M_PLATE);
    widesky::dsp_set_param(dsp, WS_P_MIX, 100.0f);
    widesky::dsp_set_param(dsp, WS_P_PREDELAY, 0.0f);
    dsp.s_mix = 100.0f; dsp.s_predelay_smp = 0.0f; dsp.fading = 0;
    widesky::dsp_clear_buffers(dsp);
    for (int pos = 0; pos < hot_len; pos += 64) {
        widesky::dsp_process(dsp, hot_in.data() + pos, hot_out.data() + pos, (uint32_t)std::min(64, hot_len - pos));
    }
    check(dsp.limiter_enabled == 1 && dsp.limiter_hits > 0u && dsp.lim_gr > 0.0f,
          "Plate engages wet limiter & reports GR when enabled");
    std::printf("  [Plate Lim ON 95%%/70%%] wet_peak=%.3f, >0.95_hits=%u, bound_±2.0_hits=%u, lim_hits=%u, gr=%.2f%%\n",
                dsp.wet_peak, dsp.clip_over_95_hits, dsp.wet_bound_hits, dsp.limiter_hits, dsp.lim_gr * 100.0f);

    /* 10. Bounded Machine-Switch Test: Room -> Chorale -> Cloud -> Magneto -> Reflections */
    std::printf("\n[Bounded Incremental Machine-Switch Test]\n");
    std::fill(pd.begin(), pd.end(), 0.0f);
    std::fill(arena.begin(), arena.end(), 0.0f);
    std::fill(aux.begin(), aux.end(), 0.0f);
    widesky::dsp_init(dsp, sr, pd.data(), arena.data(), aux.data());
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

    std::printf("\n=== SUMMARY: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
