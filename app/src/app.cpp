/*
 * WideSky — Resona Box App
 * Platform API 1, Target RBX1, Route A (preset slot).
 * Personal use only. No distribution.
 *
 * Implements:
 *   - 320x172 UI: Core, 5-control Machine Page (full names!), Presets (12), Info/Status
 *   - Item 6 + Q6 knob accelerator with 15-frame timeout & reversal reset
 *   - 12 internal presets in app_store (3,756 / 4,096 B), exact float32, all 60+7 values
 *   - Direct overwrite save (Guard 7 rejected), 16-char rename editor (PC-protected)
 *   - CUSTOMIZE long-press Freeze / SELECTOR long-press Infinite (mutually exclusive)
 *   - Fixed MIDI CC20-CC32 + PC 0-11 (12-127 ignored w/ message) + global MIDI channel
 *   - Chunked SysEx server (F0 7D 57 53, 2 chunks/preset < 256 B, ACK, err codes)
 *   - Guard 4, 5, 8, 10, 11, 12
 */
#include <resona/platform.h>
#include <resona/ui.h>
#include <resona/math.h>
#include <resona/libc.h>
#include "../../shared/widesky_spec.h"
#include "../../shared/widesky_sysex.h"

namespace {

const resona_platform *P = nullptr;

/* Colours (RGB565) */
static constexpr uint16_t kColBg       = RESONA_RGB(10, 14, 22);
static constexpr uint16_t kColBar      = RESONA_RGB(20, 28, 44);
static constexpr uint16_t kColCard     = RESONA_RGB(18, 25, 38);
static constexpr uint16_t kColText     = RESONA_RGB(235, 238, 244);
static constexpr uint16_t kColMuted    = RESONA_RGB(125, 138, 158);
static constexpr uint16_t kColAccent   = RESONA_RGB(62, 198, 224);
static constexpr uint16_t kColSel      = RESONA_RGB(255, 184, 56);
static constexpr uint16_t kColFreeze   = RESONA_RGB(104, 210, 255);
static constexpr uint16_t kColInf      = RESONA_RGB(186, 128, 255);
static constexpr uint16_t kColWarn     = RESONA_RGB(255, 110, 90);
static constexpr uint16_t kColOk       = RESONA_RGB(90, 220, 140);

static constexpr const char kRenameAlphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -_+";
static constexpr uint32_t kRenameAlphaLen = sizeof(kRenameAlphabet) - 1u;

/* Pages */
enum { PAGE_CORE = 0, PAGE_CTRLS = 1, PAGE_PRESETS = 2, PAGE_INFO = 3, PAGE_COUNT = 4 };

/* Preset page SELECTOR double-click window (DESIGN.md §13 item 54) */
static constexpr uint32_t kSelDoubleClickMs = 350u;

struct AccelState {
    uint32_t last_param_id;
    int32_t  last_dir;
    uint32_t streak;
    uint32_t idle_frames;
};

struct ChunkAssembly {
    int      active;
    uint8_t  cmd;
    uint8_t  slot;
    uint8_t  has_mask;
    uint8_t  used;
    char     name[WIDESKY_NAME_MAX];
    ws_snapshot snap;
};

struct AppState {
    ws_store_blob store;
    int           store_ok;
    int           module_ok;       /* Guard 8: 1 if WideSky RPK detected in active chain */
    uint32_t      module_effect;
    int32_t       midi_channel;    /* Cached global RESONA_SETTING_MIDI_CHANNEL (0=omni, 1..16) */

    uint32_t      page;
    uint32_t      cursor;          /* Selected item on current page */
    int           editing;         /* 1 = CUSTOMIZE edits selected item value */
    int           renaming;        /* 1 = rename editor open (Guard 11 PC-protected!) */
    uint32_t      rename_slot;
    uint32_t      rename_pos;
    uint32_t      rename_len;
    char          rename_buf[WIDESKY_NAME_MAX + 1];

    AccelState    accel;
    ChunkAssembly rx_preset;
    ChunkAssembly rx_live;

    uint32_t      preset_cursor;
    char          status_msg[48];
    uint32_t      status_timer;
    uint32_t      store_writes;
    int           dirty;
    uint32_t      frame_count;
    uint8_t       sel_click_pending;
    uint32_t      sel_click_frame;
    uint32_t      load_job_id;
    uint8_t       load_attempts;
    uint32_t      load_retry_frame;
    uint8_t       fx_enabled;
    uint8_t       fx_tripped;
    uint8_t       pgm_enabled;
    uint8_t       global_bypass;
    uint32_t      push_ok_count;
    uint32_t      push_fail_count;
    int32_t       last_push_rc;
    uint8_t       in_lvl, out_lvl, cpu_pct, dsp_load_pct;
};

static constexpr uint8_t kMaxLoadAttempts = 3u;
static constexpr uint32_t kLoadRetryDelayFrames = 60u;

void cancel_sel_click(AppState *s)
{
    s->sel_click_pending = 0u;
    s->sel_click_frame = 0u;
}

void advance_page(AppState *s)
{
    s->page = (s->page + 1u) % PAGE_COUNT;
    s->cursor = 0u;
    s->editing = 0;
    s->accel.idle_frames = 999u;
    cancel_sel_click(s);
    s->dirty = 1;
}

/* ---- Utility helpers ------------------------------------------------------ */
void set_status(AppState *s, const char *msg)
{
    uint32_t i = 0;
    while (i < 47u && msg[i]) { s->status_msg[i] = msg[i]; ++i; }
    s->status_msg[i] = '\0';
    s->status_timer = 90u; /* ~3 s @ 30 fps */
    s->dirty = 1;
}

uint32_t cur_machine(const AppState *s)
{
    int m = (int)(ws_clampf(s->store.live.core[WS_P_MACHINE], 0.0f, 11.0f) + 0.5f);
    return (uint32_t)m;
}

uint32_t cur_packed_state(const AppState *s)
{
    int clamped = 0;
    uint32_t r = (uint32_t)(ws_clampf(s->store.live.core[WS_CORE_STATE], 0.0f, 7.0f) + 0.5f);
    return ws_normalize_state(r, &clamped);
}

int is_finite_f(float v) { return (v == v) && (v > -1e20f) && (v < 1e20f); }

int name_valid(const char *buf, uint32_t len)
{
    if (len > WIDESKY_NAME_MAX) return 0;
    for (uint32_t i = 0; i < len; ++i) {
        if (buf[i] == '\0') break;
        if (!ws_name_char_valid(buf[i])) return 0;
    }
    return 1;
}

uint32_t store_crc(const ws_store_blob *b)
{
    return ws_crc32(&b->live, sizeof(ws_snapshot) + sizeof(b->presets));
}

int store_save(AppState *s)
{
    s->store.header.magic = WIDESKY_STORE_MAGIC;
    s->store.header.version = WIDESKY_SCHEMA_VERSION;
    s->store.header.preset_count = WIDESKY_PRESET_COUNT;
    s->store.header.flags = 1u;
    s->store.header.crc32 = store_crc(&s->store);
    int rc = P->app_store_write(0u, &s->store, sizeof(ws_store_blob));
    if (rc != RESONA_OK) {
        set_status(s, "STORAGE WRITE FAILED"); /* Guard 10 */
        return rc;
    }
    s->store_writes++;
    s->store_ok = 1;
    return RESONA_OK;
}

void init_factory_store(AppState *s)
{
    s->store.header.magic = WIDESKY_STORE_MAGIC;
    s->store.header.version = WIDESKY_SCHEMA_VERSION;
    s->store.header.preset_count = WIDESKY_PRESET_COUNT;
    s->store.header.active_preset = 0;
    s->store.header.flags = 1u;
    s->store.header.reserved[0] = 0u;
    s->store.header.reserved[1] = 0u;
    for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) {
        ws_build_factory_preset(i, &s->store.presets[i]);
    }
    /* Boot live from Factory Preset 1 (Room), Freeze & Infinite released */
    s->store.live = s->store.presets[0].snap;
    s->store.live.core[WS_CORE_STATE] = (float)(cur_packed_state(s) & WS_STATE_REVERB_ON);
}

/* ---- Route A: Detect & Push to Active WideSky Module ---------------------- */
int name_is_widesky(const char *name)
{
    const char *want = "WideSky Reverb";
    for (int i = 0; want[i]; ++i) if (name[i] != want[i]) return 0;
    return name[14] == '\0';
}

