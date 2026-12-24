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
enum { PAGE_CORE = 0, PAGE_CTRLS = 1, PAGE_PRESETS = 2, PAGE_INFO = 3, PAGE_MIDI_LEARN = 4, PAGE_COUNT = 5 };

/* MIDI Learn UI target list: 20 CC targets + 12 preset PCs + 12 direct presets + 4 trailing rows */
static constexpr uint32_t kLearnRowTargetEnd = WS_LEARN_CC_TARGETS; /* 20 */
static constexpr uint32_t kLearnRowPcEnd     = WS_LEARN_CC_TARGETS + WIDESKY_PRESET_COUNT; /* 32 */
static constexpr uint32_t kLearnRowDirectEnd = kLearnRowPcEnd + WS_LEARN_DIRECT_MAX; /* 44 */
static constexpr uint32_t kLearnRowType      = kLearnRowDirectEnd + 0u; /* 44 */
static constexpr uint32_t kLearnRowDirSlot   = kLearnRowDirectEnd + 1u; /* 45 */
static constexpr uint32_t kLearnRowClearOne  = kLearnRowDirectEnd + 2u; /* 46 */
static constexpr uint32_t kLearnRowResetAll  = kLearnRowDirectEnd + 3u; /* 47 */
static constexpr uint32_t kLearnRowCount     = kLearnRowDirectEnd + 4u; /* 48 */

static const char *const kLearnTargetNames[WS_LEARN_CC_TARGETS] = {
    "Reverb ON/OFF", "Freeze", "Infinite", "Limiter ON/OFF",
    "Machine", "Decay", "Pre-delay", "Mix", "Tone", "Modulation",
    "Limiter Ceil", "Limiter Knee", "Preset Knob",
    "Ctrl 1", "Ctrl 2", "Ctrl 3", "Ctrl 4", "Ctrl 5",
    "Preset Next", "Preset Prev"
};

/* Preset page SELECTOR double-click window (DESIGN.md §13 item 54) */
static constexpr uint32_t kSelDoubleClickMs = 350u;

struct AccelState {
    uint32_t last_param_id;
    int32_t  last_dir;
    uint32_t streak;
    uint32_t idle_frames;
};

static constexpr uint32_t kParticleCount = 1500u;
static constexpr uint32_t kIdleVizMs     = 10000u;

struct Particle {
    int16_t  x_q4;       /* base pixel X * 16 (4..316) */
    int16_t  spread_q4;  /* triangular vertical offset * 16 (less-thick middle row) */
    uint16_t phase;      /* 0..65535 */
    uint16_t drift;      /* 0..65535 */
    uint8_t  col_idx;    /* 0=cyan, 1=white, 2=orange */
    uint8_t  size;       /* 1 or 2 px fine dot */
};

static constexpr uint32_t kBleTxQueueCap = 12u;
struct BleTxItem {
    uint8_t port;
    uint16_t len;
    uint8_t data[WS_SYSEX_MAX_FRAME];
};

struct ChunkAssembly {
    int      active;
    uint8_t  cmd;
    uint8_t  slot;
    uint8_t  has_mask;
    uint8_t  used;
    uint8_t  lim_on;
    uint8_t  lim_ceil;
    uint8_t  lim_knee;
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
    uint32_t      idle_ms;
    uint32_t      viz_t_ms;
    uint32_t      viz_accum_ms;
    uint8_t       viz_active;
    float         viz_hit;
    uint32_t      uptime_ms;
    uint32_t      store_dirty_ms;
    uint8_t       store_dirty;
    uint32_t      block_frames;
    uint32_t      sample_rate;
    uint32_t      midi_send_err;
    uint8_t       ble_tx_head;
    uint8_t       ble_tx_tail;
    uint8_t       ble_tx_count;
    BleTxItem     ble_tx[kBleTxQueueCap];
    uint8_t       read_all_active;
    uint8_t       read_all_slot;
    uint8_t       read_all_seq;
    uint32_t      read_all_port;
    uint8_t       learn_active;
    uint8_t       learn_kind;
    uint8_t       learn_idx;
    uint8_t       learn_slot;
    uint32_t      learn_reply_port;
    uint8_t       learn_reply_seq;
    uint8_t       learn_from_editor;
    uint8_t       learn_ui_open;
    uint8_t       learn_ui_row;
    uint8_t       learn_ui_last_kind;
    uint8_t       learn_ui_last_idx;
    uint8_t       learn_ui_last_target;
    uint8_t       learn_ui_last_direct;
    uint8_t       learn_ui_reset_confirm;
    int16_t       sin_lut[256];
    Particle      particles[kParticleCount];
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
    return ws_crc32(&b->live, sizeof(ws_snapshot) + sizeof(b->presets) + sizeof(b->midi_learn));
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
    s->store_dirty = 0u;
    return RESONA_OK;
}

