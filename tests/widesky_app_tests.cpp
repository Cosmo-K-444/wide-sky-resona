/*
 * WideSky — Box App State-Machine & SysEx Host Tests
 * Compiles app/src/app.cpp directly against a deterministic mock resona_platform.
 */
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../app/src/app.cpp"

namespace test_harness {

static int g_pass = 0;
static int g_fail = 0;

static void check(bool cond, const char *name)
{
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("FAIL: %s\n", name);
    }
}

struct SentMidi {
    uint32_t port;
    std::vector<uint8_t> data;
};

static uint8_t g_store[4096];
static int g_store_write_rc = RESONA_OK;
static int32_t g_midi_ch = 1;
static int32_t g_global_bypass = 0;
static float g_mod_params[WIDESKY_MODULE_PARAMS];
static std::vector<SentMidi> g_sent;
static std::vector<std::string> g_logs;
static uint16_t g_fb[320 * 172];
static uint32_t g_now_ms = 0u;

static void ui_clear(void *, uint16_t) {}
static void ui_rect(void *, int32_t, int32_t, int32_t, int32_t, uint16_t) {}
static void ui_text(void *, int32_t, int32_t, uint32_t, uint16_t, const char *) {}
static resona_ui g_ui = {320, 172, nullptr, ui_clear, ui_rect, ui_text, 0};

static void m_device_info(resona_device_info *out)
{
    std::memset(out, 0, sizeof(*out));
    out->sample_rate = 48000u;
    out->block_frames = 64u;
    out->screen_width = 320u;
    out->screen_height = 172u;
    out->encoders = 2u;
}
static uint32_t m_millis(void) { return g_now_ms; }
static void m_log(const char *line) { if (line) g_logs.emplace_back(line); }
static int m_timer_start(uint32_t, uint32_t, uint32_t) { return RESONA_OK; }
static void m_timer_stop(uint32_t) {}
static int m_format(char *out, uint32_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(out, cap, fmt, ap);
    va_end(ap);
    return n;
}
static resona_ui *m_screen_begin(uint16_t **pixels, uint32_t *stride_px)
{
    if (pixels) *pixels = g_fb;
    if (stride_px) *stride_px = 320u;
    return &g_ui;
}
static void m_screen_present(int32_t, int32_t, int32_t, int32_t) {}
static int m_setting_get(uint32_t id, int32_t *value)
{
    if (!value) return RESONA_ERR_ARG;
    if (id == RESONA_SETTING_MIDI_CHANNEL) { *value = g_midi_ch; return RESONA_OK; }
    if (id == RESONA_SETTING_BYPASS) { *value = g_global_bypass; return RESONA_OK; }
    return RESONA_ERR_UNSUPPORTED;
}
static int m_setting_set(uint32_t id, int32_t value)
{
    if (id == RESONA_SETTING_MIDI_CHANNEL) { g_midi_ch = value; return RESONA_OK; }
    if (id == RESONA_SETTING_BYPASS) { g_global_bypass = value; return RESONA_OK; }
    return RESONA_ERR_UNSUPPORTED;
}
static void m_meters(uint8_t *in_lvl, uint8_t *out_lvl, uint8_t *cpu)
{
    if (in_lvl) *in_lvl = 0u;
    if (out_lvl) *out_lvl = 0u;
    if (cpu) *cpu = 12u;
}
static int m_midi_send(uint32_t port, const uint8_t *data, uint32_t len)
{
    g_sent.push_back({port, std::vector<uint8_t>(data, data + len)});
    return RESONA_OK;
}
static uint32_t m_app_store_size(void) { return sizeof(g_store); }
static int m_app_store_read(uint32_t offset, void *dst, uint32_t len)
{
    if (offset + len > sizeof(g_store)) return RESONA_ERR_ARG;
    std::memcpy(dst, g_store + offset, len);
    return RESONA_OK;
}
static int m_app_store_write(uint32_t offset, const void *src, uint32_t len)
{
    if (g_store_write_rc != RESONA_OK) return g_store_write_rc;
    if (offset + len > sizeof(g_store)) return RESONA_ERR_ARG;
    std::memcpy(g_store + offset, src, len);
    return RESONA_OK;
}
static int m_preset_info(uint32_t, resona_preset_info *out)
{
    std::memset(out, 0, sizeof(*out));
    return RESONA_OK;
}
static int m_program_info(resona_program_info *out)
{
    std::memset(out, 0, sizeof(*out));
    out->enabled = 1u;
    out->effect_count = 1u;
    return RESONA_OK;
}
static int m_program_submit(uint32_t, uint32_t, const char *, uint32_t) { return RESONA_OK; }
static int m_program_job(resona_program_job *out)
{
    std::memset(out, 0, sizeof(*out));
    return RESONA_OK;
}
static void m_program_resources(resona_program_resources *out)
{
    std::memset(out, 0, sizeof(*out));
    out->block_frames = 64u;
    out->period_ticks = 5333u;
    out->budget_ticks = 4266u;
    out->reserved_ticks = 1000u;
}
static int m_program_chain(resona_chain_view *out)
{
    std::memset(out, 0, sizeof(*out));
    out->count = 1u;
    out->effects[0].source = RESONA_CHAIN_RPK;
    out->effects[0].enabled = 1u;
    out->effects[0].parameter_count = WIDESKY_MODULE_PARAMS;
    std::strcpy(out->effects[0].name, "WideSky Reverb");
    return RESONA_OK;
}
static int m_program_effect_param_get(uint32_t, uint32_t index, float *out)
{
    if (index >= WIDESKY_MODULE_PARAMS || !out) return RESONA_ERR_ARG;
    *out = g_mod_params[index];
    return RESONA_OK;
}
static int m_program_effect_param_set(uint32_t, uint32_t index, float value)
{
    if (index >= WIDESKY_MODULE_PARAMS) return RESONA_ERR_ARG;
    g_mod_params[index] = value;
    return RESONA_OK;
}