void detect_module(AppState *s)
{
    resona_chain_view view{};
    view.version = 1u;
    view.size = sizeof(view);
    s->module_ok = 0;
    s->module_effect = 0u;
    s->fx_enabled = 0u;
    s->fx_tripped = 0u;
    s->pgm_enabled = 1u;
    s->global_bypass = 0u;

    resona_program_info pinfo{};
    pinfo.version = 1u;
    pinfo.size = sizeof(pinfo);
    if (P->program_info && P->program_info(&pinfo) == RESONA_OK) {
        s->pgm_enabled = pinfo.enabled ? 1u : 0u;
    }
    int32_t byp = 0;
    if (P->setting_get && P->setting_get(RESONA_SETTING_BYPASS, &byp) == RESONA_OK) {
        s->global_bypass = byp ? 1u : 0u;
    }
    if (P->program_chain(&view) != RESONA_OK) return;
    if (view.count == 1u && view.effects[0].source == RESONA_CHAIN_RPK &&
        view.effects[0].parameter_count == WIDESKY_MODULE_PARAMS &&
        name_is_widesky(view.effects[0].name)) {
        s->module_ok = 1;
        s->module_effect = 0u;
        s->fx_enabled = view.effects[0].enabled ? 1u : 0u;
        s->fx_tripped = view.effects[0].tripped ? 1u : 0u;
    }
}

void push_all_live(AppState *s);

void ensure_module_loaded(AppState *s)
{
    detect_module(s);
    if (s->module_ok) { push_all_live(s); return; }
    if (s->load_job_id || s->load_attempts >= kMaxLoadAttempts) return;
    for (uint32_t slot = 0; slot < 50u; ++slot) {
        resona_preset_info info{};
        if (P->preset_info(slot, &info) != RESONA_OK || !info.used) continue;
        if (!name_is_widesky(info.name)) continue;
        s->load_attempts++;
        s->load_retry_frame = s->frame_count + kLoadRetryDelayFrames;
        int id = P->program_submit(RESONA_PROGRAM_LOAD, slot, nullptr, 0u);
        if (id > 0) { s->load_job_id = (uint32_t)id; set_status(s, "LOADING WIDESKY MODULE"); }
        else set_status(s, "WIDESKY MODULE LOAD REFUSED");
        return;
    }
    s->load_attempts = kMaxLoadAttempts;
    set_status(s, "WIDESKY MODULE NOT IN SLOT");
}

void poll_load_job(AppState *s)
{
    if (!s->load_job_id) return;
    resona_program_job job{};
    job.version = 1u;
    job.size = sizeof(job);
    if (P->program_job(&job) != RESONA_OK || job.id != s->load_job_id) return;
    if (job.state == RESONA_PROGRAM_COMPLETE || job.state == RESONA_PROGRAM_FAILED ||
        job.state == RESONA_PROGRAM_CANCELLED) {
        int ok = (job.state == RESONA_PROGRAM_COMPLETE && job.result == 0);
        s->load_job_id = 0u;
        detect_module(s);
        if (ok && s->module_ok) {
            s->load_attempts = 0u;
            push_all_live(s);
            set_status(s, "WIDESKY MODULE LOADED");
        } else {
            s->load_retry_frame = s->frame_count + kLoadRetryDelayFrames;
            set_status(s, "WIDESKY MODULE LOAD FAILED");
        }
        s->dirty = 1;
    }
}

void refresh_meters_and_load(AppState *s)
{
    uint8_t in_m = s->in_lvl;
    uint8_t out_m = s->out_lvl;
    uint8_t cpu_m = s->cpu_pct;
    uint8_t dsp_m = s->dsp_load_pct;
    if (P->meters) {
        P->meters(&in_m, &out_m, &cpu_m);
    }
    if (P->program_resources) {
        resona_program_resources res{};
        P->program_resources(&res);
        if (res.budget_ticks > 0u) {
            uint32_t pct = (uint32_t)(((uint64_t)res.reserved_ticks * 100u + (res.budget_ticks / 2u)) / res.budget_ticks);
            if (pct > 100u) pct = 100u;
            dsp_m = (uint8_t)pct;
        } else {
            dsp_m = cpu_m;
        }
    } else {
        dsp_m = cpu_m;
    }
    if (in_m != s->in_lvl || out_m != s->out_lvl || cpu_m != s->cpu_pct || dsp_m != s->dsp_load_pct) {
        s->in_lvl = in_m;
        s->out_lvl = out_m;
        s->cpu_pct = cpu_m;
        s->dsp_load_pct = dsp_m;
        s->dirty = 1;
    }
}

int push_param(AppState *s, uint32_t idx, float val)
{
    if (!s->module_ok) {
        s->last_push_rc = RESONA_ERR_STATE;
        s->push_fail_count++;
        return RESONA_ERR_STATE;
    }
    int rc = P->program_effect_param_set(s->module_effect, idx, val);
    s->last_push_rc = rc;
    if (rc == RESONA_OK) {
        s->push_ok_count++;
    } else {
        s->push_fail_count++;
        char msg[64];
        P->format(msg, sizeof(msg), "WideSky param %u set err %d", (unsigned)idx, rc);
        P->log(msg);
    }
    return rc;
}

void push_all_live(AppState *s)
{
    if (!s->module_ok) return;
    uint32_t m = cur_machine(s);
    push_param(s, WS_P_MACHINE,  (float)m);
    push_param(s, WS_P_DECAY,    s->store.live.core[WS_P_DECAY]);
    push_param(s, WS_P_PREDELAY, s->store.live.core[WS_P_PREDELAY]);
    push_param(s, WS_P_MIX,      s->store.live.core[WS_P_MIX]);
    push_param(s, WS_P_TONE,     s->store.live.core[WS_P_TONE]);
    push_param(s, WS_P_MOD,      s->store.live.core[WS_P_MOD]);
    for (uint32_t c = 0; c < WIDESKY_CTRL_PER_MACHINE; ++c) {
        push_param(s, WS_P_CTRL1 + c, s->store.live.ctrls[m * 5u + c]);
    }
    push_param(s, WS_P_STATE, (float)cur_packed_state(s));
}

/* Validate entire snapshot (Guard 4: reject invalid preset whole) */
int validate_snapshot(const ws_snapshot *sn)
{
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) {
        if (!is_finite_f(sn->core[i])) return 0;
    }
    for (uint32_t i = 0; i < WIDESKY_TOTAL_CTRLS; ++i) {
        if (!is_finite_f(sn->ctrls[i])) return 0;
    }
    if (sn->core[WS_P_MACHINE] < 0.0f || sn->core[WS_P_MACHINE] > 11.0f) return 0;
    uint32_t m = (uint32_t)(sn->core[WS_P_MACHINE] + 0.5f);
    if (sn->core[WS_P_DECAY] < kWsMachines[m].decay_min_ms ||
        sn->core[WS_P_DECAY] > kWsMachines[m].decay_max_ms) return 0;
    if (sn->core[WS_P_PREDELAY] < 0.0f || sn->core[WS_P_PREDELAY] > WS_PREDELAY_MAX_MS) return 0;
    if (sn->core[WS_P_MIX] < 0.0f || sn->core[WS_P_MIX] > 100.0f) return 0;
    if (sn->core[WS_P_TONE] < 0.0f || sn->core[WS_P_TONE] > 100.0f) return 0;
    if (sn->core[WS_P_MOD] < 0.0f || sn->core[WS_P_MOD] > 100.0f) return 0;
    /* Detail 2: reject forbidden states 6 or 7 in stored presets */
    int st = (int)(sn->core[WS_CORE_STATE] + 0.5f);
    if (st < 0 || st > 5) return 0;
    for (uint32_t mm = 0; mm < WIDESKY_MACHINE_COUNT; ++mm) {
        for (uint32_t cc = 0; cc < WIDESKY_CTRL_PER_MACHINE; ++cc) {
            float v = sn->ctrls[mm * 5u + cc];
            if (v < kWsMachines[mm].ctrls[cc].min_val || v > kWsMachines[mm].ctrls[cc].max_val) return 0;
        }
    }
    return 1;
}

/* Explicit preset load (Guard 4: invalid/empty keeps current live settings!) */
int load_preset_slot(AppState *s, uint32_t slot)
{
    if (slot >= WIDESKY_PRESET_COUNT) {
        set_status(s, "INVALID PRESET SLOT");
        return WS_ERR_BAD_SLOT;
    }
    const ws_preset_record *pr = &s->store.presets[slot];
    if (!pr->used) {
        set_status(s, "EMPTY SLOT - KEPT LIVE");
        return WS_ERR_BAD_SLOT;
    }
    if (!validate_snapshot(&pr->snap)) {
        set_status(s, "INVALID PRESET - KEPT LIVE");
        return WS_ERR_BAD_VALUE;
    }
    s->store.live = pr->snap;
    s->store.header.active_preset = (int32_t)slot;
    push_all_live(s);
    store_save(s);
    char buf[48];
    P->format(buf, sizeof(buf), "LOADED %02u", (unsigned)(slot + 1u));
    set_status(s, buf);
    return WS_ERR_OK;
}