void mark_store_dirty(AppState *s)
{
    s->store_dirty = 1u;
    s->store_dirty_ms = s->uptime_ms + 500u;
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
    ws_midi_learn_init_defaults(&s->store.midi_learn);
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

void get_live_limiter(const AppState *s, uint8_t *on_out, uint8_t *ceil_out, uint8_t *knee_out)
{
    uint32_t r = s->store.header.reserved[0];
    if ((r & (1u << 24)) == 0u) {
        if (on_out)   *on_out   = (uint8_t)WS_LIM_DEFAULT_ON;
        if (ceil_out) *ceil_out = (uint8_t)WS_LIM_DEFAULT_CEIL;
        if (knee_out) *knee_out = (uint8_t)WS_LIM_DEFAULT_KNEE;
        return;
    }
    uint8_t on = (uint8_t)(r & 1u);
    uint8_t cl = (uint8_t)((r >> 8) & 0x7Fu);
    uint8_t kn = (uint8_t)((r >> 16) & 0x7Fu);
    if (cl < WS_LIM_CEIL_MIN) cl = (uint8_t)WS_LIM_CEIL_MIN;
    if (cl > WS_LIM_CEIL_MAX) cl = (uint8_t)WS_LIM_CEIL_MAX;
    if (kn > WS_LIM_KNEE_MAX) kn = (uint8_t)WS_LIM_KNEE_MAX;
    if (on_out)   *on_out   = on;
    if (ceil_out) *ceil_out = cl;
    if (knee_out) *knee_out = kn;
}

void set_live_limiter(AppState *s, uint8_t on, uint8_t ceil_pct, uint8_t knee_pct)
{
    if (ceil_pct < WS_LIM_CEIL_MIN) ceil_pct = (uint8_t)WS_LIM_CEIL_MIN;
    if (ceil_pct > WS_LIM_CEIL_MAX) ceil_pct = (uint8_t)WS_LIM_CEIL_MAX;
    if (knee_pct > WS_LIM_KNEE_MAX) knee_pct = (uint8_t)WS_LIM_KNEE_MAX;
    s->store.header.reserved[0] = ((uint32_t)(on ? 1u : 0u)) |
                                  (((uint32_t)ceil_pct) << 8) |
                                  (((uint32_t)knee_pct) << 16) |
                                  (1u << 24);
}

uint32_t cur_packed_state_and_lim(const AppState *s)
{
    uint8_t lon = 1u, lc = 95u, lk = 70u;
    get_live_limiter(s, &lon, &lc, &lk);
    return ws_pack_state_lim(cur_packed_state(s), lon, lc, lk);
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
    if (in_m != s->in_lvl || out_m != s->out_lvl || cpu_m != s->cpu_pct ||
        dsp_m != s->dsp_load_pct) {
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
    push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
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
    set_live_limiter(s, pr->lim_on, pr->lim_ceil, pr->lim_knee);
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
    mark_store_dirty(s);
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
void send_sysex_now(AppState *s, uint32_t port, const uint8_t *frame, uint32_t n, uint8_t cmd)
{
    int rc = P->midi_send(port, frame, n);
    if (rc != RESONA_OK) {
        s->midi_send_err++;
        char msg[64];
        P->format(msg, sizeof(msg), "WideSky midi_send port %u cmd 0x%x err %d",
                  (unsigned)port, (unsigned)cmd, rc);
        P->log(msg);
    }
}

void ble_tx_drain_one(AppState *s)
{
    if (s->ble_tx_count == 0u) return;
    BleTxItem *it = &s->ble_tx[s->ble_tx_tail];
    send_sysex_now(s, it->port, it->data, it->len, it->data[5]);
    s->ble_tx_tail = (uint8_t)((s->ble_tx_tail + 1u) % kBleTxQueueCap);
    s->ble_tx_count--;
}

void send_sysex_raw(AppState *s, uint32_t port, uint8_t cmd, uint8_t seq, const uint8_t *raw, uint32_t raw_len)
{
    uint8_t frame[WS_SYSEX_MAX_FRAME];
    uint32_t n = ws_sysex_build(cmd, seq, raw, raw_len, frame, sizeof(frame));
    if (n == 0u) return;
    /* Item 2: Pace BLE replies (1 frame per app_frame) to avoid saturating firmware BLE TX ring. */
    if (port == RESONA_MIDI_BLE) {
        if (s->ble_tx_count < kBleTxQueueCap) {
            BleTxItem *it = &s->ble_tx[s->ble_tx_head];
            it->port = (uint8_t)port;
            it->len  = (uint16_t)n;
            for (uint32_t i = 0; i < n; ++i) it->data[i] = frame[i];
            s->ble_tx_head = (uint8_t)((s->ble_tx_head + 1u) % kBleTxQueueCap);
            s->ble_tx_count++;
            return;
        }
        s->midi_send_err++;
        P->log("WideSky BLE TX queue full");
        return;
    }
    send_sysex_now(s, port, frame, n, cmd);
}

void send_ack(AppState *s, uint32_t port, uint8_t seq, uint8_t orig_cmd, uint8_t err, uint8_t d0, uint8_t d1)
{
    uint8_t raw[4] = {orig_cmd, err, d0, d1};
    send_sysex_raw(s, port, WS_CMD_ACK, seq, raw, 4u);
}

void send_ack_f32(AppState *s, uint32_t port, uint8_t seq, uint8_t orig_cmd, uint8_t err, uint8_t d0, uint8_t d1, float val)
{
    uint8_t raw[8];
    raw[0] = orig_cmd;
    raw[1] = err;
    raw[2] = d0;
    raw[3] = d1;
    ws_put_f32_le(raw + 4u, val);
    send_sysex_raw(s, port, WS_CMD_ACK, seq, raw, 8u);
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
    uint8_t lon = pr->lim_on ? 1u : 0u;
    uint8_t lc  = (pr->lim_ceil >= WS_LIM_CEIL_MIN && pr->lim_ceil <= WS_LIM_CEIL_MAX) ? pr->lim_ceil : (uint8_t)WS_LIM_DEFAULT_CEIL;
    uint8_t lk  = (pr->lim_knee <= WS_LIM_KNEE_MAX) ? pr->lim_knee : (uint8_t)WS_LIM_DEFAULT_KNEE;
    c0[21] = lon;
    c0[22] = lc;
    c0[23] = lk;
    uint32_t off = 24u;
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { ws_put_f32_le(c0 + off, pr->snap.core[i]); off += 4u; }
    for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { ws_put_f32_le(c0 + off, pr->snap.ctrls[i]); off += 4u; }
    send_sysex_raw(s, port, WS_CMD_PRESET_DATA, seq, c0, WS_PRESET_CHUNK0_RAW);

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
    send_sysex_raw(s, port, WS_CMD_PRESET_DATA, seq, c1, WS_PRESET_CHUNK1_RAW);
}

void tx_live_pair(AppState *s, uint32_t port, uint8_t seq)
{
    uint8_t lon = 1u, lc = 95u, lk = 70u;
    get_live_limiter(s, &lon, &lc, &lk);
    uint8_t c0[WS_LIVE_CHUNK0_RAW];
    c0[0] = 0u;
    c0[1] = 2u;
    c0[2] = (uint8_t)(s->store.header.active_preset < 0 ? 127 : s->store.header.active_preset);
    c0[3] = lon;
    c0[4] = lc;
    c0[5] = lk;
    uint32_t off = 6u;
    for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { ws_put_f32_le(c0 + off, s->store.live.core[i]); off += 4u; }
    for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { ws_put_f32_le(c0 + off, s->store.live.ctrls[i]); off += 4u; }
    send_sysex_raw(s, port, WS_CMD_LIVE_DATA, seq, c0, WS_LIVE_CHUNK0_RAW);

    uint8_t c1[WS_LIVE_CHUNK1_RAW];
    c1[0] = 1u;
    c1[1] = 2u;
    off = 2u;
    for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
        ws_put_f32_le(c1 + off, s->store.live.ctrls[WS_PRESET_CHUNK0_CTRLS + i]);
        off += 4u;
    }
    send_sysex_raw(s, port, WS_CMD_LIVE_DATA, seq, c1, WS_LIVE_CHUNK1_RAW);
}

void tx_info(AppState *s, uint32_t port, uint8_t seq)
{
    refresh_meters_and_load(s);
    int32_t ch = 0;
    if (P->setting_get(RESONA_SETTING_MIDI_CHANNEL, &ch) == RESONA_OK) s->midi_channel = ch;
    uint8_t lon = 1u, lc = 95u, lk = 70u;
    get_live_limiter(s, &lon, &lc, &lk);
    uint8_t raw[15];
    raw[0]  = (uint8_t)WIDESKY_SCHEMA_VERSION;
    raw[1]  = (uint8_t)WIDESKY_PRESET_COUNT;
    raw[2]  = (uint8_t)(s->store.header.active_preset < 0 ? 127 : s->store.header.active_preset);
    raw[3]  = (uint8_t)(s->midi_channel & 0xFF); /* 0=All, 1..16 */
    raw[4]  = (uint8_t)(s->module_ok ? 1u : 0u);
    raw[5]  = (uint8_t)(s->store_ok ? 1u : 0u);
    raw[6]  = (uint8_t)cur_packed_state(s);
    raw[7]  = lon;
    raw[8]  = s->dsp_load_pct;
    raw[9]  = s->in_lvl;
    raw[10] = s->out_lvl;
    raw[11] = (uint8_t)(s->store_writes & 0xFFu);
    raw[12] = lc;
    raw[13] = lk;
    raw[14] = 0u; /* Reserved (FW 1.06 does not poll live mod_get_param() GR during playback) */
    send_sysex_raw(s, port, WS_CMD_INFO_DATA, seq, raw, sizeof(raw));
}

void tx_learn_data(AppState *s, uint32_t port, uint8_t seq)
{
    uint8_t raw[WS_LEARN_TABLE_RAW];
    memcpy(raw, &s->store.midi_learn, WS_LEARN_TABLE_RAW);
    send_sysex_raw(s, port, WS_CMD_LEARN_DATA, seq, raw, WS_LEARN_TABLE_RAW);
}

void tx_learn_event(AppState *s, uint32_t port, uint8_t seq, uint8_t status,
                    uint8_t kind, uint8_t idx, uint8_t slot, uint8_t is_pc, uint8_t num)
{
    uint8_t raw[WS_LEARN_EVENT_RAW] = { status, kind, idx, slot, is_pc, num };
    send_sysex_raw(s, port, WS_CMD_LEARN_EVENT, seq, raw, WS_LEARN_EVENT_RAW);
}

int learn_target_valid(uint8_t kind, uint8_t idx, uint8_t slot)
{
    if (kind == WS_LK_CC_TARGET) return idx < WS_LEARN_CC_TARGETS;
    if (kind == WS_LK_PRESET_PC) return idx < WIDESKY_PRESET_COUNT;
    if (kind == WS_LK_DIRECT) return idx < WS_LEARN_DIRECT_MAX && (slot < WIDESKY_PRESET_COUNT || slot == WS_LEARN_NONE);
    return 0;
}

void clear_learn_entry(AppState *s, uint8_t kind, uint8_t idx)
{
    if (kind == WS_LK_CC_TARGET && idx < WS_LEARN_CC_TARGETS) {
        s->store.midi_learn.targets[idx].cc = WS_LEARN_NONE;
    } else if (kind == WS_LK_PRESET_PC && idx < WIDESKY_PRESET_COUNT) {
        s->store.midi_learn.preset_pc[idx] = WS_LEARN_NONE;
    } else if (kind == WS_LK_DIRECT && idx < WS_LEARN_DIRECT_MAX) {
        s->store.midi_learn.direct[idx].slot_flags = WS_LEARN_NONE;
        s->store.midi_learn.direct[idx].num = WS_LEARN_NONE;
    }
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
            send_ack(s, port, len > 6u ? data[6] : 0u, data[5], (uint8_t)perr, 0u, 0u);
        }
        return;
    }

    switch (cmd) {
        case WS_CMD_GET_INFO:
            tx_info(s, port, seq);
            send_ack(s, port, seq, cmd, WS_ERR_OK, 0u, 0u);
            break;

        case WS_CMD_READ_LIVE:
            tx_live_pair(s, port, seq);
            send_ack(s, port, seq, cmd, WS_ERR_OK, 0u, 0u);
            break;

        case WS_CMD_READ_ONE:
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            tx_preset_pair(s, port, seq, raw[0]);
            send_ack(s, port, seq, cmd, WS_ERR_OK, raw[0], 0u);
            break;

        case WS_CMD_READ_ALL:
            if (s->read_all_active) {
                send_ack(s, port, seq, cmd, WS_ERR_BUSY, s->read_all_slot, 0u);
                break;
            }
            s->read_all_active = 1u;
            s->read_all_slot   = 0u;
            s->read_all_port   = port;
            s->read_all_seq    = seq;
            break;

        case WS_CMD_WRITE_ONE:
        case WS_CMD_WRITE_ALL: {
            if (raw_len < 4u) { send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, 0u); break; }
            uint8_t slot = raw[0], total = raw[1], cidx = raw[2], ccnt = raw[3];
            if (slot >= WIDESKY_PRESET_COUNT || total != WIDESKY_PRESET_COUNT || ccnt != 2u || cidx >= 2u) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, slot, cidx);
                break;
            }
            if (cidx == 0u) {
                if (raw_len != WS_PRESET_CHUNK0_RAW) { send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, slot, 0u); break; }
                s->rx_preset.active = 1;
                s->rx_preset.slot = slot;
                s->rx_preset.has_mask = 1u;
                s->rx_preset.used = raw[4] ? 1u : 0u;
                for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) s->rx_preset.name[i] = (char)raw[5u + i];
                s->rx_preset.lim_on   = raw[21] ? 1u : 0u;
                s->rx_preset.lim_ceil = (raw[22] >= WS_LIM_CEIL_MIN && raw[22] <= WS_LIM_CEIL_MAX) ? raw[22] : (uint8_t)WS_LIM_DEFAULT_CEIL;
                s->rx_preset.lim_knee = (raw[23] <= WS_LIM_KNEE_MAX) ? raw[23] : (uint8_t)WS_LIM_DEFAULT_KNEE;
                uint32_t off = 24u;
                for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { s->rx_preset.snap.core[i] = ws_get_f32_le(raw + off); off += 4u; }
                for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { s->rx_preset.snap.ctrls[i] = ws_get_f32_le(raw + off); off += 4u; }
                send_ack(s, port, seq, cmd, WS_ERR_OK, slot, 0u);
            } else {
                if (!s->rx_preset.active || s->rx_preset.slot != slot || s->rx_preset.has_mask != 1u || raw_len != WS_PRESET_CHUNK1_RAW) {
                    send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, slot, 1u);
                    break;
                }
                uint32_t off = 4u;
                for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
                    s->rx_preset.snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i] = ws_get_f32_le(raw + off);
                    off += 4u;
                }
                s->rx_preset.active = 0;
                if (!name_valid(s->rx_preset.name, WIDESKY_NAME_MAX)) {
                    send_ack(s, port, seq, cmd, WS_ERR_BAD_NAME, slot, 1u);
                    break;
                }
                if (s->rx_preset.used && !validate_snapshot(&s->rx_preset.snap)) {
                    send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, slot, 1u);
                    break;
                }
                /* Guard 7 rejected: direct overwrite, no warning */
                ws_preset_record *dst = &s->store.presets[slot];
                dst->used = s->rx_preset.used;
                for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) dst->name[i] = s->rx_preset.name[i];
                dst->lim_on   = s->rx_preset.lim_on;
                dst->lim_ceil = s->rx_preset.lim_ceil;
                dst->lim_knee = s->rx_preset.lim_knee;
                dst->snap = s->rx_preset.snap;
                if (store_save(s) != RESONA_OK) {
                    send_ack(s, port, seq, cmd, WS_ERR_STORAGE, slot, 1u);
                    break;
                }
                send_ack(s, port, seq, cmd, WS_ERR_OK, slot, 1u);
                s->dirty = 1;
            }
            break;
        }

        case WS_CMD_WRITE_LIVE: {
            if (raw_len < 2u) { send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, 0u); break; }
            uint8_t cidx = raw[0], ccnt = raw[1];
            if (ccnt != 2u || cidx >= 2u) { send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, cidx); break; }
            if (cidx == 0u && raw_len == WS_LIVE_CHUNK0_RAW) {
                s->rx_live.active = 1; s->rx_live.has_mask = 1u;
                s->rx_live.lim_on   = raw[3] ? 1u : 0u;
                s->rx_live.lim_ceil = (raw[4] >= WS_LIM_CEIL_MIN && raw[4] <= WS_LIM_CEIL_MAX) ? raw[4] : (uint8_t)WS_LIM_DEFAULT_CEIL;
                s->rx_live.lim_knee = (raw[5] <= WS_LIM_KNEE_MAX) ? raw[5] : (uint8_t)WS_LIM_DEFAULT_KNEE;
                uint32_t off = 6u;
                for (uint32_t i = 0; i < WIDESKY_CORE_PARAMS; ++i) { s->rx_live.snap.core[i] = ws_get_f32_le(raw + off); off += 4u; }
                for (uint32_t i = 0; i < WS_PRESET_CHUNK0_CTRLS; ++i) { s->rx_live.snap.ctrls[i] = ws_get_f32_le(raw + off); off += 4u; }
                send_ack(s, port, seq, cmd, WS_ERR_OK, 0u, 0u);
            } else if (cidx == 1u && s->rx_live.active && raw_len == WS_LIVE_CHUNK1_RAW) {
                uint32_t off = 2u;
                for (uint32_t i = 0; i < WS_PRESET_CHUNK1_CTRLS; ++i) {
                    s->rx_live.snap.ctrls[WS_PRESET_CHUNK0_CTRLS + i] = ws_get_f32_le(raw + off);
                    off += 4u;
                }
                s->rx_live.active = 0;
                if (!validate_snapshot(&s->rx_live.snap)) {
                    send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 1u);
                    break;
                }
                s->store.live = s->rx_live.snap;
                set_live_limiter(s, s->rx_live.lim_on, s->rx_live.lim_ceil, s->rx_live.lim_knee);
                push_all_live(s);
                if (store_save(s) != RESONA_OK) {
                    send_ack(s, port, seq, cmd, WS_ERR_STORAGE, 0u, 1u);
                    break;
                }
                send_ack(s, port, seq, cmd, WS_ERR_OK, 0u, 1u);
                s->dirty = 1;
            } else {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, 0u, cidx);
            }
            break;
        }

        case WS_CMD_LIVE_PARAM: {
            if (raw_len < 5u || raw[0] >= WIDESKY_MODULE_PARAMS) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u);
                break;
            }
            uint32_t idx = raw[0];
            float v = ws_get_f32_le(raw + 1u);
            if (!is_finite_f(v)) { send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, (uint8_t)idx, 0u); break; }
            if (idx == WS_P_MACHINE) {
                uint32_t nm = (uint32_t)(ws_clampf(v, 0.0f, 11.0f) + 0.5f);
                switch_machine_manual(s, nm);
            } else if (idx == WS_P_DECAY) {
                uint32_t m = cur_machine(s);
                v = ws_clampf(v, kWsMachines[m].decay_min_ms, kWsMachines[m].decay_max_ms);
                s->store.live.core[WS_P_DECAY] = v;
                push_param(s, WS_P_DECAY, v);
                mark_store_dirty(s);
            } else if (idx == WS_P_PREDELAY) {
                v = ws_clampf(v, 0.0f, WS_PREDELAY_MAX_MS);
                s->store.live.core[WS_P_PREDELAY] = v;
                push_param(s, WS_P_PREDELAY, v);
                mark_store_dirty(s);
            } else if (idx == WS_P_MIX || idx == WS_P_TONE || idx == WS_P_MOD) {
                v = ws_clampf(v, 0.0f, 100.0f);
                s->store.live.core[idx] = v;
                push_param(s, idx, v);
                mark_store_dirty(s);
            } else if (idx >= WS_P_CTRL1 && idx <= WS_P_CTRL5) {
                uint32_t m = cur_machine(s);
                uint32_t c = idx - WS_P_CTRL1;
                v = ws_clamp_ctrl(m, c, v, nullptr);
                s->store.live.ctrls[m * 5u + c] = v;
                push_param(s, idx, v);
                mark_store_dirty(s);
            } else if (idx == WS_P_STATE) {
                int clamped = 0;
                uint32_t st = ws_normalize_state((uint32_t)(ws_clampf(v, 0.0f, 7.0f) + 0.5f), &clamped);
                s->store.live.core[WS_CORE_STATE] = (float)st;
                push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
                mark_store_dirty(s);
            }
            /* Read back true clamped value inside a single ACK reply (backward-compatible with 4-byte ACKs) */
            float outv = (idx < WIDESKY_CORE_PARAMS - 1u) ? s->store.live.core[idx]
                       : (idx == WS_P_STATE) ? s->store.live.core[WS_CORE_STATE]
                       : s->store.live.ctrls[cur_machine(s) * 5u + (idx - WS_P_CTRL1)];
            send_ack_f32(s, port, seq, cmd, WS_ERR_OK, (uint8_t)idx, 0u, outv);
            s->dirty = 1;
            break;
        }

        case WS_CMD_SET_STATE: {
            if (raw_len < 1u) { send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u); break; }
            int clamped = 0;
            uint32_t st = ws_normalize_state(raw[0], &clamped);
            s->store.live.core[WS_CORE_STATE] = (float)st;
            push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
            mark_store_dirty(s);
            tx_info(s, port, seq);
            send_ack(s, port, seq, cmd, WS_ERR_OK, (uint8_t)st, (uint8_t)clamped);
            s->dirty = 1;
            break;
        }

        case WS_CMD_SET_LIMITER: {
            if (raw_len < 3u) { send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u); break; }
            uint8_t lon = raw[0] ? 1u : 0u;
            uint8_t lc  = raw[1] < WS_LIM_CEIL_MIN ? (uint8_t)WS_LIM_CEIL_MIN : (raw[1] > WS_LIM_CEIL_MAX ? (uint8_t)WS_LIM_CEIL_MAX : raw[1]);
            uint8_t lk  = raw[2] > WS_LIM_KNEE_MAX ? (uint8_t)WS_LIM_KNEE_MAX : raw[2];
            set_live_limiter(s, lon, lc, lk);
            push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
            mark_store_dirty(s);
            tx_info(s, port, seq);
            send_ack(s, port, seq, cmd, WS_ERR_OK, lon, lc);
            s->dirty = 1;
            break;
        }

        case WS_CMD_LOAD_PRESET: {
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            int rc = load_preset_slot(s, raw[0]);
            send_ack(s, port, seq, cmd, (uint8_t)rc, raw[0], 0u);
            if (rc == WS_ERR_OK) tx_live_pair(s, port, seq);
            break;
        }

        case WS_CMD_RENAME: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            uint8_t slot = raw[0], nlen = raw[1];
            if (nlen > WIDESKY_NAME_MAX || raw_len < (uint32_t)(2u + nlen)) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_NAME, slot, 0u);
                break;
            }
            if (!name_valid((const char *)(raw + 2u), nlen)) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_NAME, slot, 0u);
                break;
            }
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) {
                s->store.presets[slot].name[i] = (i < nlen) ? (char)raw[2u + i] : '\0';
            }
            int rc = store_save(s);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, slot, nlen);
            s->dirty = 1;
            break;
        }

        case WS_CMD_DELETE: {
            if (raw_len < 1u || raw[0] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            s->store.presets[raw[0]].used = 0u;
            for (uint32_t i = 0; i < WIDESKY_NAME_MAX; ++i) s->store.presets[raw[0]].name[i] = '\0';
            if (s->store.header.active_preset == (int32_t)raw[0]) {
                s->store.header.active_preset = -1;
            }
            int rc = store_save(s);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], 0u);
            s->dirty = 1;
            break;
        }

        case WS_CMD_COPY_PRESET: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT || raw[1] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            s->store.presets[raw[1]] = s->store.presets[raw[0]];
            int rc = store_save(s);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], raw[1]);
            s->dirty = 1;
            break;
        }

        case WS_CMD_REORDER: {
            if (raw_len < 2u || raw[0] >= WIDESKY_PRESET_COUNT || raw[1] >= WIDESKY_PRESET_COUNT) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_SLOT, 0u, 0u);
                break;
            }
            ws_preset_record tmp = s->store.presets[raw[0]];
            if (raw[0] < raw[1]) {
                for (uint32_t i = raw[0]; i < raw[1]; ++i) s->store.presets[i] = s->store.presets[i + 1u];
            } else if (raw[0] > raw[1]) {
                for (uint32_t i = raw[0]; i > raw[1]; --i) s->store.presets[i] = s->store.presets[i - 1u];
            }
            s->store.presets[raw[1]] = tmp;
            int32_t act = s->store.header.active_preset;
            int32_t src = (int32_t)raw[0], dst = (int32_t)raw[1];
            if (act == src) {
                s->store.header.active_preset = dst;
            } else if (src < dst && act > src && act <= dst) {
                s->store.header.active_preset = act - 1;
            } else if (src > dst && act >= dst && act < src) {
                s->store.header.active_preset = act + 1;
            }
            int rc = store_save(s);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], raw[1]);
            s->dirty = 1;
            break;
        }

        case WS_CMD_SET_MIDI_CH: {
            if (raw_len < 1u || raw[0] > 16u) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_MIDI_CH, 0u, 0u);
                break;
            }
            int rc = P->setting_set(RESONA_SETTING_MIDI_CHANNEL, (int32_t)raw[0]);
            if (rc == RESONA_OK) s->midi_channel = (int32_t)raw[0];
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], 0u);
            s->dirty = 1;
            break;
        }

        case WS_CMD_GET_LEARN:
            tx_learn_data(s, port, seq);
            send_ack(s, port, seq, cmd, WS_ERR_OK, 0u, 0u);
            break;

        case WS_CMD_SET_LEARN: {
            if (raw_len != WS_LEARN_TABLE_RAW) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_CHUNK, (uint8_t)raw_len, 0u);
                break;
            }
            ws_midi_learn_table next{};
            memcpy(&next, raw, WS_LEARN_TABLE_RAW);
            ws_midi_learn_sanitize(&next);
            s->store.midi_learn = next;
            int rc = store_save(s);
            if (rc == RESONA_OK) tx_learn_data(s, port, seq);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, 0u, 0u);
            s->dirty = 1;
            break;
        }

        case WS_CMD_START_LEARN: {
            if (raw_len < 2u) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u);
                break;
            }
            uint8_t kind = raw[0], idx = raw[1], slot = raw_len >= 3u ? raw[2] : (uint8_t)WS_LEARN_NONE;
            if (!learn_target_valid(kind, idx, slot)) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, kind, idx);
                break;
            }
            if (kind == WS_LK_DIRECT && slot == WS_LEARN_NONE) {
                slot = ws_direct_is_used(s->store.midi_learn.direct[idx]) ? ws_direct_slot(s->store.midi_learn.direct[idx]) : 0u;
            }
            s->learn_active = 1u;
            s->learn_kind = kind;
            s->learn_idx = idx;
            s->learn_slot = slot;
            s->learn_reply_port = port;
            s->learn_reply_seq = seq;
            s->learn_from_editor = 1u;
            tx_learn_event(s, port, seq, WS_LE_WAITING, kind, idx, slot, 0u, WS_LEARN_NONE);
            send_ack(s, port, seq, cmd, WS_ERR_OK, kind, idx);
            s->dirty = 1;
            break;
        }

        case WS_CMD_CANCEL_LEARN: {
            uint8_t k = s->learn_kind, ix = s->learn_idx, sl = s->learn_slot;
            s->learn_active = 0u;
            s->learn_from_editor = 0u;
            tx_learn_event(s, port, seq, WS_LE_CANCELLED, k, ix, sl, 0u, WS_LEARN_NONE);
            send_ack(s, port, seq, cmd, WS_ERR_OK, k, ix);
            s->dirty = 1;
            break;
        }

        case WS_CMD_CLEAR_LEARN: {
            if (raw_len < 2u || !learn_target_valid(raw[0], raw[1], WS_LEARN_NONE)) {
                send_ack(s, port, seq, cmd, WS_ERR_BAD_VALUE, 0u, 0u);
                break;
            }
            clear_learn_entry(s, raw[0], raw[1]);
            int rc = store_save(s);
            if (rc == RESONA_OK) tx_learn_data(s, port, seq);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, raw[0], raw[1]);
            s->dirty = 1;
            break;
        }

        case WS_CMD_RESET_LEARN: {
            ws_midi_learn_init_defaults(&s->store.midi_learn);
            s->learn_active = 0u;
            int rc = store_save(s);
            if (rc == RESONA_OK) tx_learn_data(s, port, seq);
            send_ack(s, port, seq, cmd, rc == RESONA_OK ? WS_ERR_OK : WS_ERR_STORAGE, 0u, 0u);
            s->dirty = 1;
            break;
        }

        default:
            send_ack(s, port, seq, cmd, WS_ERR_BAD_CMD, 0u, 0u);
            break;
    }
}

