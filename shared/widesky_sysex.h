/*
 * WideSky — Chunked SysEx Protocol Specification (Blocker 4 + Detail 1)
 * Personal use only. No distribution.
 *
 * Opening mark: F0 7D 57 53  (non-commercial 7D + "WS"; avoids platform F0 7D 4E 43)
 * Frame layout:
 *   [0]      0xF0  SysEx start
 *   [1..3]   0x7D, 0x57, 0x53  Private opening mark ("WS")
 *   [4]      ver   Protocol version (0x01)
 *   [5]      cmd   Command ID (7-bit)
 *   [6]      seq   Sequence ID (0..127, echoed in reply/ACK)
 *   [7]      len_hi Payload encoded length bits 7..13 (7-bit)
 *   [8]      len_lo Payload encoded length bits 0..6  (7-bit)
 *   [9..9+N-1]     7-bit packed payload (8-in-7 encoding, every byte 0..127)
 *   [9+N]    chk   XOR of bytes [4..9+N-1] masked with 0x7F
 *   [10+N]   0xF7  SysEx end
 *
 * All incoming frames <= 256 bytes (RBX1 RESONA_APP_MIDI_EVENT_MAX_BYTES).
 * Max chunk raw payload = 164 bytes -> 188 encoded bytes + 11 framing = 199 bytes.
 * Timeout: 2000 ms per message, NO automatic retry.
 */
#ifndef WIDESKY_SYSEX_H
#define WIDESKY_SYSEX_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WS_SYSEX_ID0       0x7Du
#define WS_SYSEX_ID1       0x57u /* 'W' */
#define WS_SYSEX_ID2       0x53u /* 'S' */
#define WS_SYSEX_VER       0x01u
#define WS_SYSEX_MAX_FRAME 256u
#define WS_SYSEX_HDR_LEN   9u
#define WS_SYSEX_TRL_LEN   2u
#define WS_SYSEX_MAX_RAW   180u  /* ceil(180*8/7)=206; 206+11=217 <= 256 */

/* ---- Command IDs ---------------------------------------------------------- */
enum {
    /* Core 9 commands (DESIGN.md §11.26) */
    WS_CMD_READ_ALL    = 0x01, /* Req: empty; App replies with 12x2 preset chunks */
    WS_CMD_READ_ONE    = 0x02, /* Req: [slot]; App replies with 2 chunks of slot */
    WS_CMD_WRITE_ONE   = 0x03, /* Req: chunk 0 or 1 of preset (raw len 164/132) */
    WS_CMD_WRITE_ALL   = 0x04, /* Req: same as WRITE_ONE, batch flag/index 0..11 */
    WS_CMD_RENAME      = 0x05, /* Req: [slot, name_len, name[0..15]] */
    WS_CMD_DELETE      = 0x06, /* Req: [slot] */
    WS_CMD_REORDER     = 0x07, /* Req: [from_slot, to_slot] */
    WS_CMD_READ_LIVE   = 0x08, /* Req: empty; App replies with 2 chunks of live */
    WS_CMD_WRITE_LIVE  = 0x09, /* Req: chunk 0 or 1 of full live state */

    /* Extended interactive editor commands (DESIGN.md §11.28–29) */
    WS_CMD_LIVE_PARAM  = 0x0A, /* Req: [param_idx 0..11, f32 LE] (~20 B frame) */
    WS_CMD_LOAD_PRESET = 0x0B, /* Req: [slot 0..11] loads preset into live */
    WS_CMD_COPY_PRESET = 0x0C, /* Req: [src_slot 0..11, dst_slot 0..11] */
    WS_CMD_GET_INFO    = 0x0D, /* Req: empty; returns schema, count, active, midi_ch, diag */
    WS_CMD_SET_MIDI_CH  = 0x0E, /* Req: [channel 0..16] (0=omni); writes global setting */
    WS_CMD_SET_STATE    = 0x0F, /* Req: [packed_state 0..5] (reverb/freeze/infinite) */
    WS_CMD_SET_LIMITER  = 0x10, /* Req: [lim_on 0/1, lim_ceil 50..100, lim_knee 0..100] */