/* Manual machine switch (Q3 + Q11: remembered 5 controls + Item 7 pre-delay!) */
void switch_machine_manual(AppState *s, uint32_t new_m)
{
    if (new_m >= WIDESKY_MACHINE_COUNT) new_m = WIDESKY_MACHINE_COUNT - 1u;
    s->store.live.core[WS_P_MACHINE] = (float)new_m;
    /* Keep decay clamped to new machine range (§11.3) */
    s->store.live.core[WS_P_DECAY] = ws_clampf(s->store.live.core[WS_P_DECAY],
                                               kWsMachines[new_m].decay_min_ms,
                                               kWsMachines[new_m].decay_max_ms);
    /* Load Item 7 factory pre-delay (§11.30) */
    s->store.live.core[WS_P_PREDELAY] = kWsMachines[new_m].fac_predelay_ms;
    /* Push machine + clamped decay + factory pre-delay + remembered 5 controls */
    push_all_live(s);
    store_save(s);
    s->dirty = 1;
}

/* ---- Knob Accelerator (Item 6 + Blocker 6 Q6) ----------------------------- */
float accel_step(AppState *s, uint32_t param_id, uint32_t unit_kind,
                 int32_t ev_val, float cur_val)
{
    int32_t dir = ev_val > 0 ? 1 : -1;
    int32_t mag = ev_val > 0 ? ev_val : -ev_val;

    if (s->accel.last_param_id != param_id ||
        s->accel.last_dir != dir ||
        s->accel.idle_frames > 15u) {
        s->accel.streak = 1u;
    } else {
        s->accel.streak += (uint32_t)mag;
    }
    s->accel.last_param_id = param_id;
    s->accel.last_dir = dir;
    s->accel.idle_frames = 0u;

    int tier = 0; /* 0=slow, 1=med, 2=fast */
    if (s->accel.streak >= 10u || mag >= 6) tier = 2;
    else if (s->accel.streak >= 4u || mag >= 3) tier = 1;

    float step = 1.0f;
    switch (unit_kind) {
        case WS_UNIT_CHOICE:  return (float)dir; /* always 1 click = 1 step */
        case WS_UNIT_PERCENT: step = (tier == 2) ? 10.0f : (tier == 1 ? 5.0f : 1.0f); break;
        case WS_UNIT_MS_SPRD: step = (tier == 2) ? 10.0f : (tier == 1 ? 5.0f : 1.0f); break;
        case WS_UNIT_PREDLY:
        case WS_UNIT_MS_TIME: step = (tier == 2) ? 100.0f : (tier == 1 ? 50.0f : 10.0f); break;
        case WS_UNIT_DECAY: {
            /* Q6: <1s -> 10/50/100ms, >=1s -> 100/500/1000ms (smooth down-cross at 1000ms) */
            int use_small = (cur_val < 1000.0f) || (dir < 0 && cur_val <= 1000.0f);
            if (use_small) step = (tier == 2) ? 100.0f : (tier == 1 ? 50.0f : 10.0f);
            else           step = (tier == 2) ? 1000.0f : (tier == 1 ? 500.0f : 100.0f);
            break;
        }
        default: break;
    }
    return step * (float)dir;
}

/* ---- SysEx Sending Helpers (2-chunk preset/live < 256 B) ------------------ */
void send_sysex_raw(uint32_t port, uint8_t cmd, uint8_t seq, const uint8_t *raw, uint32_t raw_len)
{
    uint8_t frame[WS_SYSEX_MAX_FRAME];
    uint32_t n = ws_sysex_build(cmd, seq, raw, raw_len, frame, sizeof(frame));
    if (n > 0u) P->midi_send(port, frame, n);
}

void send_ack(uint32_t port, uint8_t seq, uint8_t orig_cmd, uint8_t err, uint8_t d0, uint8_t d1)
{
    uint8_t raw[4] = {orig_cmd, err, d0, d1};
    send_sysex_raw(port, WS_CMD_ACK, seq, raw, 4u);
}

/* Proper member-based chunk senders */
void tx_preset_pair(AppState *s, uint32_t port, uint8_t seq, uint32_t slot)
{
    const ws_preset_record *pr = &s->store.presets[slot];
    uint8_t c0[WS_PRESET_CHUNK0_RAW];
    c0[0] = (uint8_t)slot;
    c0[1] = (uint8_t)WIDESKY_PRESET_COUNT;
    c0[2] = 0u;
    c0[3] = 2u;
    c0[4] = pr->used;
    for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) c0[5u + i] = (uint8_t)pr->name[i];
    uint32_t off = 21u;
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { ws_put_f32_le(c0 + off, pr->snap.core[i]); off += 4u; }
    for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { ws_put_f32_le(c0 + off, pr->snap.ctrls[i]); off += 4u; }
    send_sysex_raw(port, WS_CMD_PRESET_DATA, seq, c0, WS_PRESET_CHUNK0_RAW);

    uint8_t c1[WS_PRESET_CHUNK1_RAW];
    c1[0] = (uint8_t)slot;
    c1[1] = (uint8_t)WIDESKY_PRESET_COUNT;
    c1[2] = 1u;
    c1[3] = 2u;
    off = 4u;
    for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
        ws_put_f32_le(c1 + off, pr->snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i]);
        off += 4u;
    }
    send_sysex_raw(port, WS_CMD_PRESET_DATA, seq, c1, WS_PRESET_CHUNK1_RAW);
}

void tx_live_pair(AppState *s, uint32_t port, uint8_t seq)
{
    uint8_t c0[WS_LIVE_CHUNK0_RAW];
    c0[0] = 0u;
    c0[1] = 2u;
    c0[2] = (uint8_t)(s->store.header.active_preset < 0 ? 127 : s->store.header.active_preset);
    uint32_t off = 3u;
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { ws_put_f32_le(c0 + off, s->store.live.core[i]); off += 4u; }
    for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { ws_put_f32_le(c0 + off, s->store.live.ctrls[i]); off += 4u; }
    send_sysex_raw(port, WS_CMD_LIVE_DATA, seq, c0, WS_LIVE_CHUNK0_RAW);

    uint8_t c1[WS_LIVE_CHUNK1_RAW];
    c1[0] = 1u;
    c1[1] = 2u;
    off = 2u;
    for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
        ws_put_f32_le(c1 + off, s->store.live.ctrls[WS_PRESET_CHUNK0_CTRLS + i]);
        off += 4u;
    }
    send_sysex_raw(port, WS_CMD_LIVE_DATA, seq, c1, WS_LIVE_CHUNK1_RAW);
}

void tx_info(AppState *s, uint32_t port, uint8_t seq)
{
    int32_t ch = 0;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &ch) == RESONA_OK) s->midi_channel = ch;
    uint8_t raw[12];
    raw[0] = (uint8_t)WIDESKY_SCHEMA_VERSION;
    raw[1] = (uint8_t)WIDESKY_PRESET_COUNT;
    raw[2] = (uint8_t)(s->store.header.active_preset < 0 ? 127 : s->store.header.active_preset);
    raw[3] = (uint8_t)(s->midi_channel & 0xFF); /* 0=omni, 1..16 */
    raw[4] = (uint8_t)(s->module_ok ? 1u : 0u);
    raw[5] = (uint8_t)(s->store_ok ? 1u : 0u);
    raw[6] = (uint8_t)cur_packed_state(s);
    raw[7] = 0u; /* limiter_enabled = 0 first run */
    raw[8] = s->cpu_pct;
    raw[9] = s->in_lvl;
    raw[10] = s->out_lvl;
    raw[11] = (uint8_t)(s->store_writes & 0xFFu);
    send_sysex_raw(port, WS_CMD_INFO_DATA, seq, raw, sizeof(raw));
}