static resona_platform make_platform()
{
    resona_platform plat{};
    plat.version = RESONA_PLATFORM_VERSION;
    plat.size = sizeof(resona_platform);
    plat.device_info = m_device_info;
    plat.millis = m_millis;
    plat.log = m_log;
    plat.timer_start = m_timer_start;
    plat.timer_stop = m_timer_stop;
    plat.format = m_format;
    plat.screen_begin = m_screen_begin;
    plat.screen_present = m_screen_present;
    plat.setting_get = m_setting_get;
    plat.setting_set = m_setting_set;
    plat.meters = m_meters;
    plat.midi_send = m_midi_send;
    plat.app_store_size = m_app_store_size;
    plat.app_store_read = m_app_store_read;
    plat.app_store_write = m_app_store_write;
    plat.preset_info = m_preset_info;
    plat.program_info = m_program_info;
    plat.program_submit = m_program_submit;
    plat.program_job = m_program_job;
    plat.program_resources = m_program_resources;
    plat.program_chain = m_program_chain;
    plat.program_effect_param_get = m_program_effect_param_get;
    plat.program_effect_param_set = m_program_effect_param_set;
    return plat;
}

static void send_sysex_to_app(const resona_app *app, void *state, uint32_t port,
                              uint8_t cmd, uint8_t seq, const uint8_t *raw, uint32_t raw_len)
{
    uint8_t frame[WS_SYSEX_MAX_FRAME];
    uint32_t n = ws_sysex_build(cmd, seq, raw, raw_len, frame, sizeof(frame));
    check(n > 0u && n <= WS_SYSEX_MAX_FRAME, "sysex test frame built <= 256 B");
    resona_app_event ev{};
    ev.kind = RESONA_APP_EV_MIDI;
    ev.time_ms = g_now_ms;
    ev.u.midi.port = port;
    ev.u.midi.data = frame;
    ev.u.midi.len = n;
    app->event(state, &ev);
}

static void send_input(const resona_app *app, void *state, uint32_t kind, uint32_t input, int32_t val)
{
    resona_app_event ev{};
    ev.kind = RESONA_APP_EV_INPUT;
    ev.time_ms = g_now_ms;
    ev.u.input.kind = kind;
    ev.u.input.input = input;
    ev.u.input.value = val;
    app->event(state, &ev);
}

static bool parse_sent(const SentMidi &m, uint8_t &cmd, uint8_t &seq, uint8_t *raw, uint32_t &raw_len)
{
    return ws_sysex_parse(m.data.data(), (uint32_t)m.data.size(), &cmd, &seq, raw, WS_SYSEX_MAX_RAW, &raw_len) == WS_ERR_OK;
}