    /* MIDI Learn commands (Schema v3, all single-frame <= 103 B < 256 B) */
    WS_CMD_GET_LEARN    = 0x11, /* Req: empty; replies LEARN_DATA (80 B raw = 103 B) + ACK */
    WS_CMD_SET_LEARN    = 0x12, /* Req: 80 B raw ws_midi_learn_table; saves, replies LEARN_DATA + ACK */
    WS_CMD_START_LEARN  = 0x13, /* Req: [kind(0..2), idx(0..19), slot(0..11 or 0xFF)] */
    WS_CMD_CANCEL_LEARN = 0x14, /* Req: empty; cancels active learn wait */
    WS_CMD_CLEAR_LEARN  = 0x15, /* Req: [kind(0..2), idx(0..19)] clears single entry */
    WS_CMD_RESET_LEARN  = 0x16, /* Req: empty; resets entire learn table to unmapped */

    /* Replies (Box App -> Web Editor) */
    WS_CMD_ACK          = 0x40, /* [orig_cmd, err_code, detail0, detail1] (+ optional f32 LE) */
    WS_CMD_PRESET_DATA  = 0x41, /* [slot, total=12, chunk_idx, chunk_cnt=2, data...] */
    WS_CMD_LIVE_DATA    = 0x42, /* [chunk_idx, chunk_cnt=2, active_slot+128, data...] */
    WS_CMD_INFO_DATA    = 0x43, /* info/readback packet */
    WS_CMD_LEARN_DATA   = 0x44, /* 80 B raw ws_midi_learn_table (103 B SysEx frame) */
    WS_CMD_LEARN_EVENT  = 0x45  /* [status(0=wait,1=cap,2=cancel), kind, idx, slot, is_pc, num] */
};

/* ---- Error Codes (in ACK[1]) ---------------------------------------------- */
enum {
    WS_ERR_OK           = 0x00,
    WS_ERR_BAD_FRAME    = 0x01, /* Truncated, bad magic/version, or bad F7 */
    WS_ERR_BAD_CHECKSUM = 0x02,
    WS_ERR_BAD_CMD      = 0x03,
    WS_ERR_BAD_SLOT     = 0x04, /* Slot >= 12 */
    WS_ERR_BAD_CHUNK    = 0x05, /* Out-of-order / incomplete chunk */
    WS_ERR_BAD_NAME     = 0x06, /* Invalid char or length > 16 */
    WS_ERR_BAD_VALUE    = 0x07, /* Invalid/non-finite/forbidden state (e.g. 6/7) */
    WS_ERR_STORAGE      = 0x08, /* app_store_write failure */
    WS_ERR_MODULE       = 0x09, /* Preset slot/module param call error */
    WS_ERR_BUSY         = 0x0A,
    WS_ERR_BAD_MIDI_CH  = 0x0B  /* Channel > 16 */
};

/* ---- Preset Chunk Sizing (2 chunks per preset, incl. 3-byte limiter) ------- */
/* Chunk 0 raw: [slot(1), total(1), chunk_idx(1), chunk_cnt(1), used(1), name(16),
 *               lim_on(1), lim_ceil(1), lim_knee(1), core[7](28), ctrls[0..27](112)]
 *               = 164 bytes raw -> 188 enc + 11 = 199 B (<= 256 B!)
 * Chunk 1 raw: [slot(1), total(1), chunk_idx(1), chunk_cnt(1),
 *               ctrls[28..59](128)] = 132 bytes raw -> 151 enc + 11 = 162 B! */