/* ---- SysEx Command Handler (channel-independent!) ------------------------- */
void handle_sysex(AppState *s, uint32_t port, const uint8_t *data, uint32_t len)
{
    uint8_t cmd = 0, seq = 0;
    uint8_t raw[WS_SYSEX_MAX_RAW];
    uint32_t raw_len = 0;
    int perr = ws_sysex_parse(data, len, &cmd, &seq, raw, sizeof(raw), &raw_len);
    if (perr != WS_ERR_OK) {
        if (len >= 6u && data[1] == WS_SYSEX_ID0 && data[2] == WS_SYSEX_ID1 && data[3] == WS_SYSEX_ID2) {
            send_ack(port, len > 6u ? data[6] : 0u, data[5], (uint8_t)perr, 0u, 0u);
        }
        return;
    }

    switch (cmd) {
        case WS_CMD_GET_INFO:
            tx_info(s, port, seq);
            send_ack(port, seq, cmd, WS_ERR_OK, 0u, 0u);
            break;

        case WS_CMD_READ_LIVE:
            tx_live_pair(s, port, seq);
            send_ack(port, seq, cmd, WS_ERR_OK, 0u, 0u);
            break;

        case WS_CMD_READ_ONE:
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            tx_preset_pair(s, port, seq, raw[0]);
            send_ack(port, seq, cmd, WS_ERR_OK, raw[0], 0u);
            break;

        case WS_CMD_READ_ALL:
            for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) {
                tx_preset_pair(s, port, seq, i);
            }
            send_ack(port, seq, cmd, WS_ERR_OK, (uint8_t)WIDESKY_PRESET_COUNT, 0u);
            break;

        case WS_CMD_WRITE_ONE:
        case WS_CMD_WRITE_ALL: {
            if (raw_len < 4u) { send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, 0u); break; }
            uint8_t slot = raw[0], total = raw[1], cidx = raw[2], ccnt = raw[3];
            if (slot >= WIDESKY_PRESET_COUNT || total != WIDESKY_PRESET_COUNT || ccnt != 2u || cidx >= 2u) {
                send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, slot, cidx);
                break;
            }
            if (cidx == 0u) {
                if (raw_len != WS_PRESET_CHUNK0_RAW) { send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, slot, 0u); break; }
                s->rx_preset.active = 1;
                s->rx_preset.slot = slot;
                s->rx_preset.has_mask = 1u;
                s->rx_preset.used = raw[4] ? 1u : 0u;
                for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) s->rx_preset.name[i] = (char)raw[5u + i];
                uint32_t off = 21u;
                for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { s->rx_preset.snap.core[i] = ws_get_f32_le(raw + off); off += 4u; }
                for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { s->rx_preset.snap.ctrls[i] = ws_get_f32_le(raw + off); off += 4u; }
                send_ack(port, seq, cmd, WS_ERR_OK, slot, 0u);
            } else {
                if (!s->rx_preset.active || s->rx_preset.slot != slot || s->rx_preset.has_mask != 1u || raw_len != WS_PRESET_CHUNK1_RAW) {
                    send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, slot, 1u);
                    break;
                }
                uint32_t off = 4u;
                for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
                    s->rx_preset.snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i] = ws_get_f32_le(raw + off);
                    off += 4u;
                }
                s->rx_preset.active = 0;
                if (!name_valid(s->rx_preset.name, WIDESKY_NAME_MAX)) {
                    send_ack(port, seq, cmd, WS_ERR_BAD_NAME, slot, 1u);
                    break;
                }
                if (s->rx_preset.used && !validate_snapshot(&s->rx_preset.snap)) {
                    send_ack(port, seq, cmd, WS_ERR_BAD_VALUE, slot, 1u);
                    break;
                }
                /* Guard 7 rejected: direct overwrite, no warning */
                ws_preset_record *dst = &s->store.presets[slot];
                dst->used = s->rx_preset.used;
                for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) dst->name[i] = s->rx_preset.name[i];
                dst->pad[0] = dst->pad[1] = dst->pad[2] = 0u;
                dst->snap = s->rx_preset.snap;
                if (store_save(s) != RESONA_OK) {
                    send_ack(port, seq, cmd, WS_ERR_STORAGE, slot, 1u);
                    break;
                }
                send_ack(port, seq, cmd, WS_ERR_OK, slot, 1u);
                s->dirty = 1;
            }
            break;
        }

        case WS_CMD_WRITE_LIVE: {
            if (raw_len < 2u) { send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, 0u); break; }
            uint8_t cidx = raw[0], ccnt = raw[1];
            if (ccnt != 2u || cidx >= 2u) { send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, cidx); break; }
            if (cidx == 0u && raw_len == WS_LIVE_CHUNK0_RAW) {
                s->rx_live.active = 1; s->rx_live.has_mask = 1u;
                uint32_t off = 3u;
                for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { s->rx_live.snap.core[i] = ws_get_f32_le(raw + off); off += 4u; }
                for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { s->rx_live.snap.ctrls[i] = ws_get_f32_le(raw + off); off += 4u; }
                send_ack(port, seq, cmd, WS_ERR_OK, 0u, 0u);
            } else if (cidx == 1u && s->rx_live.active && raw_len == WS_LIVE_CHUNK1_RAW) {
                uint32_t off = 2u;
                for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
                    s->rx_live.snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i] = ws_get_f32_le(raw + off);
                    off += 4u;
                }
                s->rx_live.active = 0;
                if (!validate_snapshot(&s->rx_live.snap)) {
                    send_ack(port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 1u);
                    break;
                }
                s->store.live = s->rx_live.snap;
                push_all_live(s);
                store_save(s);
                send_ack(port, seq, cmd, WS_ERR_OK, 0u, 1u);
                s->dirty = 1;
            } else {
                send_ack(port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, cidx);
            }
            break;
        }

        case WS_CMD_LIVE_PARAM: {
            if (raw_len < 5u || raw[0] >= WIDESKY_MODULE_PARAMS) {
                send_ack(port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u);
                break;
            }
            uint32_t idx = raw[0];
            float v = ws_get_f32_le(raw + 1u);
            if (!is_finite_f(v)) { send_ack(port, seq, cmd, WS_ERR_BAD_VALUE, (uint8_t)idx, 0u); break; }
            if (idx == WS_P_MACHINE) {
                uint32_t nm = (uint32_t)(ws_clampf(v, 0.0f, 11.0f) + 0.5f);
                switch_machine_manual(s, nm);
            } else if (idx == WS_P_DECAY) {
                uint32_t m = cur_machine(s);
                v = ws_clampf(v, kWsMachines[m].decay_min_ms, kWsMachines[m].decay_max_ms);
                s->store.live.core[WS_P_DECAY] = v;
                push_param(s, WS_P_DECAY, v);
                store_save(s);
            } else if (idx == WS_P_PREDELAY) {
                v = ws_clampf(v, 0.0f, WS_PREDELAY_MAX_MS);
                s->store.live.core[WS_P_PREDELAY] = v;
                push_param(s, WS_P_PREDELAY, v);
                store_save(s);
            } else if (idx == WS_P_MIX || idx == WS_P_TONE || idx == WS_P_MOD) {
                v = ws_clampf(v, 0.0f, 100.0f);
                s->store.live.core[idx] = v;
                push_param(s, idx, v);
                store_save(s);
            } else if (idx >= WS_P_CTRL1 && idx <= WS_P_CTRL5) {
                uint32_t m = cur_machine(s);
                uint32_t c = idx - WS_P_CTRL1;
                v = ws_clamp_ctrl(m, c, v, nullptr);
                s->store.live.ctrls[m * 5u + c] = v;
                push_param(s, idx, v);
                store_save(s);
            } else if (idx == WS_P_STATE) {
                int clamped = 0;
                uint32_t st = ws_normalize_state((uint32_t)(ws_clampf(v, 0.0f, 7.0f) + 0.5f), &clamped);
                s->store.live.core[WS_CORE_STATE] = (float)st;
                push_param(s, WS_P_STATE, (float)st);
                store_save(s);
            }
            /* Read back true clamped value in reply */
            uint8_t rb[5];
            rb[0] = (uint8_t)idx;
            float outv = (idx < WIDESKY_CORE_PARAMS - 1u) ? s->store.live.core[idx]
                       : (idx == WS_P_STATE) ? s->store.live.core[WS_CORE_STATE]
                       : s->store.live.ctrls[cur_machine(s) * 5u + (idx - WS_P_CTRL1)];
            ws_put_f32_le(rb + 1u, outv);
            send_ack(port, seq, cmd, WS_ERR_OK, (uint8_t)idx, 0u);
            send_sysex_raw(port, WS_CMD_LIVE_PARAM, seq, rb, 5u);
            s->dirty = 1;
            break;
        }

        case WS_CMD_SET_STATE: {
            if (raw_len < 1u) { send_ack(port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u); break; }
            int clamped = 0;
            uint32_t st = ws_normalize_state(raw[0], &clamped);
            s->store.live.core[WS_CORE_STATE] = (float)st;
            push_param(s, WS_P_STATE, (float)st);
            store_save(s);
            send_ack(port, seq, cmd, WS_ERR_OK, (uint8_t)st, (uint8_t)clamped);
            s->dirty = 1;
            break;
        }

        case WS_CMD_LOAD_PRESET: {
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            int rc = load_preset_slot(s, raw[0]);
            send_ack(port, seq, cmd, (uint8_t)rc, raw[0], 0u);
            if (rc == WS_ERR_OK) tx_live_pair(s, port, seq);
            break;
        }

        case WS_CMD_RENAME: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            uint8_t slot = raw[0], nlen = raw[1];
            if (nlen > WIDESKY_NAME_MAX || raw_len < (uint32_t)(2u + nlen)) {
                send_ack(port, seq, cmd, WS_ERR_BAD_NAME, slot, 0u);
                break;
            }
            if (!name_valid((const char *)(raw + 2u), nlen)) {
                send_ack(port, seq, cmd, WS_ERR_BAD_NAME, slot, 0u);
                break;
            }
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) {
                s->store.presets[slot].name[i] = (i < nlen) ? (char)raw[2u + i] : '\0';
            }
            int rc = store_save(s);
            send_ack(port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, slot, nlen);
            s->dirty = 1;
            break;
        }

        case WS_CMD_DELETE: {
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            s->store.presets[raw[0]].used = 0u;
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) s->store.presets[raw[0]].name[i] = '\0';
            int rc = store_save(s);
            send_ack(port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], 0u);
            s->dirty = 1;
            break;
        }

        case WS_CMD_COPY_PRESET: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT || raw[1] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            s->store.presets[raw[1]] = s->store.presets[raw[0]];
            int rc = store_save(s);
            send_ack(port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], raw[1]);
            s->dirty = 1;
            break;
        }

        case WS_CMD_REORDER: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT || raw[1] >= WIDESKY_PRESET_COUNT) {
                send_ack(port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            ws_preset_record tmp = s->store.presets[raw[0]];
            if (raw[0] < raw[1]) {
                for (uint32_t i = raw[0]; i < raw[1]; ++i) s->store.presets[i] = s->store.presets[i + 1u];
            } else if (raw[0] > raw[1]) {
                for (uint32_t i = raw[0]; i > raw[1]; --i) s->store.presets[i] = s->store.presets[i - 1u];
            }
            s->store.presets[raw[1]] = tmp;
            int rc = store_save(s);
            send_ack(port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], raw[1]);
            s->dirty = 1;
            break;
        }

        case WS_CMD_SET_MIDI_CH: {
            if (raw_len < 1u || raw[0] > 16u) {
                send_ack(port, seq, cmd, WS_ERR_BAD_MIDI_CH, 0u, 0u);
                break;
            }
            int rc = P->setting_set(RESONA_SETTING_MIDI_CHANNEL, (int32_t)raw[0]);
            if (rc == RESONA_OK) s->midi_channel = (int32_t)raw[0];
            send_ack(port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], 0u);
            s->dirty = 1;
            break;
        }

        default:
            send_ack(port, seq, cmd, WS_ERR_BAD_CMD, 0u, 0u);
            break;
    }
}