static int query_active_preset(const resona_app *app, void *state, uint8_t seq)
{
    g_sent.clear();
    send_sysex_to_app(app, state, RESONA_MIDI_USB, WS_CMD_GET_INFO, seq, nullptr, 0u);
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (parse_sent(m, cmd, s, raw, rlen) && cmd == WS_CMD_INFO_DATA && rlen >= 3u) {
            return raw[2] == 127u ? -1 : (int)raw[2];
        }
    }
    return -999;
}

static void reset_env(std::vector<uint8_t> &state_buf, resona_platform &plat, const resona_app *app)
{
    std::memset(g_store, 0xFF, sizeof(g_store));
    g_store_write_rc = RESONA_OK;
    g_midi_ch = 1;
    g_global_bypass = 0;
    std::memset(g_mod_params, 0, sizeof(g_mod_params));
    g_sent.clear();
    g_logs.clear();
    g_now_ms = 0u;
    state_buf.assign(app->state_size, 0u);
    plat = make_platform();
    check(app->init(state_buf.data(), &plat) == 0, "app->init succeeded");
}

static void run_tests()
{
    const resona_app *app = resona_app_get();
    check(app != nullptr, "resona_app_get non-null");
    std::vector<uint8_t> state_buf;
    resona_platform plat{};

    /* 1. READ_ALL streaming over BLE + WS_ERR_BUSY on overlapping READ_ALL */
    reset_env(state_buf, plat, app);
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_BLE, WS_CMD_READ_ALL, 10u, nullptr, 0u);
    check(g_sent.empty(), "BLE READ_ALL does not burst synchronously inside event()");

    /* Overlapping READ_ALL must return WS_ERR_BUSY (queued on BLE) */
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_BLE, WS_CMD_READ_ALL, 11u, nullptr, 0u);

    for (int f = 0; f < 64; ++f) {
        g_now_ms += 33u;
        app->frame(state_buf.data(), 33u);
    }

    int preset_c0 = 0, preset_c1 = 0, busy_acks = 0, ok_acks = 0;
    bool queue_overflow = false;
    for (const auto &l : g_logs) {
        if (l.find("BLE TX queue full") != std::string::npos) queue_overflow = true;
    }
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (!parse_sent(m, cmd, s, raw, rlen)) continue;
        if (cmd == WS_CMD_PRESET_DATA && s == 10u) {
            if (rlen == WS_PRESET_CHUNK0_RAW && raw[2] == 0u) preset_c0++;
            if (rlen == WS_PRESET_CHUNK1_RAW && raw[2] == 1u) preset_c1++;
        } else if (cmd == WS_CMD_ACK && rlen >= 4u && raw[0] == WS_CMD_READ_ALL) {
            if (s == 11u && raw[1] == WS_ERR_BUSY) busy_acks++;
            if (s == 10u && raw[1] == WS_ERR_OK && raw[2] == WIDESKY_PRESET_COUNT) ok_acks++;
        }
    }
    check(!queue_overflow, "BLE READ_ALL never overflows 12-slot ble_tx queue");
    check(preset_c0 == 12 && preset_c1 == 12, "BLE READ_ALL streams all 12 preset chunk pairs");
    check(busy_acks == 1, "Second concurrent READ_ALL returns WS_ERR_BUSY");
    check(ok_acks == 1, "BLE READ_ALL finishes with final ACK(OK, 12)");

    /* 2. WRITE_LIVE returns WS_ERR_STORAGE when app_store_write fails */
    reset_env(state_buf, plat, app);
    g_sent.clear();
    ws_preset_record fac0{};
    ws_build_factory_preset(0u, &fac0);
    uint8_t lc0[WS_LIVE_CHUNK0_RAW]{};
    lc0[0] = 0u; lc0[1] = 2u; lc0[2] = 0u; lc0[3] = 0u; lc0[4] = 95u; lc0[5] = 70u;
    uint32_t off = 6u;
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { ws_put_f32_le(lc0 + off, fac0.snap.core[i]); off += 4u; }
    for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { ws_put_f32_le(lc0 + off, fac0.snap.ctrls[i]); off += 4u; }
    uint8_t lc1[WS_LIVE_CHUNK1_RAW]{};
    lc1[0] = 1u; lc1[1] = 2u; off = 2u;
    for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) { ws_put_f32_le(lc1 + off, fac0.snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i]); off += 4u; }

    g_store_write_rc = RESONA_ERR_STORAGE;
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_WRITE_LIVE, 20u, lc0, sizeof(lc0));
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_WRITE_LIVE, 21u, lc1, sizeof(lc1));
    bool got_c0_ok = false, got_c1_storage = false;
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (parse_sent(m, cmd, s, raw, rlen) && cmd == WS_CMD_ACK && rlen >= 4u && raw[0] == WS_CMD_WRITE_LIVE) {
            if (s == 20u && raw[1] == WS_ERR_OK) got_c0_ok = true;
            if (s == 21u && raw[1] == WS_ERR_STORAGE) got_c1_storage = true;
        }
    }
    check(got_c0_ok, "WRITE_LIVE chunk 0 ACKs OK");
    check(got_c1_storage, "WRITE_LIVE chunk 1 returns WS_ERR_STORAGE on flash failure");

    /* 3. LIVE_PARAM single-ACK clamped float reply (Part A-2) */
    g_store_write_rc = RESONA_OK;
    g_sent.clear();
    uint8_t lp[5];
    lp[0] = (uint8_t)WS_P_MIX;
    ws_put_f32_le(lp + 1u, 150.0f);
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_LIVE_PARAM, 30u, lp, sizeof(lp));
    check(g_sent.size() == 1u, "LIVE_PARAM replies with exactly 1 combined ACK frame");
    if (g_sent.size() == 1u) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        check(parse_sent(g_sent[0], cmd, s, raw, rlen), "LIVE_PARAM ACK parses cleanly");
        check(cmd == WS_CMD_ACK && s == 30u && rlen == 8u && raw[0] == WS_CMD_LIVE_PARAM && raw[1] == WS_ERR_OK && raw[2] == WS_P_MIX,
              "LIVE_PARAM ACK header fields match");
        check(ws_get_f32_le(raw + 4u) == 100.0f, "LIVE_PARAM ACK carries clamped float 100.0");
    }

    /* 4. DELETE and REORDER active_preset tracking */
    reset_env(state_buf, plat, app);
    uint8_t slot3[1] = {3u};
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_LOAD_PRESET, 40u, slot3, 1u);
    check(query_active_preset(app, state_buf.data(), 41u) == 3, "LOAD_PRESET sets active_preset = 3");

    uint8_t r1[2] = {3u, 6u};
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_REORDER, 42u, r1, 2u);
    check(query_active_preset(app, state_buf.data(), 43u) == 6, "REORDER(3->6) moves active_preset to 6");

    uint8_t r2[2] = {2u, 8u};
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_REORDER, 44u, r2, 2u);
    check(query_active_preset(app, state_buf.data(), 45u) == 5, "REORDER(2->8) shifts active_preset 6->5");

    uint8_t r3[2] = {9u, 2u};
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_REORDER, 46u, r3, 2u);
    check(query_active_preset(app, state_buf.data(), 47u) == 6, "REORDER(9->2) shifts active_preset 5->6");

    uint8_t del6[1] = {6u};
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_DELETE, 48u, del6, 1u);
    check(query_active_preset(app, state_buf.data(), 49u) == -1, "DELETE(active) resets active_preset to -1");

    /* 5. Reflections mod_fixed pedal scroll lock preserves stored Modulation value */
    reset_env(state_buf, plat, app);
    uint8_t set_refl[5];
    set_refl[0] = (uint8_t)WS_P_MACHINE;
    ws_put_f32_le(set_refl + 1u, (float)WS_M_REFLECTIONS);
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_LIVE_PARAM, 50u, set_refl, sizeof(set_refl));
    float mod_before = g_mod_params[WS_P_MOD];
    /* Move cursor from 0 -> 5 (Modulation) on PAGE_CORE, then turn CUSTOMIZE */
    send_input(app, state_buf.data(), RESONA_EVENT_TURN, RESONA_INPUT_SELECTOR, 5);
    send_input(app, state_buf.data(), RESONA_EVENT_TURN, RESONA_INPUT_CUSTOMIZE, 3);
    check(g_mod_params[WS_P_MOD] == mod_before, "Pedal CUSTOMIZE turn ignores Modulation on Reflections");

    /* 6. Lossless v2 -> v3 flash migration preserves all 12 presets, live settings & limiter */
    for (uint32_t old_ver = 1u; old_ver <= 2u; ++old_ver) {
        std::memset(g_store, 0xFF, sizeof(g_store));
        ws_store_blob old_blob{};
        old_blob.header.magic = WIDESKY_STORE_MAGIC;
        old_blob.header.version = old_ver;
        old_blob.header.preset_count = WIDESKY_PRESET_COUNT;
        old_blob.header.active_preset = 5;
        old_blob.header.flags = 1u;
        old_blob.header.reserved[0] = (1u << 24) | 1u | (82u << 8) | (45u << 16); /* ON, ceil 82, knee 45 */
        for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) ws_build_factory_preset(i, &old_blob.presets[i]);
        std::memset(old_blob.presets[5].name, 0, WIDESKY_NAME_MAX);
        std::memcpy(old_blob.presets[5].name, "KeepMeV2", 8u);
        old_blob.presets[5].lim_on = 1u;
        old_blob.presets[5].lim_ceil = 77u;
        old_blob.presets[5].lim_knee = 33u;
        old_blob.presets[5].snap.core[WS_P_MIX] = 63.5f;
        old_blob.live = old_blob.presets[5].snap;
        old_blob.live.core[WS_CORE_STATE] = (float)(WS_STATE_REVERB_ON | WS_STATE_FREEZE);
        old_blob.header.crc32 = ws_crc32(&old_blob.live, WS_STORE_V2_PAYLOAD_BYTES);
        std::memcpy(g_store, &old_blob, WS_STORE_V2_BYTES);

        g_store_write_rc = RESONA_OK;
        g_sent.clear();
        state_buf.assign(app->state_size, 0u);
        plat = make_platform();
        check(app->init(state_buf.data(), &plat) == 0, "v1/v2->v3 migration boot succeeds");

        ws_store_blob migrated{};
        std::memcpy(&migrated, g_store, sizeof(migrated));
        check(migrated.header.version == WIDESKY_SCHEMA_VERSION, "Migrated flash bumped to schema v3");
        check(migrated.header.active_preset == 5, "Migration preserves active_preset");
        check(std::memcmp(migrated.presets[5].name, "KeepMeV2", 8u) == 0, "Migration preserves preset name");
        check(migrated.presets[5].lim_on == 1u && migrated.presets[5].lim_ceil == 77u && migrated.presets[5].lim_knee == 33u,
              "Migration preserves per-preset limiter");
        check(migrated.presets[5].snap.core[WS_P_MIX] == 63.5f && migrated.live.core[WS_P_MIX] == 63.5f,
              "Migration preserves exact float32 live and preset values");
        check(migrated.live.core[WS_CORE_STATE] == (float)WS_STATE_REVERB_ON,
              "Migration releases Freeze on boot (Guard 12)");
        check(migrated.midi_learn.ver == WS_LEARN_TABLE_VER && migrated.midi_learn.targets[0].cc == WS_LEARN_NONE,
              "Migration initializes unmapped midi_learn defaults");
        check(migrated.header.crc32 == ws_crc32(&migrated.live, sizeof(ws_snapshot) + sizeof(migrated.presets) + sizeof(migrated.midi_learn)),
              "Migrated flash has valid v3 CRC32");
    }

    /* 7. MIDI Learn SysEx GET_LEARN / SET_LEARN / CLEAR_LEARN / RESET_LEARN round-trip */
    reset_env(state_buf, plat, app);
    ws_midi_learn_table lt{};
    ws_midi_learn_init_defaults(&lt);
    lt.targets[WS_LT_REVERB] = { 14u, WS_SW_TOGGLE };
    lt.targets[WS_LT_DECAY]  = { 15u, WS_KNOB_REL_65_63 };
    lt.preset_pc[2] = 42u;
    lt.direct[0] = ws_direct_pack(7u, 1, 127u);

    g_sent.clear();
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_SET_LEARN, 60u,
                      (const uint8_t *)&lt, WS_LEARN_TABLE_RAW);
    bool got_set_data = false, got_set_ack = false;
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (!parse_sent(m, cmd, s, raw, rlen)) continue;
        if (cmd == WS_CMD_LEARN_DATA && rlen == WS_LEARN_TABLE_RAW) {
            ws_midi_learn_table rx{};
            std::memcpy(&rx, raw, WS_LEARN_TABLE_RAW);
            got_set_data = (rx.targets[WS_LT_REVERB].cc == 14u && rx.targets[WS_LT_REVERB].mode == WS_SW_TOGGLE &&
                            rx.targets[WS_LT_DECAY].cc == 15u && rx.targets[WS_LT_DECAY].mode == WS_KNOB_REL_65_63 &&
                            rx.preset_pc[2] == 42u && ws_direct_is_mapped(rx.direct[0]) && rx.direct[0].num == 127u);
        }
        if (cmd == WS_CMD_ACK && s == 60u && rlen >= 4u && raw[0] == WS_CMD_SET_LEARN && raw[1] == WS_ERR_OK) got_set_ack = true;
    }
    check(got_set_data && got_set_ack, "SET_LEARN persists and echoes 80-byte table + ACK");

    g_sent.clear();
    uint8_t clr[2] = { WS_LK_CC_TARGET, WS_LT_REVERB };
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_CLEAR_LEARN, 61u, clr, 2u);
    bool cleared_reverb_kept_decay = false;
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (parse_sent(m, cmd, s, raw, rlen) && cmd == WS_CMD_LEARN_DATA && rlen == WS_LEARN_TABLE_RAW) {
            ws_midi_learn_table rx{};
            std::memcpy(&rx, raw, WS_LEARN_TABLE_RAW);
            cleared_reverb_kept_decay = (rx.targets[WS_LT_REVERB].cc == WS_LEARN_NONE && rx.targets[WS_LT_DECAY].cc == 15u);
        }
    }
    check(cleared_reverb_kept_decay, "CLEAR_LEARN clears only requested target");

    g_sent.clear();
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_RESET_LEARN, 62u, nullptr, 0u);
    bool reset_all_ok = false;
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW];
        uint32_t rlen = 0;
        if (parse_sent(m, cmd, s, raw, rlen) && cmd == WS_CMD_LEARN_DATA && rlen == WS_LEARN_TABLE_RAW) {
            ws_midi_learn_table rx{};
            std::memcpy(&rx, raw, WS_LEARN_TABLE_RAW);
            reset_all_ok = (rx.targets[WS_LT_DECAY].cc == WS_LEARN_NONE && rx.preset_pc[2] == WS_LEARN_NONE && !ws_direct_is_used(rx.direct[0]));
        }
    }
    check(reset_all_ok, "RESET_LEARN clears entire table");

    /* 8. Part B-2: Fixed CC20-32 / PC 0-11 removed; learned CC/PC capture, shared CCs, modes, PAGE_MIDI_LEARN */
    auto send_cc = [&](uint8_t ch0, uint8_t cc, uint8_t val) {
        uint8_t msg[3] = { (uint8_t)(0xB0u | (ch0 & 0x0Fu)), (uint8_t)(cc & 0x7Fu), (uint8_t)(val & 0x7Fu) };
        resona_app_event ev{};
        ev.kind = RESONA_APP_EV_MIDI;
        ev.u.midi.port = RESONA_MIDI_USB;
        ev.u.midi.data = msg;
        ev.u.midi.len = 3u;
        app->event(state_buf.data(), &ev);
    };
    auto send_pc = [&](uint8_t ch0, uint8_t pc) {
        uint8_t msg[2] = { (uint8_t)(0xC0u | (ch0 & 0x0Fu)), (uint8_t)(pc & 0x7Fu) };
        resona_app_event ev{};
        ev.kind = RESONA_APP_EV_MIDI;
        ev.u.midi.port = RESONA_MIDI_USB;
        ev.u.midi.data = msg;
        ev.u.midi.len = 2u;
        app->event(state_buf.data(), &ev);
    };

    reset_env(state_buf, plat, app);
    /* Fixed CC23 (old Mix) and PC 5 (old preset 6) must be ignored when unmapped */
    float mix_init = g_mod_params[WS_P_MIX];
    send_cc(0u, 23u, 127u);
    send_pc(0u, 5u);
    check(g_mod_params[WS_P_MIX] == mix_init, "Removed fixed CC23 ignored when unmapped");
    check(query_active_preset(app, state_buf.data(), 70u) == 0, "Removed fixed PC 5 ignored when unmapped");

    /* Direct MIDI Learn capture triggered via SysEx (unbounded wait) */
    g_sent.clear();
    uint8_t sl_mix[3] = { WS_LK_CC_TARGET, WS_LT_MIX, WS_LEARN_NONE };
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_START_LEARN, 71u, sl_mix, 3u);
    /* Run 200 frames (~6.6s) to verify no timeout cancels learn */
    for (int f = 0; f < 200; ++f) app->frame(state_buf.data(), 33u);
    g_sent.clear();
    send_cc(0u, 44u, 127u); /* Captured CC44 for Mix (swallowed, does not jump Mix to 100%) */
    check(g_mod_params[WS_P_MIX] == mix_init, "Captured CC message is swallowed during learn");
    bool got_cap_event = false;
    for (const auto &m : g_sent) {
        uint8_t cmd = 0, s = 0, raw[WS_SYSEX_MAX_RAW]; uint32_t rlen = 0;
        if (parse_sent(m, cmd, s, raw, rlen) && cmd == WS_CMD_LEARN_EVENT && rlen == WS_LEARN_EVENT_RAW) {
            got_cap_event = (raw[0] == WS_LE_CAPTURED && raw[1] == WS_LK_CC_TARGET && raw[2] == WS_LT_MIX && raw[5] == 44u);
        }
    }
    check(got_cap_event, "Direct MIDI Learn emits LEARN_EVENT(CAPTURED) to editor");

    /* Now CC44 drives Mix */
    send_cc(0u, 44u, 127u);
    check(g_mod_params[WS_P_MIX] == 100.0f, "Learned CC44 moves Mix to 100%");

    /* Duplicate-shared CC: map CC44 to Tone as well; both Mix and Tone move together! */
    ws_midi_learn_table dup{};
    ws_midi_learn_init_defaults(&dup);
    dup.targets[WS_LT_MIX]         = { 44u, WS_KNOB_ABS };
    dup.targets[WS_LT_TONE]        = { 44u, WS_KNOB_ABS };
    dup.targets[WS_LT_REVERB]      = { 50u, WS_SW_FOLLOW };
    dup.targets[WS_LT_FREEZE]      = { 51u, WS_SW_TOGGLE };
    dup.targets[WS_LT_DECAY]       = { 52u, WS_KNOB_REL_65_63 };
    dup.targets[WS_LT_PREDELAY]    = { 53u, WS_KNOB_REL_1_127 };
    dup.targets[WS_LT_PRESET_KNOB] = { 54u, WS_KNOB_REL_65_63 };
    dup.targets[WS_LT_PRESET_NEXT] = { 55u, 0u };
    dup.targets[WS_LT_PRESET_PREV] = { 56u, 0u };
    dup.preset_pc[4] = 88u;
    dup.direct[0] = ws_direct_pack(9u, 0, 57u);   /* CC57 -> Preset 10 (slot 9) */
    dup.direct[1] = ws_direct_pack(11u, 1, 127u); /* PC127 -> Preset 12 (slot 11) */
    send_sysex_to_app(app, state_buf.data(), RESONA_MIDI_USB, WS_CMD_SET_LEARN, 72u, (const uint8_t *)&dup, WS_LEARN_TABLE_RAW);

    send_cc(0u, 44u, 0u);
    check(g_mod_params[WS_P_MIX] == 0.0f && g_mod_params[WS_P_TONE] == 0.0f, "Duplicate-shared CC44 moves Mix and Tone together");

    /* Switch Follow vs Toggle */
    send_cc(0u, 50u, 0u);   /* Follow -> Reverb OFF */
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 0u, "Follow switch CC<64 turns Reverb OFF");
    send_cc(0u, 50u, 127u); /* Follow -> Reverb ON */
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 1u, "Follow switch CC>=64 turns Reverb ON");
    send_cc(0u, 51u, 127u); /* Toggle Freeze ON */
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 3u, "Toggle switch press turns Freeze ON");
    send_cc(0u, 51u, 0u);   /* Toggle release ignored */
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 3u, "Toggle switch release does not turn Freeze OFF");
    send_cc(0u, 51u, 127u); /* Second press toggles Freeze OFF */
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 1u, "Second toggle press turns Freeze OFF");

    /* Relative 65-63 (Decay) and Relative 1-127 (Pre-delay) */
    float d0 = g_mod_params[WS_P_DECAY];
    send_cc(0u, 52u, 66u); /* +2 */
    check(g_mod_params[WS_P_DECAY] > d0, "Rel 65-63 +2 increases Decay");
    float pd0 = g_mod_params[WS_P_PREDELAY];
    send_cc(0u, 53u, 4u);  /* +4 */
    check(g_mod_params[WS_P_PREDELAY] > pd0, "Rel 1-127 +4 increases Pre-delay");
    float pd1 = g_mod_params[WS_P_PREDELAY];
    send_cc(0u, 53u, 126u); /* -2 */
    check(g_mod_params[WS_P_PREDELAY] < pd1, "Rel 1-127 -2 decreases Pre-delay");

    /* Preset wrap: Prev from 0 -> 11, Next from 11 -> 0, Preset knob rel wrap, per-preset PC, direct CC & PC */
    send_cc(0u, 56u, 127u); /* Prev from 0 -> 11 */
    check(query_active_preset(app, state_buf.data(), 73u) == 11, "Preset Prev wraps 0 -> 11");
    send_cc(0u, 55u, 127u); /* Next from 11 -> 0 */
    check(query_active_preset(app, state_buf.data(), 74u) == 0, "Preset Next wraps 11 -> 0");
    send_cc(0u, 54u, 63u);  /* Rel knob -1 wraps 0 -> 11 */
    check(query_active_preset(app, state_buf.data(), 75u) == 11, "Preset Knob rel -1 wraps 0 -> 11");
    send_pc(0u, 88u);       /* Per-preset PC -> slot 4 */
    check(query_active_preset(app, state_buf.data(), 76u) == 4, "Per-preset PC 88 loads slot 4");
    send_cc(0u, 57u, 127u); /* Direct CC57 -> slot 9 */
    check(query_active_preset(app, state_buf.data(), 77u) == 9, "Direct preset CC57 loads slot 9");
    send_pc(0u, 127u);      /* Direct PC127 -> slot 11 */
    check(query_active_preset(app, state_buf.data(), 78u) == 11, "Direct preset PC127 loads slot 11");

    /* PAGE_MIDI_LEARN navigation: long-press swallowed (no Freeze/Infinite), SELECTOR exits cleanly */
    reset_env(state_buf, plat, app);
    /* Navigate from PAGE_CORE -> PAGE_CTRLS -> PAGE_PRESETS -> (wait single-click) -> PAGE_INFO -> PAGE_MIDI_LEARN */
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_SELECTOR, 1); /* -> PAGE_CTRLS */
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_SELECTOR, 1); /* -> PAGE_PRESETS */
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_SELECTOR, 1); /* pending single click */
    for (int f = 0; f < 14; ++f) app->frame(state_buf.data(), 33u);                  /* -> PAGE_INFO */
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_SELECTOR, 1); /* -> PAGE_MIDI_LEARN */
    /* CUSTOMIZE click opens MIDI Learn window, second click starts learn on row 0 (Reverb) */
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_CUSTOMIZE, 1);
    send_input(app, state_buf.data(), RESONA_EVENT_CLICK, RESONA_INPUT_CUSTOMIZE, 1);
    /* CUSTOMIZE long-press cancels learn and MUST NOT trigger Freeze! */
    send_input(app, state_buf.data(), RESONA_EVENT_LONG, RESONA_INPUT_CUSTOMIZE, 1);
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 1u, "Long-press cancels learn without triggering Freeze");
    /* Second CUSTOMIZE long-press closes window and MUST NOT trigger Freeze! */
    send_input(app, state_buf.data(), RESONA_EVENT_LONG, RESONA_INPUT_CUSTOMIZE, 1);
    check((((uint32_t)g_mod_params[WS_P_STATE]) & 7u) == 1u, "Long-press closes MIDI Learn window without triggering Freeze");
    /* SELECTOR turn exits PAGE_MIDI_LEARN cleanly back to PAGE_CORE */
    send_input(app, state_buf.data(), RESONA_EVENT_TURN, RESONA_INPUT_SELECTOR, 1);
    /* Verify we are back on PAGE_CORE by turning CUSTOMIZE (machine 0 -> 1) */
    send_input(app, state_buf.data(), RESONA_EVENT_TURN, RESONA_INPUT_CUSTOMIZE, 1);
    check(g_mod_params[WS_P_MACHINE] == 1.0f, "SELECTOR scroll exits PAGE_MIDI_LEARN to PAGE_CORE");
}

} /* namespace test_harness */

int main()
{
    std::printf("=== WideSky Box App State-Machine Tests ===\n");
    test_harness::run_tests();
    std::printf("=== SUMMARY: %d passed, %d failed ===\n", test_harness::g_pass, test_harness::g_fail);
    return test_harness::g_fail == 0 ? 0 : 1;
}