#define WS_PRESET_CHUNK0_CTRLS 28u
#define WS_PRESET_CHUNK1_CTRLS 32u
#define WS_PRESET_CHUNK0_RAW   (5u + 16u + 3u + 7u * 4u + WS_PRESET_CHUNK0_CTRLS * 4u) /* 164 */
#define WS_PRESET_CHUNK1_RAW   (4u + WS_PRESET_CHUNK1_CTRLS * 4u)                      /* 132 */

/* Live Chunk Sizing:
 * Chunk 0 raw: [chunk_idx(1), chunk_cnt(1), active_enc(1), lim_on(1), lim_ceil(1), lim_knee(1),
 *               core[7](28), ctrls[0..27](112)] = 146 bytes raw -> 167 enc + 11 = 178 B!
 * Chunk 1 raw: [chunk_idx(1), chunk_cnt(1),
 *               ctrls[28..59](128)] = 130 bytes raw -> 149 enc + 11 = 160 B! */
#define WS_LIVE_CHUNK0_RAW     (3u + 3u + 7u * 4u + WS_PRESET_CHUNK0_CTRLS * 4u)       /* 146 */
#define WS_LIVE_CHUNK1_RAW     (2u + WS_PRESET_CHUNK1_CTRLS * 4u)                      /* 130 */

/* MIDI Learn Table Sizing:
 * 80 bytes raw -> 92 enc + 11 framing = 103 bytes (single frame <= 256 B). */
#define WS_LEARN_TABLE_RAW     80u
#define WS_LEARN_EVENT_RAW     6u

/* ---- 8-in-7 Encoding / Decoding (all payload bytes guaranteed <= 0x7F) ---- */
static inline uint32_t ws_7bit_encoded_len(uint32_t raw_len)
{
    return (raw_len * 8u + 6u) / 7u;
}

static inline uint32_t ws_7bit_encode(const uint8_t *src, uint32_t src_len,
                                      uint8_t *dst, uint32_t dst_cap)
{
    uint32_t out = 0u;
    uint32_t acc = 0u;
    uint32_t bits = 0u;
    for (uint32_t i = 0; i < src_len; ++i) {
        acc |= ((uint32_t)src[i]) << bits;
        bits += 8u;
        while (bits >= 7u) {
            if (out >= dst_cap) return 0u;
            dst[out++] = (uint8_t)(acc & 0x7Fu);
            acc >>= 7u;
            bits -= 7u;
        }
    }
    if (bits > 0u) {
        if (out >= dst_cap) return 0u;
        dst[out++] = (uint8_t)(acc & 0x7Fu);
    }
    return out;
}

static inline uint32_t ws_7bit_decode(const uint8_t *src, uint32_t src_len,
                                      uint8_t *dst, uint32_t dst_cap)
{
    uint32_t out = 0u;
    uint32_t acc = 0u;
    uint32_t bits = 0u;
    for (uint32_t i = 0; i < src_len; ++i) {
        if (src[i] > 0x7Fu) return 0u;
        acc |= ((uint32_t)src[i]) << bits;
        bits += 7u;
        if (bits >= 8u) {
            if (out >= dst_cap) return 0u;
            dst[out++] = (uint8_t)(acc & 0xFFu);
            acc >>= 8u;
            bits -= 8u;
        }
    }
    return out;
}

static inline uint8_t ws_sysex_checksum(const uint8_t *bytes_from_ver, uint32_t count)
{
    uint8_t x = 0u;
    for (uint32_t i = 0; i < count; ++i) x ^= bytes_from_ver[i];
    return (uint8_t)(x & 0x7Fu);
}