/* ---- MIDI CC / PC Handler (Guard 11 + Blocker 6 Q5/Q9) -------------------- */
void handle_midi(AppState *s, uint32_t port, const uint8_t *data, uint32_t len)
{
    if (!data || len == 0u) return;
    if (data[0] == 0xF0u) {
        handle_sysex(s, port, data, len); /* Channel-independent */
        return;
    }
    uint8_t status = data[0] & 0xF0u;
    uint8_t ch1    = (uint8_t)((data[0] & 0x0Fu) + 1u); /* 1..16 */

    /* Refresh global MIDI channel (0 = omni) */
    int32_t cfg = s->midi_channel;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &cfg) == RESONA_OK) s->midi_channel = cfg;
    if (s->midi_channel != 0 && ch1 != (uint8_t)s->midi_channel) return; /* Ignore other channels */

    if (status == 0xC0u && len >= 2u) { /* Program Change */
        if (s->renaming) {
            set_status(s, "PC IGNORED IN RENAME"); /* Guard 11 */
            return;
        }
        uint8_t pc = data[1] & 0x7Fu;
        if (pc >= WIDESKY_PRESET_COUNT) {
            set_status(s, "PC 12-127 IGNORED"); /* Detail 1 */
            return;
        }
        load_preset_slot(s, pc);
        return;
    }

    if (status == 0xB0u && len >= 3u) { /* Control Change */
        uint8_t cc = data[1] & 0x7Fu;
        uint8_t val = data[2] & 0x7Fu;
        uint32_t m = cur_machine(s);

        switch (cc) {
            case WS_CC_MACHINE: {
                uint32_t nm = (val >= WIDESKY_MACHINE_COUNT) ? (WIDESKY_MACHINE_COUNT - 1u) : val;
                switch_machine_manual(s, nm);
                break;
            }
            case WS_CC_DECAY: {
                float d = ws_cc_to_decay_ms(m, val, resona_log2f, resona_exp2f);
                s->store.live.core[WS_P_DECAY] = d;
                push_param(s, WS_P_DECAY, d);
                store_save(s);
                break;
            }
            case WS_CC_PREDELAY: {
                float pd = ws_cc_to_predelay_ms(val);
                s->store.live.core[WS_P_PREDELAY] = pd;
                push_param(s, WS_P_PREDELAY, pd);
                store_save(s);
                break;
            }
            case WS_CC_MIX: {
                float v = (float)val * (100.0f / 127.0f);
                s->store.live.core[WS_P_MIX] = v;
                push_param(s, WS_P_MIX, v);
                store_save(s);
                break;
            }
            case WS_CC_TONE: {
                float v = (float)val * (100.0f / 127.0f);
                s->store.live.core[WS_P_TONE] = v;
                push_param(s, WS_P_TONE, v);
                store_save(s);
                break;
            }
            case WS_CC_MOD: {
                float v = (float)val * (100.0f / 127.0f);
                s->store.live.core[WS_P_MOD] = v;
                push_param(s, WS_P_MOD, v);
                store_save(s);
                break;
            }
            case WS_CC_CTRL1: case WS_CC_CTRL2: case WS_CC_CTRL3:
            case WS_CC_CTRL4: case WS_CC_CTRL5: {
                uint32_t c = cc - WS_CC_CTRL1;
                const ws_ctrl_spec *cs = &kWsMachines[m].ctrls[c];
                float v = 0.0f;
                if (m == WS_M_SHIMMER && c == 0u) {
                    int idx = (val * 6u + 63u) / 127u;
                    v = (float)kWsShimmerSemitones[idx];
                } else {
                    v = cs->min_val + ((float)val / 127.0f) * (cs->max_val - cs->min_val);
                    v = ws_clamp_ctrl(m, c, v, nullptr);
                }
                s->store.live.ctrls[m * 5u + c] = v;
                push_param(s, WS_P_CTRL1 + c, v);
                store_save(s);
                break;
            }
            case WS_CC_FREEZE: {
                uint32_t st = cur_packed_state(s);
                if (val >= 64u) st = (st & ~WS_STATE_INFINITE) | WS_STATE_FREEZE;
                else            st &= ~WS_STATE_FREEZE;
                s->store.live.core[WS_CORE_STATE] = (float)st;
                push_param(s, WS_P_STATE, (float)st);
                store_save(s);
                break;
            }
            case WS_CC_INFINITE: {
                uint32_t st = cur_packed_state(s);
                if (val >= 64u) st = (st & ~WS_STATE_FREEZE) | WS_STATE_INFINITE;
                else            st &= ~WS_STATE_INFINITE;
                s->store.live.core[WS_CORE_STATE] = (float)st;
                push_param(s, WS_P_STATE, (float)st);
                store_save(s);
                break;
            }
            default:
                return; /* Unknown CC ignored */
        }
        s->dirty = 1;
    }
}

/* ---- Screen Formatting & Drawing (320x172, FULL names per Q7!) ------------ */
void fmt_decay(char *out, uint32_t cap, float ms)
{
    if (ms < 1000.0f) P->format(out, cap, "%d ms", (int)(ms + 0.5f));
    else {
        int tenths = (int)(ms * 0.01f + 0.5f);
        P->format(out, cap, "%d.%d s", tenths / 10, tenths % 10);
    }
}

void fmt_ctrl_val(char *out, uint32_t cap, uint32_t m, uint32_t c, float v)
{
    const ws_ctrl_spec *cs = &kWsMachines[m].ctrls[c];
    if (m == WS_M_SHIMMER && c == 0u) {
        int st = (int)ws_clamp_shimmer_pitch(v, nullptr);
        P->format(out, cap, st > 0 ? "+%d st" : "%d st", st);
    } else if (m == WS_M_NONLINEAR && c == 0u) {
        int idx = (int)(ws_clampf(v, 0.0f, 2.0f) + 0.5f);
        P->format(out, cap, "%s", kWsNonlinearShapes[idx]);
    } else if (m == WS_M_MAGNETO && c == 2u) {
        P->format(out, cap, "%d", (int)(ws_clampf(v, 2.0f, 4.0f) + 0.5f));
    } else if (cs->unit_kind == WS_UNIT_PERCENT) {
        P->format(out, cap, "%d%%", (int)(v + 0.5f));
    } else {
        P->format(out, cap, "%d ms", (int)(v + 0.5f));
    }
}

