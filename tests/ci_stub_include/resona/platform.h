/* Host-only CI stub for <resona/platform.h> (matches SDK 1.0.0 surface used by app/src/app.cpp). */
#ifndef RESONA_PLATFORM_H
#define RESONA_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RESONA_PLATFORM_VERSION 1u
#define RESONA_EXPORT

#define RESONA_OK 0
#define RESONA_ERR_ARG -1
#define RESONA_ERR_STATE -2
#define RESONA_ERR_NO_MEMORY -3
#define RESONA_ERR_STORAGE -4
#define RESONA_ERR_UNSUPPORTED -5
#define RESONA_ERR_TIMEOUT -6

#define RESONA_APP_EV_INPUT 1
#define RESONA_APP_EV_KEY 2
#define RESONA_APP_EV_MIDI 3
#define RESONA_APP_EV_CTRL 4
#define RESONA_APP_EV_CHANGED 5
#define RESONA_APP_EV_TIMER 6
#define RESONA_APP_EV_AUDIO 7

#define RESONA_MIDI_USB 0u
#define RESONA_MIDI_BLE 1u
#define RESONA_MIDI_UART 2u

#define RESONA_CHANGED_PRESET 1
#define RESONA_CHANGED_EFFECT 2
#define RESONA_CHANGED_CHAIN 3
#define RESONA_CHANGED_MODELS 4
#define RESONA_CHANGED_GLOBAL 5
#define RESONA_CHANGED_WIRELESS 6
#define RESONA_CHANGED_USB 7
#define RESONA_CHANGED_PROGRAM_JOB 8

#define RESONA_EVENT_TURN 1u
#define RESONA_EVENT_CLICK 2u
#define RESONA_EVENT_LONG 3u
#define RESONA_EVENT_DOUBLE 4u

#define RESONA_INPUT_SELECTOR 0u
#define RESONA_INPUT_CUSTOMIZE 1u

#define RESONA_SETTING_VOLUME 1
#define RESONA_SETTING_BYPASS 2
#define RESONA_SETTING_MIDI_CHANNEL 8

#define RESONA_CHAIN_MAX 5u
#define RESONA_CHAIN_BUILTIN 1u
#define RESONA_CHAIN_RPK 2u

#define RESONA_PROGRAM_LOAD 1u
#define RESONA_PROGRAM_IDLE 0u
#define RESONA_PROGRAM_COMPLETE 5u
#define RESONA_PROGRAM_FAILED 6u
#define RESONA_PROGRAM_CANCELLED 7u

#define RESONA_PRESET_NAME 16u

#define RESONA_RGB(r, g, b) \
    ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

typedef struct resona_event {
    uint32_t kind;
    uint32_t input;
    int32_t value;
} resona_event;