static inline uint32_t ws_sysex_build(uint8_t cmd, uint8_t seq,
                                      const uint8_t *raw, uint32_t raw_len,
                                      uint8_t *out, uint32_t out_cap)
{
    uint32_t enc_len = ws_7bit_encoded_len(raw_len);
    uint32_t total = WS_SYSEX_HDR_LEN + enc_len + WS_SYSEX_TRL_LEN;
    if (total > out_cap || total > WS_SYSEX_MAX_FRAME) return 0u;
    out[0] = 0xF0u;
    out[1] = WS_SYSEX_ID0;
    out[2] = WS_SYSEX_ID1;
    out[3] = WS_SYSEX_ID2;
    out[4] = WS_SYSEX_VER;
    out[5] = (uint8_t)(cmd & 0x7Fu);
    out[6] = (uint8_t)(seq & 0x7Fu);
    out[7] = (uint8_t)((enc_len >> 7) & 0x7Fu);
    out[8] = (uint8_t)(enc_len & 0x7Fu);
    if (raw_len > 0u) {
        if (ws_7bit_encode(raw, raw_len, out + WS_SYSEX_HDR_LEN, enc_len) != enc_len) return 0u;
    }
    uint8_t chk = ws_sysex_checksum(out + 4u, 5u + enc_len);
    out[WS_SYSEX_HDR_LEN + enc_len] = chk;
    out[WS_SYSEX_HDR_LEN + enc_len + 1u] = 0xF7u;
    return total;
}

static inline int ws_sysex_parse(const uint8_t *msg, uint32_t len,
                                 uint8_t *cmd_out, uint8_t *seq_out,
                                 uint8_t *raw_out, uint32_t raw_cap,
                                 uint32_t *raw_len_out)
{
    if (!msg || len < (WS_SYSEX_HDR_LEN + WS_SYSEX_TRL_LEN) || len > WS_SYSEX_MAX_FRAME)
        return WS_ERR_BAD_FRAME;
    if (msg[0] != 0xF0u || msg[len - 1u] != 0xF7u) return WS_ERR_BAD_FRAME;
    if (msg[1] != WS_SYSEX_ID0 || msg[2] != WS_SYSEX_ID1 || msg[3] != WS_SYSEX_ID2)
        return WS_ERR_BAD_FRAME;
    if (msg[4] != WS_SYSEX_VER) return WS_ERR_BAD_FRAME;
    uint32_t enc_len = (((uint32_t)msg[7]) << 7) | (uint32_t)msg[8];
    if (WS_SYSEX_HDR_LEN + enc_len + WS_SYSEX_TRL_LEN != len) return WS_ERR_BAD_FRAME;
    uint8_t expect = ws_sysex_checksum(msg + 4u, 5u + enc_len);
    if (msg[WS_SYSEX_HDR_LEN + enc_len] != expect) return WS_ERR_BAD_CHECKSUM;
    uint32_t max_raw = (enc_len * 7u) / 8u;
    if (max_raw > raw_cap) return WS_ERR_BAD_FRAME;
    uint32_t dec = 0u;
    if (enc_len > 0u) {
        dec = ws_7bit_decode(msg + WS_SYSEX_HDR_LEN, enc_len, raw_out, raw_cap);
        if (dec == 0u) return WS_ERR_BAD_FRAME;
    }
    *cmd_out = msg[5];
    *seq_out = msg[6];
    *raw_len_out = dec;
    return WS_ERR_OK;
}

static inline void ws_put_f32_le(uint8_t *dst, float v)
{
    uint32_t u;
    __builtin_memcpy(&u, &v, 4u);
    dst[0] = (uint8_t)(u & 0xFFu);
    dst[1] = (uint8_t)((u >> 8) & 0xFFu);
    dst[2] = (uint8_t)((u >> 16) & 0xFFu);
    dst[3] = (uint8_t)((u >> 24) & 0xFFu);
}

static inline float ws_get_f32_le(const uint8_t *src)
{
    uint32_t u = ((uint32_t)src[0]) |
                 (((uint32_t)src[1]) << 8) |
                 (((uint32_t)src[2]) << 16) |
                 (((uint32_t)src[3]) << 24);
    float v;
    __builtin_memcpy(&v, &u, 4u);
    return v;
}

#ifdef __cplusplus
}
#endif

#endif /* WIDESKY_SYSEX_H */