void draw_header(AppState *s, resona_ui *ui)
{
    uint32_t m = cur_machine(s);
    uint32_t st = cur_packed_state(s);
    char line[48];
    ui->rect(ui->ctx, 0, 0, 320, 22, kColBar);
    P->format(line, sizeof(line), "WIDESKY  %s", kWsMachines[m].name);
    ui->text(ui->ctx, 6, 7, 1, kColAccent, line);
    if (st & WS_STATE_FREEZE) ui->text(ui->ctx, 190, 7, 1, kColFreeze, "FRZ");
    else if (st & WS_STATE_INFINITE) ui->text(ui->ctx, 190, 7, 1, kColInf, "INF");
    ui->text(ui->ctx, 222, 7, 1, (st & WS_STATE_REVERB_ON) ? kColOk : kColWarn,
             (st & WS_STATE_REVERB_ON) ? "ON" : "OFF");
    int act = s->store.header.active_preset;
    P->format(line, sizeof(line), "P%02d", act >= 0 ? act + 1 : 0);
    ui->text(ui->ctx, 256, 7, 1, kColText, line);
    P->format(line, sizeof(line), "%u%%", (unsigned)s->dsp_load_pct);
    ui->text(ui->ctx, 288, 7, 1, s->dsp_load_pct > 80 ? kColWarn : kColMuted, line);
}

void draw_footer(AppState *s, resona_ui *ui)
{
    ui->rect(ui->ctx, 0, 152, 320, 20, kColBar);
    if (s->status_timer > 0u && s->status_msg[0]) {
        ui->text(ui->ctx, 6, 158, 1, kColSel, s->status_msg);
    } else if (!s->module_ok) {
        ui->text(ui->ctx, 6, 158, 1, kColWarn, "WARN: WIDESKY MODULE NOT IN SLOT");
    } else if (s->fx_tripped) {
        ui->text(ui->ctx, 6, 158, 1, kColWarn, "MODULE TRIPPED");
    } else if (s->global_bypass) {
        ui->text(ui->ctx, 6, 158, 1, kColWarn, "GLOBAL BYPASS ON");
    } else if (!s->pgm_enabled) {
        ui->text(ui->ctx, 6, 158, 1, kColWarn, "PRESET DISABLED");
    } else if (!s->fx_enabled) {
        ui->text(ui->ctx, 6, 158, 1, kColWarn, "EFFECT DISABLED");
    } else {
        const char *tabs[PAGE_COUNT] = {"CORE", "CTRLS", "PRESETS", "INFO"};
        for (uint32_t i = 0; i < PAGE_COUNT; ++i) {
            ui->text(ui->ctx, 8 + (int)i * 68, 158, 1, i == s->page ? kColAccent : kColMuted, tabs[i]);
        }
        if (s->push_fail_count > 0u) ui->text(ui->ctx, 282, 158, 1, kColWarn, "PERR");
        else ui->text(ui->ctx, 282, 158, 1, kColMuted, "LIM:0");
    }
}

void draw_screen(AppState *s)
{
    uint16_t *px; uint32_t stride;
    resona_ui *ui = P->screen_begin(&px, &stride);
    ui->clear(ui->ctx, kColBg);
    draw_header(s, ui);

    uint32_t m = cur_machine(s);
    uint32_t st = cur_packed_state(s);
    char val[32], line[48];

    if (s->renaming) {
        ui->text(ui->ctx, 10, 34, 1, kColSel, "RENAME PRESET (MAX 16, PC LOCKED)");
        ui->rect(ui->ctx, 10, 56, 300, 30, kColCard);
        for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) {
            char ch[2] = { s->rename_buf[i] ? s->rename_buf[i] : '_', '\0' };
            uint16_t col = (i == s->rename_pos) ? kColSel : kColText;
            ui->text(ui->ctx, 18 + (int)i * 18, 65, 2, col, ch);
        }
        ui->text(ui->ctx, 10, 102, 1, kColMuted, "SEL:MOVE  CUS:CHAR  CUS CLK:NEXT  SEL CLK:SAVE");
    } else if (s->page == PAGE_CORE) {
        const char *labels[7] = {"Machine", "Decay (RT60)", "Pre-delay", "Mix", "Tone", "Modulation", "Reverb"};
        for (uint32_t i = 0; i < 7u; ++i) {
            int y = 28 + (int)i * 17;
            int sel = (s->cursor == i);
            uint16_t lc = sel ? (s->editing ? kColSel : kColAccent) : kColMuted;
            if (i == 5u && kWsMachines[m].mod_fixed) lc = kColMuted; /* Reflections dimmed */
            ui->text(ui->ctx, 10, y, 1, lc, labels[i]);
            switch (i) {
                case 0: P->format(val, sizeof(val), "%s", kWsMachines[m].name); break;
                case 1: fmt_decay(val, sizeof(val), s->store.live.core[WS_P_DECAY]); break;
                case 2: P->format(val, sizeof(val), "%d ms", (int)(s->store.live.core[WS_P_PREDELAY] + 0.5f)); break;
                case 3: P->format(val, sizeof(val), "%d%%", (int)(s->store.live.core[WS_P_MIX] + 0.5f)); break;
                case 4: P->format(val, sizeof(val), "%d%%", (int)(s->store.live.core[WS_P_TONE] + 0.5f)); break;
                case 5:
                    if (kWsMachines[m].mod_fixed) P->format(val, sizeof(val), "%d%% FIXED", (int)(s->store.live.core[WS_P_MOD] + 0.5f));
                    else P->format(val, sizeof(val), "%d%%", (int)(s->store.live.core[WS_P_MOD] + 0.5f));
                    break;
                default: P->format(val, sizeof(val), "%s", (st & WS_STATE_REVERB_ON) ? "ON" : "OFF"); break;
            }
            ui->text(ui->ctx, 180, y, 1, sel ? kColText : kColMuted, val);
            if (sel) ui->rect(ui->ctx, 4, y, 3, 9, s->editing ? kColSel : kColAccent);
        }
        if (kWsMachines[m].is_approx) {
            ui->text(ui->ctx, 10, 142, 1, kColMuted, kWsMachines[m].approx_label);
        }
    } else if (s->page == PAGE_CTRLS) {
        /* ALL FIVE machine controls together on ONE page with FULL names (Q7)! */
        for (uint32_t c = 0; c < WIDESKY_CTRL_PER_MACHINE; ++c) {
            int y = 28 + (int)c * 24;
            int sel = (s->cursor == c);
            ui->rect(ui->ctx, 6, y - 2, 308, 21, sel ? kColCard : kColBg);
            ui->text(ui->ctx, 12, y + 3, 1, sel ? (s->editing ? kColSel : kColAccent) : kColText,
                     kWsMachines[m].ctrls[c].name); /* FULL un-shortened name! */
            fmt_ctrl_val(val, sizeof(val), m, c, s->store.live.ctrls[m * 5u + c]);
            ui->text(ui->ctx, 240, y + 3, 1, sel ? kColText : kColMuted, val);
            if (sel) ui->rect(ui->ctx, 6, y - 2, 3, 21, s->editing ? kColSel : kColAccent);
        }
    } else if (s->page == PAGE_PRESETS) {
        for (uint32_t row = 0; row < 6u; ++row) {
            for (uint32_t col = 0; col < 2u; ++col) {
                uint32_t slot = col * 6u + row;
                int x = 8 + (int)col * 156;
                int y = 28 + (int)row * 19;
                int sel = (s->preset_cursor == slot);
                ui->rect(ui->ctx, x, y - 1, 148, 17, sel ? kColCard : kColBg);
                char nm[WIDESKY_NAME_MAX + 1];
                for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) nm[i] = s->store.presets[slot].name[i];
                nm[WIDESKY_NAME_MAX] = '\0';
                P->format(line, sizeof(line), "%02u %s", (unsigned)(slot + 1u),
                          s->store.presets[slot].used ? nm : "(empty)");
                ui->text(ui->ctx, x + 4, y + 3, 1, sel ? kColSel : kColText, line);
            }
        }
        ui->text(ui->ctx, 8, 142, 1, kColMuted, "SEL 1x:NEXT  2x:LOAD  CUS:SAVE+RENAME");
    } else {
        uint16_t mod_col = kColWarn;
        if (!s->module_ok) {
            P->format(line, sizeof(line), "Module: NOT IN SLOT");
        } else if (s->fx_tripped) {
            P->format(line, sizeof(line), "Module: TRIPPED (fx %u)", (unsigned)s->module_effect);
        } else if (s->global_bypass) {
            P->format(line, sizeof(line), "Module: GLOBAL BYPASS");
        } else if (!s->pgm_enabled) {
            P->format(line, sizeof(line), "Module: PRESET OFF");
        } else if (!s->fx_enabled) {
            P->format(line, sizeof(line), "Module: EFFECT OFF");
        } else {
            P->format(line, sizeof(line), "Module: OK (fx %u, Route A)", (unsigned)s->module_effect);
            mod_col = kColOk;
        }
        ui->text(ui->ctx, 10, 32, 1, mod_col, line);
        P->format(line, sizeof(line), "Param TX: %u ok / %u err (rc %d)",
                  (unsigned)s->push_ok_count, (unsigned)s->push_fail_count, (int)s->last_push_rc);
        ui->text(ui->ctx, 10, 50, 1, s->push_fail_count ? kColWarn : kColText, line);
        P->format(line, sizeof(line), "Store: %u / 4096 B  (%s)", (unsigned)sizeof(ws_store_blob),
                  s->store_ok ? "OK" : "READ ERR");
        ui->text(ui->ctx, 10, 68, 1, s->store_ok ? kColText : kColWarn, line);
        if (s->midi_channel == 0) P->format(line, sizeof(line), "Global MIDI Ch: Omni (0)");
        else P->format(line, sizeof(line), "Global MIDI Ch: %d", (int)s->midi_channel);
        ui->text(ui->ctx, 10, 86, 1, kColText, line);
        P->format(line, sizeof(line), "Load: %u%%  In:%u Out:%u  LIM:OFF",
                  (unsigned)s->dsp_load_pct, (unsigned)s->in_lvl, (unsigned)s->out_lvl);
        ui->text(ui->ctx, 10, 104, 1, kColMuted, line);
        ui->text(ui->ctx, 10, 122, 1, kColMuted, "PRESETS: SEL 1x:NEXT  2x:LOAD  CUS:SAVE");
    }

    draw_footer(s, ui);
    P->screen_present(0, 0, 320, 172);
    s->dirty = 0;
}