/* ---- MIDI Learn Capture & Learned CC/PC Dispatch (Fixed CC20-32 / PC0-11 removed) ---- */
void apply_learned_cc_target(AppState *s, uint32_t ti, uint8_t val)
{
    const ws_cc_target_map tm = s->store.midi_learn.targets[ti];
    uint8_t mode = tm.mode;
    uint32_t m = cur_machine(s);

    if (ws_lt_is_switch(ti)) {
        if (mode == WS_SW_TOGGLE && val < 64u) return; /* Ignore release in toggle mode */
        if (ti == WS_LT_LIM_ON) {
            uint8_t lon = 0u, lc = 95u, lk = 70u;
            get_live_limiter(s, &lon, &lc, &lk);
            uint8_t next_on = (mode == WS_SW_TOGGLE) ? (uint8_t)(lon ? 0u : 1u) : (uint8_t)(val >= 64u ? 1u : 0u);
            set_live_limiter(s, next_on, lc, lk);
            push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
            mark_store_dirty(s);
            return;
        }
        uint32_t st = cur_packed_state(s);
        if (ti == WS_LT_REVERB) {
            uint32_t want_on = (mode == WS_SW_TOGGLE) ? ((st & WS_STATE_REVERB_ON) ? 0u : 1u) : (val >= 64u ? 1u : 0u);
            st = want_on ? (st | WS_STATE_REVERB_ON) : 0u; /* Item 9: Reverb OFF clears Freeze & Infinite */
        } else if (ti == WS_LT_FREEZE) {
            if ((st & WS_STATE_REVERB_ON) == 0u) { set_status(s, "REVERB OFF"); return; }
            if (mode == WS_SW_TOGGLE) st = ws_toggle_freeze(st);
            else st = (val >= 64u) ? ((st & ~WS_STATE_INFINITE) | WS_STATE_FREEZE) : (st & ~WS_STATE_FREEZE);
        } else if (ti == WS_LT_INFINITE) {
            if ((st & WS_STATE_REVERB_ON) == 0u) { set_status(s, "REVERB OFF"); return; }
            if (mode == WS_SW_TOGGLE) st = ws_toggle_infinite(st);
            else st = (val >= 64u) ? ((st & ~WS_STATE_FREEZE) | WS_STATE_INFINITE) : (st & ~WS_STATE_INFINITE);
        }
        st = ws_normalize_state(st, nullptr);
        s->store.live.core[WS_CORE_STATE] = (float)st;
        push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
        mark_store_dirty(s);
        return;
    }

    if (ws_lt_is_button(ti)) {
        if (val < 64u || s->renaming) return;
        int cur = s->store.header.active_preset < 0 ? 0 : s->store.header.active_preset;
        uint32_t next = (ti == WS_LT_PRESET_NEXT)
                      ? (uint32_t)((cur + 1) % (int)WIDESKY_PRESET_COUNT)
                      : (uint32_t)((cur + (int)WIDESKY_PRESET_COUNT - 1) % (int)WIDESKY_PRESET_COUNT);
        load_preset_slot(s, next);
        return;
    }

    /* Knob targets: Absolute, Relative 65-63, or Relative 1-127 */
    int32_t delta = (mode == WS_KNOB_ABS) ? 0 : ws_cc_relative_delta(mode, val);
    if (mode != WS_KNOB_ABS && delta == 0) return;

    switch (ti) {
        case WS_LT_MACHINE: {
            int nm = (mode == WS_KNOB_ABS)
                   ? (int)((val * (WIDESKY_MACHINE_COUNT - 1u) + 63u) / 127u)
                   : ((int)m + delta);
            if (nm < 0) nm = 0;
            if (nm >= (int)WIDESKY_MACHINE_COUNT) nm = (int)WIDESKY_MACHINE_COUNT - 1;
            if ((uint32_t)nm != m) switch_machine_manual(s, (uint32_t)nm);
            break;
        }
        case WS_LT_DECAY: {
            float d = s->store.live.core[WS_P_DECAY];
            if (mode == WS_KNOB_ABS) {
                d = ws_cc_to_decay_ms(m, val, resona_log2f, resona_exp2f);
            } else {
                float lo = kWsMachines[m].decay_min_ms;
                float hi = kWsMachines[m].decay_max_ms;
                float llo = resona_log2f(lo), lhi = resona_log2f(hi);
                float t = (lhi > llo) ? (resona_log2f(ws_clampf(d, lo, hi)) - llo) / (lhi - llo) : 0.0f;
                t = ws_clampf(t + (float)delta / 64.0f, 0.0f, 1.0f);
                d = ws_clampf(resona_exp2f(llo + t * (lhi - llo)), lo, hi);
            }
            s->store.live.core[WS_P_DECAY] = d;
            push_param(s, WS_P_DECAY, d);
            mark_store_dirty(s);
            break;
        }
        case WS_LT_PREDELAY: {
            float pd = s->store.live.core[WS_P_PREDELAY];
            if (mode == WS_KNOB_ABS) {
                pd = ws_cc_to_predelay_ms(val);
            } else {
                float t = resona_sqrtf(ws_clampf(pd, 0.0f, WS_PREDELAY_MAX_MS) / WS_PREDELAY_MAX_MS);
                t = ws_clampf(t + (float)delta / 64.0f, 0.0f, 1.0f);
                pd = WS_PREDELAY_MAX_MS * t * t;
            }
            s->store.live.core[WS_P_PREDELAY] = pd;
            push_param(s, WS_P_PREDELAY, pd);
            mark_store_dirty(s);
            break;
        }
        case WS_LT_MIX:
        case WS_LT_TONE:
        case WS_LT_MOD: {
            uint32_t pi = (ti == WS_LT_MIX) ? WS_P_MIX : (ti == WS_LT_TONE ? WS_P_TONE : WS_P_MOD);
            if (pi == WS_P_MOD && kWsMachines[m].mod_fixed) break;
            float v = (mode == WS_KNOB_ABS)
                    ? ((float)val * (100.0f / 127.0f))
                    : ws_clampf(s->store.live.core[pi] + (float)delta, 0.0f, 100.0f);
            s->store.live.core[pi] = v;
            push_param(s, pi, v);
            mark_store_dirty(s);
            break;
        }
        case WS_LT_LIM_CEIL: {
            uint8_t lon = 0u, lc = 95u, lk = 70u;
            get_live_limiter(s, &lon, &lc, &lk);
            int nc = (mode == WS_KNOB_ABS)
                   ? (int)(WS_LIM_CEIL_MIN + (val * (WS_LIM_CEIL_MAX - WS_LIM_CEIL_MIN) + 63u) / 127u)
                   : ((int)lc + delta);
            if (nc < (int)WS_LIM_CEIL_MIN) nc = (int)WS_LIM_CEIL_MIN;
            if (nc > (int)WS_LIM_CEIL_MAX) nc = (int)WS_LIM_CEIL_MAX;
            set_live_limiter(s, lon, (uint8_t)nc, lk);
            push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
            mark_store_dirty(s);
            break;
        }
        case WS_LT_LIM_KNEE: {
            uint8_t lon = 0u, lc = 95u, lk = 70u;
            get_live_limiter(s, &lon, &lc, &lk);
            int nk = (mode == WS_KNOB_ABS)
                   ? (int)((val * WS_LIM_KNEE_MAX + 63u) / 127u)
                   : ((int)lk + delta);
            if (nk < 0) nk = 0;
            if (nk > (int)WS_LIM_KNEE_MAX) nk = (int)WS_LIM_KNEE_MAX;
            set_live_limiter(s, lon, lc, (uint8_t)nk);
            push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
            mark_store_dirty(s);
            break;
        }
        case WS_LT_PRESET_KNOB: {
            if (s->renaming) break;
            uint32_t next = 0u;
            if (mode == WS_KNOB_ABS) {
                next = (val * (WIDESKY_PRESET_COUNT - 1u) + 63u) / 127u;
            } else {
                int cur = s->store.header.active_preset < 0 ? 0 : s->store.header.active_preset;
                int wrapped = (cur + delta) % (int)WIDESKY_PRESET_COUNT;
                if (wrapped < 0) wrapped += (int)WIDESKY_PRESET_COUNT;
                next = (uint32_t)wrapped;
            }
            if ((int32_t)next != s->store.header.active_preset) load_preset_slot(s, next);
            break;
        }
        case WS_LT_CTRL1: case WS_LT_CTRL2: case WS_LT_CTRL3:
        case WS_LT_CTRL4: case WS_LT_CTRL5: {
            uint32_t c = ti - WS_LT_CTRL1;
            const ws_ctrl_spec *cs = &kWsMachines[m].ctrls[c];
            float cur = s->store.live.ctrls[m * 5u + c];
            float v = cur;
            if (m == WS_M_SHIMMER && c == 0u) {
                int idx = (mode == WS_KNOB_ABS)
                        ? (int)((val * 8u + 63u) / 127u)
                        : (ws_shimmer_index(cur) + delta);
                if (idx < 0) idx = 0;
                if (idx > 8) idx = 8;
                v = (float)kWsShimmerSemitones[idx];
            } else if (cs->is_choice) {
                if (mode == WS_KNOB_ABS) {
                    v = ws_clamp_ctrl(m, c, cs->min_val + ((float)val / 127.0f) * (cs->max_val - cs->min_val), nullptr);
                } else {
                    v = ws_clamp_ctrl(m, c, cur + (float)delta, nullptr);
                }
            } else {
                if (mode == WS_KNOB_ABS) {
                    v = ws_clamp_ctrl(m, c, cs->min_val + ((float)val / 127.0f) * (cs->max_val - cs->min_val), nullptr);
                } else {
                    float step = (cs->max_val - cs->min_val) * 0.01f;
                    v = ws_clamp_ctrl(m, c, cur + (float)delta * step, nullptr);
                }
            }
            s->store.live.ctrls[m * 5u + c] = v;
            push_param(s, WS_P_CTRL1 + c, v);
            mark_store_dirty(s);
            break;
        }
        default: break;
    }
}