typedef struct resona_ui {
    uint16_t width;
    uint16_t height;
    void *ctx;
    void (*clear)(void *ctx, uint16_t color);
    void (*rect)(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
    void (*text)(void *ctx, int32_t x, int32_t y, uint32_t scale, uint16_t color, const char *s);
    uint32_t ext;
} resona_ui;

typedef struct resona_app_event {
    uint32_t kind;
    uint32_t time_ms;
    union {
        resona_event input;
        struct { uint32_t key; uint32_t down; } key;
        struct { uint32_t port; uint32_t len; const uint8_t *data; } midi;
        struct { uint32_t len; const uint8_t *data; } ctrl;
        struct { uint32_t what; uint32_t index; } changed;
        struct { uint32_t id; } timer;
        struct { uint32_t block_frames; uint32_t sample_rate; int32_t tripped_role; } audio;
    } u;
} resona_app_event;

typedef struct resona_preset_info {
    uint32_t used;
    uint32_t enabled;
    uint32_t effect_count;
    char name[RESONA_PRESET_NAME + 1];
    uint8_t reserved[3];
} resona_preset_info;

typedef struct resona_program_info {
    uint32_t version, size, effect_count, enabled, encoder_effect, encoder_parameter, flags;
    int32_t active_preset;
    char name[17];
    uint8_t reserved[3];
} resona_program_info;

typedef struct resona_program_job {
    uint32_t version, size, id, action, preset, state, phase, done, total;
    int32_t result;
    uint32_t bank_crc32, elapsed_ms, cache_hits, qualification_misses, cache_entries, cache_bytes;
    int32_t cache_write_error;
    uint32_t queued_id, queued_preset, flags;
    uint32_t active_preset, committed_preset, epoch, owner, cache_writes, boot;
} resona_program_job;

typedef struct resona_chain_effect {
    uint32_t source;
    uint32_t engine;
    uint32_t enabled;
    uint32_t parameter_count;
    int32_t model;
    uint32_t variant;
    uint32_t tripped;
    char name[24];
} resona_chain_effect;

typedef struct resona_chain_view {
    uint32_t version, size, count;
    int32_t active_preset;
    resona_chain_effect effects[RESONA_CHAIN_MAX];
} resona_chain_view;

typedef struct resona_program_resources {
    uint32_t block_frames, period_ticks, budget_ticks;
    uint32_t audio_last_ticks, audio_peak_ticks, reserved_ticks;
    uint32_t fast_total, fast_free, psram_total, psram_free;
    uint32_t code_total, code_used;
} resona_program_resources;

typedef struct resona_device_info {
    char product[24];
    char family[16];
    char platform_version[16];
    char serial[33];
    uint32_t sample_rate;
    uint32_t block_frames;
    uint32_t screen_width;
    uint32_t screen_height;
    uint32_t encoders;
    uint32_t footswitches;
    uint32_t safe_mode;
    uint32_t developer;
} resona_device_info;

typedef struct resona_platform {
    uint32_t version;
    uint32_t size;
    void (*device_info)(resona_device_info *out);
    uint32_t (*millis)(void);
    void (*log)(const char *line);
    int (*timer_start)(uint32_t id, uint32_t period_ms, uint32_t repeat);
    void (*timer_stop)(uint32_t id);
    int (*format)(char *out, uint32_t cap, const char *fmt, ...);
    resona_ui *(*screen_begin)(uint16_t **pixels, uint32_t *stride_px);
    void (*screen_present)(int32_t x, int32_t y, int32_t w, int32_t h);
    int (*setting_get)(uint32_t id, int32_t *value);
    int (*setting_set)(uint32_t id, int32_t value);
    void (*meters)(uint8_t *in_level, uint8_t *out_level, uint8_t *cpu_percent);
    int (*midi_send)(uint32_t port, const uint8_t *data, uint32_t len);
    uint32_t (*app_store_size)(void);
    int (*app_store_read)(uint32_t offset, void *dst, uint32_t len);
    int (*app_store_write)(uint32_t offset, const void *src, uint32_t len);
    int (*preset_info)(uint32_t slot, resona_preset_info *out);
    int (*program_info)(resona_program_info *out);
    int (*program_submit)(uint32_t action, uint32_t preset, const char *name, uint32_t expected_crc32);
    int (*program_job)(resona_program_job *out);
    void (*program_resources)(resona_program_resources *out);
    int (*program_chain)(resona_chain_view *out);
    int (*program_effect_param_get)(uint32_t effect, uint32_t index, float *out);
    int (*program_effect_param_set)(uint32_t effect, uint32_t index, float value);
} resona_platform;

typedef struct resona_app {
    uint32_t platform_version;
    uint32_t struct_size;
    const char *id;
    const char *name;
    const char *version;
    uint32_t state_size;
    uint32_t heap_bytes;
    int (*init)(void *state, const resona_platform *platform);
    void (*event)(void *state, const resona_app_event *ev);
    void (*frame)(void *state, uint32_t ms);
} resona_app;

RESONA_EXPORT const resona_app *resona_app_get(void);

#ifdef __cplusplus
}
#endif

#endif /* RESONA_PLATFORM_H */