/* ---- Encoder Events ------------------------------------------------------- */
void handle_input(AppState *s, const resona_event *ev)
{
    /* Long-presses: mutually exclusive Freeze / Infinite (NO long-press reset!) */
    if (ev->kind == RESONA_EVENT_LONG) {
        cancel_sel_click(s);
        uint32_t st = cur_packed_state(s);
        if (ev->input == RESONA_INPUT_CUSTOMIZE) {
            st = ws_toggle_freeze(st);
            set_status(s, (st & WS_STATE_FREEZE) ? "FREEZE ON" : "FREEZE RELEASED");
        } else {
            st = ws_toggle_infinite(st);
            set_status(s, (st & WS_STATE_INFINITE) ? "INFINITE ON" : "INFINITE RELEASED");
        }
        s->store.live.core[WS_CORE_STATE] = (float)st;
        push_param(s, WS_P_STATE, (float)st);
        store_save(s);
        s->dirty = 1;
        return;
    }

    /* Rename editor mode */
    if (s->renaming) {
        if (ev->kind == RESONA_EVENT_TURN && ev->input == RESONA_INPUT_SELECTOR) {
            int p = (int)s->rename_pos + ev->value;
            if (p < 0) p = 0;
            if (p >= (int)WIDESKY_NAME_MAX) p = (int)WIDESKY_NAME_MAX - 1;
            s->rename_pos = (uint32_t)p;
        } else if (ev->kind == RESONA_EVENT_TURN && ev->input == RESONA_INPUT_CUSTOMIZE) {
            char c = s->rename_buf[s->rename_pos];
            int idx = 0;
            for (uint32_t i = 0; i < kRenameAlphaLen; ++i) if (kRenameAlphabet[i] == c) { idx = (int)i; break; }
            idx = (idx + ev->value) % (int)kRenameAlphaLen;
            if (idx < 0) idx += (int)kRenameAlphaLen;
            s->rename_buf[s->rename_pos] = kRenameAlphabet[idx];
        } else if (ev->kind == RESONA_EVENT_CLICK && ev->input == RESONA_INPUT_CUSTOMIZE) {
            s->rename_pos = (s->rename_pos + 1u) % WIDESKY_NAME_MAX;
        } else if (ev->kind == RESONA_EVENT_CLICK && ev->input == RESONA_INPUT_SELECTOR) {
            ws_preset_record *pr = &s->store.presets[s->rename_slot];
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) pr->name[i] = s->rename_buf[i];
            store_save(s);
            s->renaming = 0;
            set_status(s, "SAVED & RENAMED");
        }
        s->dirty = 1;
        return;
    }

    /* Preset page: SELECTOR double-click loads & stays; single-click waits ~350 ms then advances. */
    if (ev->kind == RESONA_EVENT_CLICK && ev->input == RESONA_INPUT_SELECTOR) {
        if (s->page == PAGE_PRESETS) {
            uint32_t age = s->frame_count - s->sel_click_frame;
            if (s->sel_click_pending && age >= 4u && age <= 11u) {
                cancel_sel_click(s);
                load_preset_slot(s, s->preset_cursor);
            } else if (!s->sel_click_pending) {
                s->sel_click_pending = 1u;
                s->sel_click_frame = s->frame_count;
            }
            s->dirty = 1;
            return;
        }
        advance_page(s);
        return;
    }

    /* CUSTOMIZE click */
    if (ev->kind == RESONA_EVENT_CLICK && ev->input == RESONA_INPUT_CUSTOMIZE) {
        cancel_sel_click(s);
        if (s->page == PAGE_PRESETS) {
            /* Direct overwrite (Guard 7 rejected!) then open rename editor */
            uint32_t slot = s->preset_cursor;
            ws_preset_record *pr = &s->store.presets[slot];
            pr->used = 1u;
            pr->snap = s->store.live;
            s->store.header.active_preset = (int32_t)slot;
            store_save(s);
            s->renaming = 1;
            s->rename_slot = slot;
            s->rename_pos = 0u;
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) s->rename_buf[i] = pr->name[i];
            s->rename_buf[WIDESKY_NAME_MAX] = '\0';
        } else if (s->page == PAGE_INFO) {
            s->page = PAGE_CORE;
        } else {
            s->editing = !s->editing;
        }
        s->dirty = 1;
        return;
    }

    /* Turns */
    if (ev->kind == RESONA_EVENT_TURN) {
        cancel_sel_click(s);
        if (ev->input == RESONA_INPUT_SELECTOR && s->page == PAGE_PRESETS) {
            int p = (int)s->preset_cursor + ev->value;
            if (p >= (int)WIDESKY_PRESET_COUNT) {
                s->page = PAGE_INFO;
                s->cursor = 0u;
            } else if (p < 0) {
                s->page = PAGE_CTRLS;
                s->cursor = WIDESKY_CTRL_PER_MACHINE - 1u;
            } else {
                s->preset_cursor = (uint32_t)p;
            }
            s->dirty = 1;
            return;
        }
        if (ev->input == RESONA_INPUT_SELECTOR) {
            if (s->page == PAGE_INFO) {
                s->page = (ev->value > 0) ? PAGE_CORE : PAGE_PRESETS;
                s->cursor = 0u;
                if (s->page == PAGE_PRESETS) s->preset_cursor = WIDESKY_PRESET_COUNT - 1u;
            } else {
                int maxc = (s->page == PAGE_CORE) ? 7 : (int)WIDESKY_CTRL_PER_MACHINE;
                int nc = (int)s->cursor + ev->value;
                if (nc >= maxc) {
                    s->page = (s->page + 1u) % PAGE_COUNT;
                    s->cursor = 0u;
                    if (s->page == PAGE_PRESETS) s->preset_cursor = 0u;
                } else if (nc < 0) {
                    s->page = (s->page + PAGE_COUNT - 1u) % PAGE_COUNT;
                    if (s->page == PAGE_CORE) s->cursor = 6u;
                    else if (s->page == PAGE_CTRLS) s->cursor = WIDESKY_CTRL_PER_MACHINE - 1u;
                    else if (s->page == PAGE_PRESETS) s->preset_cursor = WIDESKY_PRESET_COUNT - 1u;
                    else s->cursor = 0u;
                } else {
                    s->cursor = (uint32_t)nc;
                }
            }
            s->dirty = 1;
            return;
        }
        /* CUSTOMIZE turn edits the selected parameter directly with acceleration */
        uint32_t m = cur_machine(s);
        if (s->page == PAGE_CORE) {
            switch (s->cursor) {
                case 0: {
                    int nm = (int)m + (ev->value > 0 ? 1 : -1);
                    if (nm < 0) nm = 0;
                    if (nm >= (int)WIDESKY_MACHINE_COUNT) nm = (int)WIDESKY_MACHINE_COUNT - 1;
                    if ((uint32_t)nm != m) switch_machine_manual(s, (uint32_t)nm);
                    break;
                }
                case 1: {
                    float d = s->store.live.core[WS_P_DECAY];
                    float delta = accel_step(s, 1u, WS_UNIT_DECAY, ev->value, d);
                    d = ws_clampf(d + delta, kWsMachines[m].decay_min_ms, kWsMachines[m].decay_max_ms);
                    s->store.live.core[WS_P_DECAY] = d;
                    push_param(s, WS_P_DECAY, d);
                    store_save(s);
                    break;
                }
                case 2: {
                    float pd = s->store.live.core[WS_P_PREDELAY];
                    float delta = accel_step(s, 2u, WS_UNIT_PREDLY, ev->value, pd);
                    pd = ws_clampf(pd + delta, 0.0f, WS_PREDELAY_MAX_MS);
                    s->store.live.core[WS_P_PREDELAY] = pd;
                    push_param(s, WS_P_PREDELAY, pd);
                    store_save(s);
                    break;
                }
                case 3:
                case 4:
                case 5: {
                    uint32_t pi = s->cursor;
                    float v = s->store.live.core[pi];
                    float delta = accel_step(s, pi, WS_UNIT_PERCENT, ev->value, v);
                    v = ws_clampf(v + delta, 0.0f, 100.0f);
                    s->store.live.core[pi] = v;
                    push_param(s, pi, v);
                    store_save(s);
                    break;
                }
                case 6: {
                    uint32_t st = cur_packed_state(s) ^ WS_STATE_REVERB_ON;
                    s->store.live.core[WS_CORE_STATE] = (float)st;
                    push_param(s, WS_P_STATE, (float)st);
                    store_save(s);
                    break;
                }
                default: break;
            }
        } else if (s->page == PAGE_CTRLS && s->cursor < WIDESKY_CTRL_PER_MACHINE) {
            uint32_t c = s->cursor;
            const ws_ctrl_spec *cs = &kWsMachines[m].ctrls[c];
            float v = s->store.live.ctrls[m * 5u + c];
            if (m == WS_M_SHIMMER && c == 0u) {
                int idx = ws_shimmer_index(v) + (ev->value > 0 ? 1 : -1);
                if (idx < 0) idx = 0;
                if (idx > 6) idx = 6;
                v = (float)kWsShimmerSemitones[idx];
            } else {
                float delta = accel_step(s, 100u + c, cs->unit_kind, ev->value, v);
                v = ws_clamp_ctrl(m, c, v + delta, nullptr);
            }
            s->store.live.ctrls[m * 5u + c] = v;
            push_param(s, WS_P_CTRL1 + c, v);
            store_save(s);
        }
        s->dirty = 1;
    }
}