void cancel_learn(AppState *s, int notify_editor)
{
    if (!s->learn_active) return;
    uint8_t k = s->learn_kind, ix = s->learn_idx, sl = s->learn_slot;
    uint32_t rport = s->learn_reply_port;
    uint8_t rseq = s->learn_reply_seq;
    uint8_t from_ed = s->learn_from_editor;
    s->learn_active = 0u;
    s->learn_from_editor = 0u;
    if (notify_editor && from_ed) {
        tx_learn_event(s, rport, rseq, WS_LE_CANCELLED, k, ix, sl, 0u, WS_LEARN_NONE);
    }
    set_status(s, "LEARN CANCELLED");
    s->dirty = 1;
}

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

    /* Direct MIDI Learn capture (unbounded wait; swallows captured message) */
    if (s->learn_active) {
        int captured = 0;
        uint8_t cap_is_pc = 0u, cap_num = WS_LEARN_NONE;
        if (status == 0xB0u && len >= 3u) {
            uint8_t cc = data[1] & 0x7Fu;
            if (s->learn_kind == WS_LK_CC_TARGET && s->learn_idx < WS_LEARN_CC_TARGETS) {
                s->store.midi_learn.targets[s->learn_idx].cc = cc;
                captured = 1; cap_is_pc = 0u; cap_num = cc;
            } else if (s->learn_kind == WS_LK_DIRECT && s->learn_idx < WS_LEARN_DIRECT_MAX && s->learn_slot < WIDESKY_PRESET_COUNT) {
                s->store.midi_learn.direct[s->learn_idx] = ws_direct_pack(s->learn_slot, 0, cc);
                captured = 1; cap_is_pc = 0u; cap_num = cc;
            }
        } else if (status == 0xC0u && len >= 2u) {
            uint8_t pc = data[1] & 0x7Fu;
            if (s->learn_kind == WS_LK_PRESET_PC && s->learn_idx < WIDESKY_PRESET_COUNT) {
                s->store.midi_learn.preset_pc[s->learn_idx] = pc;
                captured = 1; cap_is_pc = 1u; cap_num = pc;
            } else if (s->learn_kind == WS_LK_DIRECT && s->learn_idx < WS_LEARN_DIRECT_MAX && s->learn_slot < WIDESKY_PRESET_COUNT) {
                s->store.midi_learn.direct[s->learn_idx] = ws_direct_pack(s->learn_slot, 1, pc);
                captured = 1; cap_is_pc = 1u; cap_num = pc;
            }
        }
        if (captured) {
            uint8_t k = s->learn_kind, ix = s->learn_idx, sl = s->learn_slot;
            uint32_t rport = s->learn_reply_port;
            uint8_t rseq = s->learn_reply_seq;
            uint8_t from_ed = s->learn_from_editor;
            s->learn_active = 0u;
            s->learn_from_editor = 0u;
            store_save(s);
            if (from_ed) {
                tx_learn_data(s, rport, rseq);
                tx_learn_event(s, rport, rseq, WS_LE_CAPTURED, k, ix, sl, cap_is_pc, cap_num);
            }
            set_status(s, cap_is_pc ? "LEARNED PC" : "LEARNED CC");
            s->dirty = 1;
        }
        return;
    }

    if (status == 0xC0u && len >= 2u) { /* Learned Program Change */
        if (s->renaming) {
            set_status(s, "PC IGNORED IN RENAME"); /* Guard 11 */
            return;
        }
        uint8_t pc = data[1] & 0x7Fu;
        for (uint32_t slot = 0; slot < WIDESKY_PRESET_COUNT; ++slot) {
            if (s->store.midi_learn.preset_pc[slot] == pc) {
                load_preset_slot(s, slot);
                return;
            }
        }
        for (uint32_t di = 0; di < WS_LEARN_DIRECT_MAX; ++di) {
            ws_direct_preset_map d = s->store.midi_learn.direct[di];
            if (ws_direct_is_mapped(d) && ws_direct_is_pc(d) && d.num == pc) {
                load_preset_slot(s, ws_direct_slot(d));
                return;
            }
        }
        return;
    }

    if (status == 0xB0u && len >= 3u) { /* Learned Control Change (duplicate-shared CCs all fire) */
        uint8_t cc = data[1] & 0x7Fu;
        uint8_t val = data[2] & 0x7Fu;
        int matched = 0;
        for (uint32_t ti = 0; ti < WS_LEARN_CC_TARGETS; ++ti) {
            if (s->store.midi_learn.targets[ti].cc == cc) {
                apply_learned_cc_target(s, ti, val);
                matched = 1;
            }
        }
        if (val >= 64u && !s->renaming) {
            for (uint32_t di = 0; di < WS_LEARN_DIRECT_MAX; ++di) {
                ws_direct_preset_map d = s->store.midi_learn.direct[di];
                if (ws_direct_is_mapped(d) && !ws_direct_is_pc(d) && d.num == cc) {
                    load_preset_slot(s, ws_direct_slot(d));
                    matched = 1;
                }
            }
        }
        if (matched) s->dirty = 1;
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
        const char *tabs[PAGE_COUNT] = {"CORE", "CTRLS", "PRST", "INFO", "MIDI"};
        static const int tab_x[PAGE_COUNT] = {6, 52, 104, 152, 200};
        for (uint32_t i = 0; i < PAGE_COUNT; ++i) {
            ui->text(ui->ctx, tab_x[i], 158, 1, i == s->page ? kColAccent : kColMuted, tabs[i]);
        }
        if (s->push_fail_count > 0u) {
            ui->text(ui->ctx, 282, 158, 1, kColWarn, "PERR");
        } else {
            uint8_t lon = 0u, lc = 95u, lk = 70u;
            get_live_limiter(s, &lon, &lc, &lk);
            ui->text(ui->ctx, 276, 158, 1, lon ? kColSel : kColMuted, lon ? "L:ON" : "L:OFF");
        }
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
    } else if (s->page == PAGE_INFO) {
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
        if (s->midi_channel == 0) P->format(line, sizeof(line), "Global MIDI Ch: All");
        else P->format(line, sizeof(line), "Global MIDI Ch: %d", (int)s->midi_channel);
        ui->text(ui->ctx, 10, 86, 1, kColText, line);
        uint8_t lon = 1u, lc = 95u, lk = 70u;
        get_live_limiter(s, &lon, &lc, &lk);
        P->format(line, sizeof(line), "Load:%u%% In:%u/9 Out:%u/9 LIM:%s",
                  (unsigned)s->dsp_load_pct, (unsigned)s->in_lvl, (unsigned)s->out_lvl,
                  lon ? "ON" : "OFF");
        ui->text(ui->ctx, 10, 104, 1, kColMuted, line);
        P->format(line, sizeof(line), "Audio: %u Hz  Buf: %u frm  TXerr:%u",
                  (unsigned)s->sample_rate, (unsigned)s->block_frames, (unsigned)s->midi_send_err);
        ui->text(ui->ctx, 10, 122, 1, s->midi_send_err ? kColWarn : kColMuted, line);
    } else if (s->page == PAGE_MIDI_LEARN) {
        if (!s->learn_ui_open && !s->learn_active) {
            uint32_t mapped_cc = 0u, mapped_pc = 0u, mapped_dir = 0u;
            for (uint32_t i = 0; i < WS_LEARN_CC_TARGETS; ++i) if (s->store.midi_learn.targets[i].cc <= 127u) mapped_cc++;
            for (uint32_t i = 0; i < WIDESKY_PRESET_COUNT; ++i) if (s->store.midi_learn.preset_pc[i] <= 127u) mapped_pc++;
            for (uint32_t i = 0; i < WS_LEARN_DIRECT_MAX; ++i) if (ws_direct_is_mapped(s->store.midi_learn.direct[i])) mapped_dir++;
            ui->text(ui->ctx, 10, 32, 1, kColAccent, "MIDI LEARN");
            P->format(line, sizeof(line), "CC:%u/%u  PC:%u/12  DIR:%u/12",
                      (unsigned)mapped_cc, (unsigned)WS_LEARN_CC_TARGETS, (unsigned)mapped_pc, (unsigned)mapped_dir);
            ui->text(ui->ctx, 10, 56, 1, kColText, line);
            if (s->midi_channel == 0) P->format(line, sizeof(line), "Channel: All");
            else P->format(line, sizeof(line), "Channel: %d", (int)s->midi_channel);
            ui->text(ui->ctx, 10, 78, 1, kColMuted, line);
            ui->text(ui->ctx, 10, 110, 1, kColSel, "CUS:OPEN  SEL:EXIT");
        } else {
            uint32_t start = (s->learn_ui_row >= 6u) ? (uint32_t)(s->learn_ui_row - 5u) : 0u;
            if (start + 6u > kLearnRowCount) start = kLearnRowCount - 6u;
            if (s->learn_active) {
                ui->rect(ui->ctx, 6, 26, 308, 16, kColCard);
                ui->text(ui->ctx, 12, 30, 1, kColSel, "WAITING MIDI... (CUS/LONG:CANCEL)");
            }
            for (uint32_t i = 0; i < 6u; ++i) {
                uint32_t r = start + i;
                int y = (s->learn_active ? 46 : 28) + (int)i * 19;
                if (y > 138) break;
                int sel = (r == s->learn_ui_row);
                if (sel) ui->rect(ui->ctx, 6, y - 2, 308, 16, kColCard);
                uint16_t lc = sel ? kColSel : kColText;
                if (r < kLearnRowTargetEnd) {
                    ws_cc_target_map tm = s->store.midi_learn.targets[r];
                    ui->text(ui->ctx, 10, y, 1, lc, kLearnTargetNames[r]);
                    const char *md = ws_lt_is_switch(r) ? (tm.mode ? "TOG" : "FOL")
                                   : ws_lt_is_knob(r) ? (tm.mode == 1u ? "R65" : (tm.mode == 2u ? "R1" : "ABS"))
                                   : "BTN";
                    if (tm.cc <= 127u) P->format(val, sizeof(val), "CC%u %s", (unsigned)tm.cc, md);
                    else P->format(val, sizeof(val), "--- %s", md);
                    ui->text(ui->ctx, 210, y, 1, sel ? kColAccent : kColMuted, val);
                } else if (r < kLearnRowPcEnd) {
                    uint32_t ps = r - kLearnRowTargetEnd;
                    P->format(line, sizeof(line), "Preset %02u PC", (unsigned)(ps + 1u));
                    ui->text(ui->ctx, 10, y, 1, lc, line);
                    uint8_t pc = s->store.midi_learn.preset_pc[ps];
                    if (pc <= 127u) P->format(val, sizeof(val), "PC%u", (unsigned)pc);
                    else P->format(val, sizeof(val), "---");
                    ui->text(ui->ctx, 210, y, 1, sel ? kColAccent : kColMuted, val);
                } else if (r < kLearnRowDirectEnd) {
                    uint32_t di = r - kLearnRowPcEnd;
                    ws_direct_preset_map d = s->store.midi_learn.direct[di];
                    uint8_t ds = ws_direct_is_used(d) ? ws_direct_slot(d) : (uint8_t)di;
                    P->format(line, sizeof(line), "Direct %02u -> P%02u", (unsigned)(di + 1u), (unsigned)(ds + 1u));
                    ui->text(ui->ctx, 10, y, 1, lc, line);
                    if (ws_direct_is_mapped(d)) P->format(val, sizeof(val), "%s%u", ws_direct_is_pc(d) ? "PC" : "CC", (unsigned)d.num);
                    else P->format(val, sizeof(val), "---");
                    ui->text(ui->ctx, 210, y, 1, sel ? kColAccent : kColMuted, val);
                } else if (r == kLearnRowType) {
                    uint32_t lt = s->learn_ui_last_target < WS_LEARN_CC_TARGETS ? s->learn_ui_last_target : 0u;
                    uint8_t md = s->store.midi_learn.targets[lt].mode;
                    P->format(line, sizeof(line), "Type: %s", kLearnTargetNames[lt]);
                    ui->text(ui->ctx, 10, y, 1, lc, line);
                    const char *mtxt = ws_lt_is_switch(lt) ? (md ? "Toggle" : "Follow")
                                     : ws_lt_is_knob(lt) ? (md == 1u ? "Rel 65-63" : (md == 2u ? "Rel 1-127" : "Absolute"))
                                     : "Button";
                    ui->text(ui->ctx, 210, y, 1, sel ? kColAccent : kColMuted, mtxt);
                } else if (r == kLearnRowDirSlot) {
                    uint32_t di = s->learn_ui_last_direct < WS_LEARN_DIRECT_MAX ? s->learn_ui_last_direct : 0u;
                    ws_direct_preset_map d = s->store.midi_learn.direct[di];
                    uint8_t ds = ws_direct_is_used(d) ? ws_direct_slot(d) : (uint8_t)di;
                    P->format(line, sizeof(line), "Direct %02u Preset", (unsigned)(di + 1u));
                    ui->text(ui->ctx, 10, y, 1, lc, line);
                    P->format(val, sizeof(val), "P%02u", (unsigned)(ds + 1u));
                    ui->text(ui->ctx, 210, y, 1, sel ? kColAccent : kColMuted, val);
                } else if (r == kLearnRowClearOne) {
                    ui->text(ui->ctx, 10, y, 1, lc, "Clear Selected");
                    ui->text(ui->ctx, 210, y, 1, sel ? kColWarn : kColMuted, "CUS");
                } else if (r == kLearnRowResetAll) {
                    ui->text(ui->ctx, 10, y, 1, sel ? kColWarn : lc,
                             s->learn_ui_reset_confirm ? "CONFIRM RESET ALL" : "Reset All MIDI");
                    ui->text(ui->ctx, 210, y, 1, sel ? kColWarn : kColMuted,
                             s->learn_ui_reset_confirm ? "CUS!" : "CUS");
                }
            }
        }
    }

    draw_footer(s, ui);
    P->screen_present(0, 0, 320, 172);
    s->dirty = 0;
}

