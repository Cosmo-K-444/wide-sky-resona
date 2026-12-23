/*
 * WideSky — Resona Box Sound Module Entry Point
 * ABI 2, Target RBX1, strict 12 parameters (packed state in param 11).
 * Personal use only. No distribution.
 */
#include <resona/module.h>
#include <resona/parameters.h>
#include "dsp_core.h"

namespace {

static constexpr uint32_t kBufPreDelayId = 1u;
static constexpr uint32_t kBufArenaId    = 2u;
static constexpr uint32_t kBufAuxId      = 3u;
static constexpr uint32_t kBufHistId     = 4u;

const resona_buffer_request kMemRequests[] = {
    {kBufPreDelayId, RESONA_MEMORY_PSRAM, widesky::kPreDelaySamples * sizeof(float), 128u},
    {kBufArenaId,    RESONA_MEMORY_PSRAM, widesky::kArenaSamples    * sizeof(float), 128u},
    {kBufAuxId,      RESONA_MEMORY_PSRAM, widesky::kAuxSamples      * sizeof(float), 128u},
    {kBufHistId,     RESONA_MEMORY_PSRAM, widesky::kHistSamples     * sizeof(float), 128u},
};

const resona_memory_profile kMemProfile = {
    RESONA_MEMORY_VERSION, sizeof(resona_memory_profile), 4u, kMemRequests
};

/* Strict 12 parameters (Blocker 1: names <= 12 chars; App draws full names) */
const resona_param kParams[WIDESKY_MODULE_PARAMS] = {
    {"MACHINE",   0.0f,    11.0f,    0.0f, ""},
    {"DECAY",    50.0f, 50000.0f, 1200.0f, "ms"},
    {"PRE-DELAY", 0.0f,  1500.0f,    0.0f, "ms"},
    {"MIX",       0.0f,   100.0f,   35.0f, "%"},
    {"TONE",      0.0f,   100.0f,   50.0f, "%"},
    {"MOD",       0.0f,   100.0f,   30.0f, "%"},
    {"CTRL 1",  -12.0f,  3000.0f,   60.0f, ""},
    {"CTRL 2",    0.0f,  2000.0f,   50.0f, ""},
    {"CTRL 3",    0.0f,   120.0f,   30.0f, ""},
    {"CTRL 4",    0.0f,   100.0f,   50.0f, ""},
    {"CTRL 5",    0.0f,   100.0f,   50.0f, ""},
    {"STATE",     0.0f, WS_STATE_PACKED_MAX, 144881.0f, ""}
};

const char *const kMachineChoices[12] = {
    "Room", "Hall", "Plate", "Spring", "Swell", "Bloom",
    "Cloud", "Chorale", "Shimmer", "Magneto", "Nonlinear", "Reflections"
};

const resona_param_ext kParamExt[WIDESKY_MODULE_PARAMS] = {
    {RESONA_PARAM_CHOICE,  0.0f, 12u, kMachineChoices},
    {RESONA_PARAM_LOG,     0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr},
    {0u,                   0.0f,  0u, nullptr}, /* Item 8: avoid rounding fractional GR readback */
};

struct State {
    resona_parameter_inbox inbox;
    widesky::DspState dsp;
    float ui_mirror[WIDESKY_MODULE_PARAMS];
};

void mod_init(void *ptr, const resona_host *host)
{
    if (!ptr) return;
    State *st = static_cast<State *>(ptr);
    st->inbox = {};
    const resona_buffer *b_pd    = (host && host->memory) ? resona_buffer_find(host->memory, kBufPreDelayId) : nullptr;
    const resona_buffer *b_arena = (host && host->memory) ? resona_buffer_find(host->memory, kBufArenaId)    : nullptr;
    const resona_buffer *b_aux   = (host && host->memory) ? resona_buffer_find(host->memory, kBufAuxId)      : nullptr;
    const resona_buffer *b_hist  = (host && host->memory) ? resona_buffer_find(host->memory, kBufHistId)     : nullptr;

    float *pd    = (b_pd    && b_pd->data    && b_pd->bytes    >= kMemRequests[0].bytes) ? static_cast<float *>(b_pd->data)    : nullptr;
    float *arena = (b_arena && b_arena->data && b_arena->bytes >= kMemRequests[1].bytes) ? static_cast<float *>(b_arena->data) : nullptr;
    float *aux   = (b_aux   && b_aux->data   && b_aux->bytes   >= kMemRequests[2].bytes) ? static_cast<float *>(b_aux->data)   : nullptr;
    float *hist  = (b_hist  && b_hist->data  && b_hist->bytes  >= kMemRequests[3].bytes) ? static_cast<float *>(b_hist->data)  : nullptr;

    float sr = host ? (float)host->sample_rate : 48000.0f;
    widesky::dsp_init(st->dsp, sr, pd, arena, aux, hist);
    for (uint32_t i = 0; i < WIDESKY_MODULE_PARAMS; ++i) st->ui_mirror[i] = st->dsp.params[i];
}

void mod_reset(void *ptr)
{
    State *st = static_cast<State *>(ptr);
    widesky::dsp_clear_buffers(st->dsp);
}

void mod_set_param(void *ptr, uint32_t idx, float value)
{
    State *st = static_cast<State *>(ptr);
    if (idx >= WIDESKY_MODULE_PARAMS) return;
    st->ui_mirror[idx] = value;
    resona_parameter_publish(&st->inbox, idx, value);
}

float mod_get_param(const void *ptr, uint32_t idx)
{
    const State *st = static_cast<const State *>(ptr);
    if (idx >= WIDESKY_MODULE_PARAMS) return 0.0f;
    if (idx == WS_P_STATE) {
        /* Decision 1: piggyback read-only limiter GR (0..0.90) as fractional tag (Loop+Tail pattern). */
        float gr_frac = st->dsp.lim_gr * 0.90f;
        if (gr_frac < 0.0f) gr_frac = 0.0f;
        if (gr_frac > 0.90f) gr_frac = 0.90f;
        return st->dsp.params[WS_P_STATE] + gr_frac;
    }
    return st->dsp.params[idx];
}

void mod_process(void *ptr, const float *const *in, float *const *out, uint32_t frames)
{
    if (!ptr || !in || !in[0] || !out || !out[0]) return;
    State *st = static_cast<State *>(ptr);
    float values[WIDESKY_MODULE_PARAMS];
    uint32_t mask = resona_parameter_consume(&st->inbox, values);
    if (mask) {
        /* Apply machine switch first so subsequent decay/ctrl clamp against new machine */
        if (mask & (1u << WS_P_MACHINE)) widesky::dsp_set_param(st->dsp, WS_P_MACHINE, values[WS_P_MACHINE]);
        for (uint32_t i = 0; i < WIDESKY_MODULE_PARAMS; ++i) {
            if (i == WS_P_MACHINE) continue;
            if (mask & (1u << i)) widesky::dsp_set_param(st->dsp, i, values[i]);
        }
    }
    widesky::dsp_process(st->dsp, in[0], out[0], frames);
}

const resona_module kModule = {
    RESONA_MODULE_ABI,
    sizeof(resona_module),
    WIDESKY_MODULE_ID,
    "WideSky Reverb",
    WIDESKY_VERSION_STR,
    RESONA_LAYOUT_MONO,
    RESONA_RATE_48000,
    sizeof(State),
    WIDESKY_MODULE_PARAMS,
    kParams,
    kParamExt,
    mod_init,
    mod_reset,
    mod_set_param,
    mod_process,
    nullptr, /* Box App draws the UI */
    nullptr,
    mod_get_param,
    nullptr,
    &kMemProfile,
    RESONA_MEMORY_FAST,
    nullptr
};

} /* namespace */

extern "C" RESONA_EXPORT const resona_module *resona_module_get(void)
{
    return &kModule;
}