/* ---- Platform Callbacks --------------------------------------------------- */
int app_init(void *state, const resona_platform *platform)
{
    AppState *s = static_cast<AppState *>(state);
    P = platform;
    s->page = PAGE_CORE;
    s->cursor = 0u;
    s->preset_cursor = 0u;
    s->store_ok = 0;
    s->accel.idle_frames = 999u;
    s->frame_count = 0u;
    s->sel_click_pending = 0u;
    s->sel_click_frame = 0u;
    s->load_job_id = 0u;
    s->load_attempts = 0u;
    s->load_retry_frame = kLoadRetryDelayFrames;
    s->fx_enabled = 0u;
    s->fx_tripped = 0u;
    s->pgm_enabled = 1u;
    s->global_bypass = 0u;
    s->push_ok_count = 0u;
    s->push_fail_count = 0u;
    s->last_push_rc = RESONA_OK;
    s->dsp_load_pct = 0u;

    int32_t ch = 1;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &ch) == RESONA_OK) s->midi_channel = ch;
    else s->midi_channel = 1;

    uint32_t cap = P->app_store_size();
    if (cap >= sizeof(ws_store_blob) &&
        P->app_store_read(0u, &s->store, sizeof(ws_store_blob)) == RESONA_OK) {
        if (s->store.header.magic == WIDESKY_STORE_MAGIC &&
            s->store.header.version == WIDESKY_SCHEMA_VERSION &&
            s->store.header.preset_count == WIDESKY_PRESET_COUNT &&
            s->store.header.crc32 == store_crc(&s->store)) {
            s->store_ok = 1;
            /* Guard 12: boot releases Freeze & Infinite, preserves Reverb ON/OFF + live + 12 presets */
            s->store.live.core[WS_CORE_STATE] = (float)(cur_packed_state(s) & WS_STATE_REVERB_ON);
        } else if (s->store.header.magic == 0u || s->store.header.magic == 0xFFFFFFFFu) {
            /* First run: write 12 factory presets */
            init_factory_store(s);
            store_save(s);
            set_status(s, "FIRST RUN: 12 PRESETS READY");
        } else {
            /* Corrupt read: plain message while sound continues (Guard 12) */
            init_factory_store(s);
            s->store_ok = 0;
            set_status(s, "STORE READ ERR - DEFAULTS LIVE");
        }
    } else {
        init_factory_store(s);
        s->store_ok = 0;
        set_status(s, "STORE UNAVAILABLE");
    }

    ensure_module_loaded(s);
    P->timer_start(1u, 250u, 0u);
    s->dirty = 1;
    P->log("WideSky Box App initialized");
    return 0;
}

void app_event(void *state, const resona_app_event *ev)
{
    AppState *s = static_cast<AppState *>(state);
    if (!ev) return;
    if (ev->kind == RESONA_APP_EV_INPUT) {
        handle_input(s, &ev->u.input);
    } else if (ev->kind == RESONA_APP_EV_MIDI) {
        handle_midi(s, ev->u.midi.port, ev->u.midi.data, ev->u.midi.len);
    } else if (ev->kind == RESONA_APP_EV_CHANGED) {
        if (ev->u.changed.what == RESONA_CHANGED_PROGRAM_JOB) {
            poll_load_job(s);
            s->dirty = 1;
        } else if (ev->u.changed.what == RESONA_CHANGED_CHAIN || ev->u.changed.what == RESONA_CHANGED_PRESET ||
                   ev->u.changed.what == RESONA_CHANGED_EFFECT) {
            int was_ok = s->module_ok;
            detect_module(s);
            if (s->module_ok && !was_ok) push_all_live(s);
            s->dirty = 1;
        } else if (ev->u.changed.what == RESONA_CHANGED_GLOBAL) {
            int32_t ch = 0;
            if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &ch) == RESONA_OK) s->midi_channel = ch;
            int32_t byp = 0;
            if (P->setting_get(RESONA_SETTING_BYPASS, &byp) == RESONA_OK) s->global_bypass = byp ? 1u : 0u;
            s->dirty = 1;
        }
    } else if (ev->kind == RESONA_APP_EV_AUDIO) {
        int was_ok = s->module_ok;
        detect_module(s);
        if (s->module_ok && !was_ok) push_all_live(s);
        s->dirty = 1;
    } else if (ev->kind == RESONA_APP_EV_TIMER) {
        detect_module(s);
        refresh_meters_and_load(s);
        s->dirty = 1;
    }
}

void app_frame(void *state, uint32_t ms)
{
    AppState *s = static_cast<AppState *>(state);
    (void)ms;
    s->frame_count++;
    if ((s->frame_count % 3u) == 0u) {
        refresh_meters_and_load(s);
    }
    poll_load_job(s);
    if (!s->module_ok && !s->load_job_id &&
        s->load_attempts < kMaxLoadAttempts &&
        s->frame_count >= s->load_retry_frame) {
        ensure_module_loaded(s);
    }
    if (s->sel_click_pending && (s->frame_count - s->sel_click_frame) > 11u) {
        cancel_sel_click(s);
        if (s->page == PAGE_PRESETS && !s->renaming) {
            advance_page(s);
        }
    }
    s->accel.idle_frames++;
    if (s->status_timer > 0u) {
        if (--s->status_timer == 0u) s->dirty = 1;
    }
    if (s->dirty) draw_screen(s);
}

const resona_app kApp = {
    RESONA_PLATFORM_VERSION,
    sizeof(resona_app),
    WIDESKY_APP_ID,
    "WideSky",
    WIDESKY_VERSION_STR,
    sizeof(AppState),
    0u,
    app_init,
    app_event,
    app_frame
};

} /* namespace */

extern "C" RESONA_EXPORT const resona_app *resona_app_get(void) { return &kApp; }