/* ---- Encoder Events ------------------------------------------------------- */
void handle_input(AppState *s, const resona_event *ev)
{
    /* Long-presses: swallowed in MIDI Learn mode/wait (NEVER triggers Freeze/Infinite!) */
    if (ev->kind == RESONA_EVENT_LONG) {
        cancel_sel_click(s);
        if (s->learn_active) {
            cancel_learn(s, 1);
            return;
        }
        if (s->page == PAGE_MIDI_LEARN && s->learn_ui_open) {
            s->learn_ui_open = 0u;
            s->learn_ui_reset_confirm = 0u;
            set_status(s, "MIDI LEARN CLOSED");
            s->dirty = 1;
            return;
        }
        uint32_t st = cur_packed_state(s);
        if ((st & WS_STATE_REVERB_ON) == 0u) {
            set_status(s, "REVERB OFF");
        } else if (ev->input == RESONA_INPUT_CUSTOMIZE) {
            st = ws_toggle_freeze(st);
            set_status(s, (st & WS_STATE_FREEZE) ? "FREEZE ON" : "FREEZE RELEASED");
        } else {
            st = ws_toggle_infinite(st);
            set_status(s, (st & WS_STATE_INFINITE) ? "INFINITE ON" : "INFINITE RELEASED");
        }
        st = ws_normalize_state(st, nullptr);
        s->store.live.core[WS_CORE_STATE] = (float)st;
        push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
        mark_store_dirty(s);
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
        if (s->page == PAGE_MIDI_LEARN) {
            /* SELECTOR always stays global nav & exit route */
            if (s->learn_active && !s->learn_from_editor) cancel_learn(s, 0);
            s->learn_ui_open = 0u;
            s->learn_ui_reset_confirm = 0u;
            advance_page(s);
            return;
        }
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
        if (s->page == PAGE_MIDI_LEARN) {
            if (!s->learn_ui_open) {
                s->learn_ui_open = 1u;
                s->learn_ui_reset_confirm = 0u;
            } else if (s->learn_active) {
                cancel_learn(s, 1);
            } else {
                uint32_t r = s->learn_ui_row;
                if (r < kLearnRowTargetEnd) {
                    s->learn_active = 1u;
                    s->learn_kind = WS_LK_CC_TARGET;
                    s->learn_idx = (uint8_t)r;
                    s->learn_slot = WS_LEARN_NONE;
                    s->learn_from_editor = 0u;
                    set_status(s, "MOVE MIDI CONTROL...");
                } else if (r < kLearnRowPcEnd) {
                    s->learn_active = 1u;
                    s->learn_kind = WS_LK_PRESET_PC;
                    s->learn_idx = (uint8_t)(r - kLearnRowTargetEnd);
                    s->learn_slot = WS_LEARN_NONE;
                    s->learn_from_editor = 0u;
                    set_status(s, "SEND PROGRAM CHANGE...");
                } else if (r < kLearnRowDirectEnd) {
                    uint32_t di = r - kLearnRowPcEnd;
                    ws_direct_preset_map d = s->store.midi_learn.direct[di];
                    uint8_t ds = ws_direct_is_used(d) ? ws_direct_slot(d) : (uint8_t)di;
                    s->learn_active = 1u;
                    s->learn_kind = WS_LK_DIRECT;
                    s->learn_idx = (uint8_t)di;
                    s->learn_slot = ds;
                    s->learn_from_editor = 0u;
                    set_status(s, "SEND CC OR PC...");
                } else if (r == kLearnRowType) {
                    uint32_t lt = s->learn_ui_last_target < WS_LEARN_CC_TARGETS ? s->learn_ui_last_target : 0u;
                    if (ws_lt_is_switch(lt)) {
                        s->store.midi_learn.targets[lt].mode = (uint8_t)(s->store.midi_learn.targets[lt].mode ? WS_SW_FOLLOW : WS_SW_TOGGLE);
                        store_save(s);
                    } else if (ws_lt_is_knob(lt)) {
                        s->store.midi_learn.targets[lt].mode = (uint8_t)((s->store.midi_learn.targets[lt].mode + 1u) % 3u);
                        store_save(s);
                    }
                } else if (r == kLearnRowDirSlot) {
                    uint32_t di = s->learn_ui_last_direct < WS_LEARN_DIRECT_MAX ? s->learn_ui_last_direct : 0u;
                    ws_direct_preset_map &d = s->store.midi_learn.direct[di];
                    uint8_t ds = ws_direct_is_used(d) ? ws_direct_slot(d) : (uint8_t)di;
                    ds = (uint8_t)((ds + 1u) % WIDESKY_PRESET_COUNT);
                    if (ws_direct_is_mapped(d)) {
                        d = ws_direct_pack(ds, ws_direct_is_pc(d), d.num);
                    } else {
                        d.slot_flags = ds;
                        d.num = WS_LEARN_NONE;
                    }
                    store_save(s);
                } else if (r == kLearnRowClearOne) {
                    clear_learn_entry(s, s->learn_ui_last_kind, s->learn_ui_last_idx);
                    store_save(s);
                    set_status(s, "CLEARED MAPPING");
                } else if (r == kLearnRowResetAll) {
                    if (!s->learn_ui_reset_confirm) {
                        s->learn_ui_reset_confirm = 1u;
                        set_status(s, "PRESS CUS AGAIN TO RESET");
                    } else {
                        s->learn_ui_reset_confirm = 0u;
                        ws_midi_learn_init_defaults(&s->store.midi_learn);
                        store_save(s);
                        set_status(s, "ALL MIDI LEARN RESET");
                    }
                }
            }
            s->dirty = 1;
            return;
        }
        if (s->page == PAGE_PRESETS) {
            /* Direct overwrite (Guard 7 rejected!) then open rename editor */
            uint32_t slot = s->preset_cursor;
            ws_preset_record *pr = &s->store.presets[slot];
            pr->used = 1u;
            get_live_limiter(s, &pr->lim_on, &pr->lim_ceil, &pr->lim_knee);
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
            if (!(s->page == PAGE_CORE && s->cursor == 5u && kWsMachines[cur_machine(s)].mod_fixed)) {
                s->editing = !s->editing;
            }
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
                s->page = (ev->value > 0) ? PAGE_MIDI_LEARN : PAGE_PRESETS;
                s->cursor = 0u;
                if (s->page == PAGE_PRESETS) s->preset_cursor = WIDESKY_PRESET_COUNT - 1u;
            } else if (s->page == PAGE_MIDI_LEARN) {
                /* SELECTOR never swallowed by MIDI Learn: always navigates & exits */
                if (s->learn_active && !s->learn_from_editor) cancel_learn(s, 0);
                s->learn_ui_open = 0u;
                s->learn_ui_reset_confirm = 0u;
                s->page = (ev->value > 0) ? PAGE_CORE : PAGE_INFO;
                s->cursor = 0u;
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
        if (s->page == PAGE_MIDI_LEARN) {
            s->learn_ui_open = 1u;
            s->learn_ui_reset_confirm = 0u;
            int nr = ((int)s->learn_ui_row + ev->value) % (int)kLearnRowCount;
            if (nr < 0) nr += (int)kLearnRowCount;
            s->learn_ui_row = (uint8_t)nr;
            if ((uint32_t)nr < kLearnRowTargetEnd) {
                s->learn_ui_last_kind = WS_LK_CC_TARGET;
                s->learn_ui_last_idx = (uint8_t)nr;
                s->learn_ui_last_target = (uint8_t)nr;
            } else if ((uint32_t)nr < kLearnRowPcEnd) {
                s->learn_ui_last_kind = WS_LK_PRESET_PC;
                s->learn_ui_last_idx = (uint8_t)((uint32_t)nr - kLearnRowTargetEnd);
            } else if ((uint32_t)nr < kLearnRowDirectEnd) {
                s->learn_ui_last_kind = WS_LK_DIRECT;
                s->learn_ui_last_idx = (uint8_t)((uint32_t)nr - kLearnRowPcEnd);
                s->learn_ui_last_direct = s->learn_ui_last_idx;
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
                    mark_store_dirty(s);
                    break;
                }
                case 2: {
                    float pd = s->store.live.core[WS_P_PREDELAY];
                    float delta = accel_step(s, 2u, WS_UNIT_PREDLY, ev->value, pd);
                    pd = ws_clampf(pd + delta, 0.0f, WS_PREDELAY_MAX_MS);
                    s->store.live.core[WS_P_PREDELAY] = pd;
                    push_param(s, WS_P_PREDELAY, pd);
                    mark_store_dirty(s);
                    break;
                }
                case 3:
                case 4:
                case 5: {
                    uint32_t pi = s->cursor;
                    if (pi == 5u && kWsMachines[m].mod_fixed) break; /* Fixed on Reflections; preserve stored value */
                    float v = s->store.live.core[pi];
                    float delta = accel_step(s, pi, WS_UNIT_PERCENT, ev->value, v);
                    v = ws_clampf(v + delta, 0.0f, 100.0f);
                    s->store.live.core[pi] = v;
                    push_param(s, pi, v);
                    mark_store_dirty(s);
                    break;
                }
                case 6: {
                    uint32_t st = cur_packed_state(s);
                    st = (st & WS_STATE_REVERB_ON) ? 0u : WS_STATE_REVERB_ON; /* Item 9 */
                    s->store.live.core[WS_CORE_STATE] = (float)st;
                    push_param(s, WS_P_STATE, (float)cur_packed_state_and_lim(s));
                    mark_store_dirty(s);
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
                if (idx > 8) idx = 8;
                v = (float)kWsShimmerSemitones[idx];
            } else {
                float delta = accel_step(s, 100u + c, cs->unit_kind, ev->value, v);
                v = ws_clamp_ctrl(m, c, v + delta, nullptr);
            }
            s->store.live.ctrls[m * 5u + c] = v;
            push_param(s, WS_P_CTRL1 + c, v);
            mark_store_dirty(s);
        }
        s->dirty = 1;
    }
}

void init_particles(AppState *s)
{
    for (uint32_t i = 0; i < 256u; ++i) {
        s->sin_lut[i] = (int16_t)(resona_sinf((float)i * (2.0f * RESONA_PI / 256.0f)) * 1024.0f);
    }
    uint32_t rng = 0x57534B59u;
    auto next_r = [&rng]() -> uint32_t {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    for (uint32_t i = 0; i < kParticleCount; ++i) {
        Particle &p = s->particles[i];
        int32_t x = 4 + (int32_t)(next_r() % 312u);
        /* Triangular horizontal band matching examples/particle-visualizer.html (no spiral) */
        int32_t r1 = (int32_t)(next_r() & 255u);
        int32_t r2 = (int32_t)(next_r() & 255u);
        int32_t r3 = (int32_t)(next_r() & 255u);
        /* Less-thick middle row: range roughly [-16..+16] px at rest */
        int32_t spr = ((r1 + r2 + r3 - 384) * 16) / 384; /* px */
        p.x_q4      = (int16_t)(x * 16);
        p.spread_q4 = (int16_t)(spr * 16);
        p.phase     = (uint16_t)(next_r() & 0xFFFFu);
        p.drift     = (uint16_t)(next_r() & 0xFFFFu);
        p.col_idx   = (i % 17u == 0u) ? 2u : ((i % 7u == 0u) ? 1u : 0u);
        p.size      = ((next_r() & 7u) == 0u) ? 2u : 1u;
    }
}

void draw_visualizer(AppState *s)
{
    static constexpr uint16_t kVizBg   = RESONA_RGB(5, 7, 13);
    static constexpr uint16_t kColCyan = RESONA_RGB(125, 211, 252);
    static constexpr uint16_t kColWht  = RESONA_RGB(229, 237, 247);
    static constexpr uint16_t kColOrg  = RESONA_RGB(251, 146, 60);
    static constexpr uint16_t kColLbl  = RESONA_RGB(203, 213, 225);

    uint16_t *px = nullptr;
    uint32_t stride = 320u;
    resona_ui *ui = P->screen_begin(&px, &stride);
    if (!px || !ui) return;

    /* Clear full framebuffer directly (zero draw-call overhead for 1500 fine particles) */
    for (uint32_t y = 0u; y < 172u; ++y) {
        uint16_t *row = px + y * stride;
        for (uint32_t x = 0u; x < 320u; ++x) row[x] = kVizBg;
    }

    float decay_ms = ws_clampf(s->store.live.core[WS_P_DECAY], 133.0f, 50000.0f);
    float decay_norm = ws_clampf((resona_log2f(decay_ms) - resona_log2f(133.0f)) /
                                 (resona_log2f(50000.0f) - resona_log2f(133.0f)), 0.0f, 1.0f);
    float target_hit = (float)s->out_lvl / 9.0f;
    s->viz_hit += (target_hit - s->viz_hit) * (target_hit > s->viz_hit ? 0.35f : 0.08f);
    float hit = s->viz_hit;

    /* Constant slow movement + synchronized vibration + wider spread when reverb is longer */
    int32_t travel = (int32_t)(2.0f + hit * (8.0f + 16.0f * decay_norm));
    int32_t away_q8 = (int32_t)((1.0f + hit * (0.9f + 2.2f * decay_norm)) * 256.0f);
    int32_t vib_amp_x = (int32_t)(hit * (3.0f + 5.0f * decay_norm));
    int32_t vib_amp_y = (int32_t)(hit * (3.0f + 6.0f * decay_norm));
    uint32_t t = s->viz_t_ms;
    uint32_t tslow_x = t / 18u;
    uint32_t tslow_y = t / 24u;
    uint32_t tvib_x  = (t * 9u) / 4u;
    uint32_t tvib_y  = (t * 11u) / 4u;

    for (uint32_t i = 0u; i < kParticleCount; ++i) {
        const Particle &p = s->particles[i];
        int32_t sx = (s->sin_lut[(tslow_x + (p.drift >> 8)) & 255u] * travel) >> 10;
        int32_t sy = (s->sin_lut[(tslow_y + (p.phase >> 8) + 64u) & 255u] * travel) >> 11;
        int32_t vx = vib_amp_x ? ((s->sin_lut[(tvib_x + (p.phase >> 8)) & 255u] * vib_amp_x) >> 10) : 0;
        int32_t vy = vib_amp_y ? ((s->sin_lut[(tvib_y + (p.drift >> 8) + 64u) & 255u] * vib_amp_y) >> 10) : 0;
        int32_t px_x = (p.x_q4 >> 4) + sx + vx;
        int32_t px_y = 86 + (((int32_t)p.spread_q4 * away_q8) >> 12) + sy + vy;
        if (px_x >= 0 && px_x < 320 && px_y >= 0 && px_y < 172) {
            uint16_t col = (p.col_idx == 2u) ? kColOrg : (p.col_idx == 1u ? kColWht : kColCyan);
            px[(uint32_t)px_y * stride + (uint32_t)px_x] = col;
            if (p.size > 1u && px_x + 1 < 320 && px_y + 1 < 172) {
                px[(uint32_t)px_y * stride + (uint32_t)(px_x + 1)] = col;
                px[(uint32_t)(px_y + 1) * stride + (uint32_t)px_x] = col;
            }
        }
    }
    char lbl[40];
    uint32_t m = cur_machine(s);
    P->format(lbl, sizeof(lbl), "WIDESKY %s", kWsMachines[m].name);
    ui->text(ui->ctx, 10, 156, 1, kColLbl, lbl);
    P->screen_present(0, 0, 320, 172);
    s->dirty = 0;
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
    s->idle_ms = 0u;
    s->viz_t_ms = 0u;
    s->viz_accum_ms = 0u;
    s->viz_active = 0u;
    s->viz_hit = 0.0f;
    s->uptime_ms = 0u;
    s->store_dirty_ms = 0u;
    s->store_dirty = 0u;
    s->block_frames = 0u;
    s->sample_rate = 48000u;
    s->midi_send_err = 0u;
    s->ble_tx_head = 0u;
    s->ble_tx_tail = 0u;
    s->ble_tx_count = 0u;
    s->read_all_active = 0u;
    s->read_all_slot = 0u;
    s->read_all_seq = 0u;
    s->read_all_port = 0u;
    s->learn_active = 0u;
    s->learn_kind = 0u;
    s->learn_idx = 0u;
    s->learn_slot = 0u;
    s->learn_reply_port = 0u;
    s->learn_reply_seq = 0u;
    s->learn_from_editor = 0u;
    s->learn_ui_open = 0u;
    s->learn_ui_row = 0u;
    s->learn_ui_last_kind = WS_LK_CC_TARGET;
    s->learn_ui_last_idx = 0u;
    s->learn_ui_last_target = 0u;
    s->learn_ui_last_direct = 0u;
    s->learn_ui_reset_confirm = 0u;
    if (P->device_info) {
        resona_device_info di{};
        P->device_info(&di);
        if (di.block_frames > 0u) s->block_frames = di.block_frames;
        if (di.sample_rate > 0u) s->sample_rate = di.sample_rate;
    }
    init_particles(s);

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
            ws_midi_learn_sanitize(&s->store.midi_learn);
            /* Upgrade older store flags seamlessly without wiping presets: fill default limiter */
            if ((s->store.header.reserved[0] & (1u << 24)) == 0u) {
                set_live_limiter(s, (uint8_t)WS_LIM_DEFAULT_ON, (uint8_t)WS_LIM_DEFAULT_CEIL, (uint8_t)WS_LIM_DEFAULT_KNEE);
                for (uint32_t i = 0u; i < WIDESKY_PRESET_COUNT; ++i) {
                    s->store.presets[i].lim_on   = (uint8_t)WS_LIM_DEFAULT_ON;
                    s->store.presets[i].lim_ceil = (uint8_t)WS_LIM_DEFAULT_CEIL;
                    s->store.presets[i].lim_knee = (uint8_t)WS_LIM_DEFAULT_KNEE;
                }
            }
            /* Guard 12: boot releases Freeze & Infinite, preserves Reverb ON/OFF + live + 12 presets */
            s->store.live.core[WS_CORE_STATE] = (float)(cur_packed_state(s) & WS_STATE_REVERB_ON);
        } else if (s->store.header.magic == WIDESKY_STORE_MAGIC &&
                   (s->store.header.version == 1u || s->store.header.version == 2u) &&
                   s->store.header.preset_count == WIDESKY_PRESET_COUNT &&
                   s->store.header.crc32 == ws_crc32(&s->store.live, WS_STORE_V2_PAYLOAD_BYTES)) {
            /* Lossless v1/v2 -> v3 migration: preserve all 12 presets, live settings & limiter */
            s->store_ok = 1;
            if ((s->store.header.reserved[0] & (1u << 24)) == 0u) {
                set_live_limiter(s, (uint8_t)WS_LIM_DEFAULT_ON, (uint8_t)WS_LIM_DEFAULT_CEIL, (uint8_t)WS_LIM_DEFAULT_KNEE);
                for (uint32_t i = 0u; i < WIDESKY_PRESET_COUNT; ++i) {
                    s->store.presets[i].lim_on   = (uint8_t)WS_LIM_DEFAULT_ON;
                    s->store.presets[i].lim_ceil = (uint8_t)WS_LIM_DEFAULT_CEIL;
                    s->store.presets[i].lim_knee = (uint8_t)WS_LIM_DEFAULT_KNEE;
                }
            }
            ws_midi_learn_init_defaults(&s->store.midi_learn);
            s->store.live.core[WS_CORE_STATE] = (float)(cur_packed_state(s) & WS_STATE_REVERB_ON);
            store_save(s);
            set_status(s, "MIGRATED STORE TO V3");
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
        s->idle_ms = 0u;
        if (s->viz_active) {
            /* Wake on SELECTOR or CUSTOMIZE; consume wake gesture so no unintended edit/save runs */
            s->viz_active = 0u;
            s->dirty = 1;
            return;
        }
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
        refresh_meters_and_load(s);
    }
}

void app_frame(void *state, uint32_t ms)
{
    AppState *s = static_cast<AppState *>(state);
    uint32_t dt = (ms > 0u && ms <= 500u) ? ms : 33u;
    s->frame_count++;
    s->uptime_ms += dt;
    s->viz_t_ms += dt;
    s->viz_accum_ms += dt;
    ble_tx_drain_one(s);
    if (s->read_all_active && s->ble_tx_count == 0u) {
        if (s->read_all_slot < WIDESKY_PRESET_COUNT) {
            tx_preset_pair(s, s->read_all_port, s->read_all_seq, s->read_all_slot++);
        } else {
            uint32_t rport = s->read_all_port;
            uint8_t  rseq  = s->read_all_seq;
            s->read_all_active = 0u;
            s->read_all_slot   = 0u;
            send_ack(s, rport, rseq, WS_CMD_READ_ALL, WS_ERR_OK, (uint8_t)WIDESKY_PRESET_COUNT, 0u);
        }
    }
    if (s->store_dirty && s->uptime_ms >= s->store_dirty_ms) {
        store_save(s);
    }
    if ((s->frame_count % 5u) == 0u) {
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
    if (!s->renaming && !s->learn_active) {
        if (!s->viz_active) {
            s->idle_ms += dt;
            if (s->idle_ms >= kIdleVizMs) {
                s->viz_active = 1u;
                s->dirty = 1;
            }
        }
    } else {
        s->idle_ms = 0u;
    }
    if (s->viz_active) {
        if (s->viz_accum_ms >= 75u) {
            s->viz_accum_ms = 0u;
            draw_visualizer(s);
        }
    } else if (s->dirty) {
        draw_screen(s);
    }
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
