# WideSky Build Report — v0.1.0 (First Consolidated Build)

Personal use only. No distribution. **No commit, no push, no hardware install performed.**

---

## 1. Files Created / Built

| File | Role |
|---|---|
| [shared/widesky_spec.h](file:///E:/Antigravity/wide-sky-resona/shared/widesky_spec.h) | Single source of truth: 12 machines, 60 controls, strict 12 module params, packed state `0..5`, Item 1 & Item 7 tables, Mix law, CC21/CC22 curves, `ws_store_blob` (`3,756 / 4,096 B`) |
| [shared/widesky_sysex.h](file:///E:/Antigravity/wide-sky-resona/shared/widesky_sysex.h) | Chunked SysEx protocol (`F0 7D 57 53`), 8-in-7 codec, XOR checksum, 15 commands + 4 replies, 12 error codes, 2-chunk preset/live framing (`< 256 B`) |
| [module/resona.project.json](file:///E:/Antigravity/wide-sky-resona/module/resona.project.json) | Sound Module manifest (`com.cosmo.widesky.reverb`, ABI 2, RBX1) |
| [module/src/dsp_core.h](file:///E:/Antigravity/wide-sky-resona/module/src/dsp_core.h) | Freestanding C++ DSP core: 12 distinct machine architectures, Guards 1–3, 5, 6, calibrated wet trims, Cloud 50 s FDN |
| [module/src/main.cpp](file:///E:/Antigravity/wide-sky-resona/module/src/main.cpp) | Resona ABI 2 module glue, PSRAM buffer profile (`672 KB`), strict 12 parameters |
| [app/resona.project.json](file:///E:/Antigravity/wide-sky-resona/app/resona.project.json) | Box App manifest (`com.cosmo.widesky.app`, Platform API 1, RBX1) |
| [app/src/app.cpp](file:///E:/Antigravity/wide-sky-resona/app/src/app.cpp) | Box App: 320×172 UI (4 pages, full control names), Item 6 + Q6 accelerator, 12-preset `app_store`, direct overwrite, 16-char rename editor (PC-protected), long-press Freeze/Infinite, MIDI CC20–32 + PC 0–11, chunked SysEx server, Route A preset-slot bridge |
| [editor/index.html](file:///E:/Antigravity/wide-sky-resona/editor/index.html) | Standalone Chrome companion web editor UI |
| [editor/app.js](file:///E:/Antigravity/wide-sky-resona/editor/app.js) | Web editor protocol, USB Web MIDI + Web Bluetooth GATT MIDI, live editing + readback, preset CRUD, global MIDI channel warning, backup export + Guard 9 restore validator |
| [editor/serve.py](file:///E:/Antigravity/wide-sky-resona/editor/serve.py) | Tiny localhost HTTP server (`http://127.0.0.1:8765/`) for Chrome Web Bluetooth secure context |
| [tests/widesky_host_tests.cpp](file:///E:/Antigravity/wide-sky-resona/tests/widesky_host_tests.cpp) | Host unit tests, DSP measurements, Cloud long-decay probe, Guard 3 & clipping report |
| [tests/app_preview.png](file:///E:/Antigravity/wide-sky-resona/tests/app_preview.png) | 320×172 Box App preview render |

**Built RBX1 artifacts (NOT installed):**
- `E:\Antigravity\wide-sky-resona\module\build\com-cosmo-widesky-reverb.rpk` (**21,392 bytes**)
- `E:\Antigravity\wide-sky-resona\app\build\com-cosmo-widesky-app.rpk` (**18,404 bytes**)

**Capture reference check:** `WAV_FILES_IN_REPO=0`. No captures copied.

---

## 2. Real / Model / Placeholder Status (Reported Separately)

| Area | Status | Notes |
|---|---|---|
| RBX1 `.rpk` compilation (module + app) | **REAL** | Compiled with Creator Lab 1.0.2 / SDK 1.0.0 `riscv-none-elf` toolchain |
| 12-machine DSP execution & Guard checks | **MODEL** | Tested offline at 48 kHz via exact shared `dsp_core.h` + `resona-lab check` |
| Box App 320×172 screen render | **MODEL (static preview)** | `resona-lab app preview` rendered `app_preview.png`; physical screen not yet tested |
| Web editor JS syntax & protocol framing | **MODEL** | `node --check` passed; SysEx 2-chunk framing round-trip tested in C++ host suite |
| On-device CPU budget / real-time audio load | **NOT TESTED (hardware Gate 3)** | Desktop timing does not establish RBX1 CPU load |
| On-device PSRAM / SRAM admission | **NOT TESTED (hardware Gate 3)** | Live free heaps must be checked via `resona-lab chain status` before install |
| Cloud 20–50 s hardware decay reach | **NOT TESTED (hardware)** | Model proven to 50 s setting (`g ≤ 0.97998`); hardware ear/stability proof pending |
| USB Web MIDI hardware link | **NOT TESTED (hardware)** | Implemented in `editor/app.js`; awaiting second pedal |
| Bluetooth BLE MIDI hardware link | **NOT TESTED (hardware)** | Implemented in `editor/app.js` + `serve.py`; awaiting second pedal & Chrome localhost test |
| Preset switching on hardware (Route A) | **NOT TESTED (hardware)** | Implemented via `program_effect_param_set/get` |
| Physical encoder acceleration & ear loudness | **NOT TESTED (hardware)** | Judged by hand/ear after install |
| Placeholders | **NONE** | All 12 machines have distinct DSP structures; no stubbed machines |

---

## 3. Exact Build & Verification Commands

```powershell
# Host tests & measurements
clang++.exe -std=c++17 -O2 -Wall -Wno-unused-function -I"<sdk>/include" tests/widesky_host_tests.cpp -o tests/widesky_host_tests.exe
tests/widesky_host_tests.exe                                    # EXIT 0 (85 passed, 0 failed)

# Trust & RBX1 builds
resona-lab.exe trust allow module --acknowledge-native-code     # EXIT 0
resona-lab.exe trust allow app --acknowledge-native-code        # EXIT 0
resona-lab.exe pack build module                                # EXIT 0 (21,392 B)
resona-lab.exe app build app                                    # EXIT 0 (18,404 B)

# Verification
resona-lab.exe pack info module/build/com-cosmo-widesky-reverb.rpk  # EXIT 0
resona-lab.exe check module                                     # EXIT 0 (all gates passed)
resona-lab.exe app preview app --out tests/app_preview.png      # EXIT 0 (320x172, 0 unsupported calls)
node --check editor/app.js                                      # EXIT 0
```

**Bug caught & fixed during verification:**
1. `WS_P_STATE` (`11`) was initially used to index `ws_snapshot.core[7]` — caught by clang `-Warray-bounds`; fixed with `WS_CORE_STATE` (`6`).
2. `dsp_update_coeffs()` left stale `fb_gain[1..7]` when switching to `Magneto`/`Reflections` — fixed by zeroing `fb_gain[0..7]` first.
3. `resona-lab check` flagged `deterministic after reset` because `dsp_clear_buffers()` preserved LFO phases/smoothers — fixed in `dsp_clear_buffers()` while keeping `dsp_clear_tank_only()` preserving LFO phase across manual machine switches (§11.6).
4. Cloud input-side swell fix restored full natural RT60 tail instead of choking the tail with `swell_gain` release.
5. `proc_room` loop missed `base += max_len;` — fixed before first build.

---

## 4. Test Counts & Results

- **Host test suite (`tests/widesky_host_tests.exe`):** **85 passed, 0 failed**
- **`resona-lab check module` (Gates 1 & 2):** **41 / 41 passed, 0 failed** (including `deterministic after reset`, zero NaN/Inf across silence/impulse/DC/square/noise/sweep/pluck, all 12 params at min & max)
- **`resona-lab app preview`:** **0 unsupported calls**, 320×172 PNG rendered cleanly
- **`node --check editor/app.js`:** **PASS (exit 0)**

---

## 5. Memory Use & Storage Layout

### Sound Module (`com-cosmo-widesky-reverb.rpk`)
- Code: **19,896 B** (`193` relocations)
- Fast SRAM `State`: **612 B** (`632 B` host build)
- Declared PSRAM buffers (alignment `128 B`):
  - Buffer 1 (Pre-delay, `73,728` floats = `1.536 s`): **294,912 B** (288 KB)
  - Buffer 2 (Shared tank/delay arena, `81,920` floats): **327,680 B** (320 KB)
  - Buffer 3 (Aux diffusers/ER/shimmer/reverse/fade, `16,384` floats): **65,536 B** (64 KB)
  - **Total PSRAM requested:** **688,128 B (672 KB)** *(vs 4 MiB sanity bound)*

### Box App (`com-cosmo-widesky-app.rpk`)
- Image: **17,616 B** (`16 B` bss, `164` relocations, `0` constructors)
- App `state_size`: **4,492 B** (well under 64 KB limit)
- `heap_bytes`: `0` requested (`resona-lab` reports default 65,536 B pool cap)

### `app_store` Exact Byte Layout (Detail 1: 12 Presets, Full 67 Values Each)
- `ws_store_header`: **32 B** (magic `0x57534B59`, version `1`, count `12`, active `-1..11`, flags, reserved[2], CRC-32)
- `live` (`ws_snapshot`: 7 core `float32` + 60 per-machine `float32`): **268 B** (remembered per-machine live values cost = **240 B**)
- `presets[12]` (`12 × 288 B`, each: `1 B used` + `16 B name` + `3 B pad` + `268 B snapshot`): **3,456 B**
- **Grand total:** **3,756 / 4,096 B** (**340 B spare**)

---

## 6. DSP Model Measurements (Offline 48 kHz)

### Matched Loudness (0.5 s 220 Hz Note Burst, 0.95 Peak, Final Calibrated Trims)
| Machine | Start Trim (§11.4) | Final Trim | Note RMS (dB) | Wet Peak (pre-trim) | `>0.95` Hits (Lim OFF) | `±2.0` Bound Hits |
|---|---:|---:|---:|---:|---:|---:|
| Room | 1.00 | **0.26** | -15.84 | 1.216 | 4,396 | 0 |
| Hall | 1.00 | **0.95** | -16.01 | 0.331 | 0 | 0 |
| Plate | 0.95 | **0.22** | -16.11 | 1.495 | 5,672 | 0 |
| Spring | 1.00 | **0.92** | -16.02 | 0.395 | 0 | 0 |
| Swell | 1.05 | **1.34** | -16.01 | 0.241 | 0 | 0 |
| Bloom | 1.05 | **1.26** | -16.03 | 0.268 | 0 | 0 |
| Cloud | 1.10 | **2.35** | -16.00 | 0.163 | 0 | 0 |
| Chorale | 1.00 | **4.76** | -16.01 | 0.138 | 0 | 0 |
| Shimmer | 0.95 | **1.65** | -15.99 | 0.313 | 0 | 0 |
| Magneto | 1.00 | **0.64** | -16.01 | 0.686 | 0 | 0 |
| Nonlinear | 1.00 | **0.25** | -16.12 | 1.270 | 3,930 | 0 |
| Reflections | 0.90 | **0.68** | -16.03 | 0.397 | 0 | 0 |

**Note-burst loudness spread:** **0.28 dB** (`-16.12 dB` to `-15.84 dB` — inside ±1.0 dB target!).
**Limiter-disabled clipping observation (Guard 1, OFF first run):** `Room`, `Plate`, and `Nonlinear` exceeded `0.95` pre-trim wet peak on a hot `0.95` sustained sine burst (`4,396`, `5,672`, and `3,930` hits respectively); zero `±2.0` soft-bound hits. Hardware listening test required before enabling limiter.

### Cloud Long Decay & Guard 3 Probe (Offline Model, Tone 100%, `g ≤ 0.98000`)
| Setting | Per-line Feedback `g` | Peak | NaN | Wideband Est. RT60 |
|---:|---|---:|---:|---:|
| 12 s | `0.89306 .. 0.91918` | 0.0012 | 0 | **10.69 s** |
| 20 s | `0.93439 .. 0.95069` | 0.0013 | 0 | **17.66 s** |
| 35 s | `0.96196 .. 0.97152` | 0.0013 | 0 | **28.08 s** |
| 50 s | `0.97322 .. 0.97998` | 0.0013 | 0 | **31.22 s** |

*(At Tone 100%, minimum damping `0.15` still applies gentle one-pole LP loss per round-trip, keeping wideband RT60 shorter than the 50 s nominal setting while low frequencies sustain near 50 s. Zero NaN/Inf, Guard 3 strictly satisfied without exception.)*

### Unit Impulse Reference (2.5 s setting, clamped to machine max)
Build times, early energy, T-20dB, and spectral centroid shifts match distinct machine structures:
- `Room` (`6.9 ms` build, `0.71 s` T-20dB, `fbMax 0.9589`), `Hall` (`75.5 ms`, `0.69 s`, `0.9067`), `Plate` (`133.7 ms`, `1.12 s`, `0.9214`), `Spring` (`30.6 ms`, `51.4%` early, strong darken `7272→414 Hz`), `Swell` (`78.5 ms`, `0.3%` early), `Bloom` (`289.7 ms`, `0.0%` early), `Cloud` (`204.8 ms`, `0.0%` early), `Chorale` (`15.0 ms`, dark `6457→578 Hz`), `Shimmer` (`81.4 ms`, bright `9123→4029 Hz`), `Magneto` (`fbMax 0.4600`), `Nonlinear` (`28.8 ms`, `0.18 s`), `Reflections` (`fbMax 0.0000`, `0.14 s`).

---

## 7. Exact Protocol & Parameter Reference

### Packed Parameter 12 (`index 11`, `STATE`) — Blocker 1 + Detail 2
| Value | Reverb | Freeze | Infinite | Status |
|---:|---|---|---|---|
| `0` | OFF | OFF | OFF | Valid |
| `1` | ON | OFF | OFF | Valid (default) |
| `2` | OFF | ON | OFF | Valid |
| `3` | ON | ON | OFF | Valid |
| `4` | OFF | OFF | ON | Valid |
| `5` | ON | OFF | ON | Valid |
| `6`, `7` | — | ON | ON | **Forbidden** (mutually exclusive; preset load rejects whole, live normalizes to Freeze winning) |

### SysEx Protocol (`shared/widesky_sysex.h`)
- Opening mark: `F0 7D 57 53` (`"WS"`, avoids platform-reserved `F0 7D 4E 43`)
- Layout: `[F0, 7D, 57, 53, ver(01), cmd, seq, len_hi, len_lo, 8-in-7 payload..., xor_chk(&7F), F7]`
- Commands: `0x01 READ_ALL`, `0x02 READ_ONE`, `0x03 WRITE_ONE`, `0x04 WRITE_ALL`, `0x05 RENAME`, `0x06 DELETE`, `0x07 REORDER`, `0x08 READ_LIVE`, `0x09 WRITE_LIVE`, `0x0A LIVE_PARAM`, `0x0B LOAD_PRESET`, `0x0C COPY_PRESET`, `0x0D GET_INFO`, `0x0E SET_MIDI_CH`, `0x0F SET_STATE`
- Replies: `0x40 ACK`, `0x41 PRESET_DATA`, `0x42 LIVE_DATA`, `0x43 INFO_DATA`
- Errors (`ACK[1]`): `0x00 OK`, `0x01 BAD_FRAME`, `0x02 BAD_CHECKSUM`, `0x03 BAD_CMD`, `0x04 BAD_SLOT`, `0x05 BAD_CHUNK`, `0x06 BAD_NAME`, `0x07 BAD_VALUE`, `0x08 STORAGE`, `0x09 MODULE`, `0x0A BUSY`, `0x0B BAD_MIDI_CH`
- Measured frame sizes: `preset_c0 = 195 B`, `preset_c1 = 162 B`, `live_c0 = 175 B`, `live_c1 = 160 B`, `live_param = 17 B` (all `< 256 B`)
- Timeout: **2,000 ms**, **no automatic retry**

### MIDI CC21 (Decay) & CC22 (Pre-delay) Curves (Blocker 6 Q5)
- **CC22 Pre-delay:** `1500 * (cc / 127)^2` — `cc0 = 0.00 ms (+0.09)`, `cc64 = 380.93 ms (+11.81)`, `cc127 = 1500.00 ms (+23.53)`
- **CC21 Decay:** `min * (max / min)^(cc / 127)`:
  - Room `200.0 (+4.8) | 905.0 (+21.1) | 4000.0 (+93.3)`
  - Hall/Swell/Bloom/Chorale/Shimmer `500.0 (+12.7) | 2480.3 (+61.3) | 12000.0 (+296.6)`
  - Plate `500.0 (+11.9) | 2262.6 (+52.7) | 10000.0 (+233.1)`
  - Spring `800.0 (+16.1) | 2856.7 (+56.3) | 10000.0 (+196.9)`
  - Cloud `1000.0 (+31.3) | 7180.8 (+217.8) | 50000.0 (+1516.7)`
  - Magneto `200.0 (+3.2) | 552.1 (+8.7) | 1500.0 (+23.6)`
  - Nonlinear `50.0 (+1.5) | 320.9 (+9.2) | 2000.0 (+57.3)`
  - Reflections `133.0 (+1.2) | 231.7 (+2.0) | 400.0 (+3.5)`

---

## 8. Deviations & Superseding Deltas from `docs/DESIGN.md`

1. **Packed Parameter 12 (Blocker 1 exception):** `Reverb on/off`, `Freeze`, and `Infinite` share param 11 (`0..5`), overriding "no packing".
2. **12 Internal Presets (Detail 1):** Supersedes `50` presets in `DESIGN.md` §6.1, §9.12–13, §11.25. All 12 factory presets fill slots 1–12 (0 empty). Every preset stores all 67 exact values (7 core + 60 remembered).
3. **MIDI PC `0–11` / `12–127` ignored (Detail 1):** Supersedes `0–49` / `50–127`.
4. **Freeze & Infinite mutually exclusive (Detail 2):** Activating one releases the other; states `6`/`7` forbidden.
5. **Cloud max cap `50.0 s` (Blocker 3):** Added explicit numeric upper bound `50000 ms` with 8-line FDN sized so `g ≤ 0.97998` (Guard 3 preserved).
6. **MIDI channel follows global `RESONA_SETTING_MIDI_CHANNEL` (Blocker 6 Q9):** No separate stored channel; editor shows true global setting (`Omni (0)` or `1–16`) and warns before writing.
7. **Decay knob steps `< 1 s` (Blocker 6 Q6):** `10 / 50 / 100 ms` below 1 s, `100 / 500 / 1000 ms` at/above 1 s (smooth down-cross at `1000 ms`).
8. **Calibrated wet trims:** Adjusted from starting §11.4 trims to match 0.5 s note-burst RMS within **0.28 dB**; hardware ear calibration pending.
9. **Local HTTP server included (`editor/serve.py`):** Required because Chrome blocks direct Web Bluetooth on `file://`. USB Web MIDI works without a server.
10. **`docs/DESIGN.md` itself left untouched** as the historical baseline document.

---

## 9. Next Step (Separate Go-Ahead Required)

Nothing has been installed on hardware, committed, or pushed. To proceed to hardware testing on the second Resona pedal, confirm:
1. Exact **target preset slot number** (1–50) for Route A install of `com-cosmo-widesky-reverb.rpk`.
2. Separate **install go-ahead** for module + Box App.

## Update 2026-12-23 22:54 SGT

- Items 2, 3, 4, 5, 6, 7, 9, 10, 12 fix build commit: `68d87199a1602597a764ec38489150f626945e4d` on public GitHub repo main, no new branch, no merge for that commit.
- Installed module slot 50: asset id 98, CRC32 434789972, 23,312 bytes, running true, parameter count 12.
- Installed Box App verified running: WideSky 0.1.0 on firmware 1.05; chain audio 60.5% of 80% budget.
- Hardware fixed: popping noise gone; knob stutter gone for USB.
- Hardware not fixed: Bluetooth disconnect and knob stutter, wet volume about 50% of full dry at 100% wet, remaining input lag, type switch abrupt cutoff, Swell and Bloom sawtooth peak drop, limiter no Hit and no on/off difference at 50%, Reverb off and Infinite off fades abrupt, editor log not staying at bottom.
- Full logged items, analysis, editor changes, and next build list items 1 to 18 are recorded in `docs/DESIGN.md` under "Logged items and analysis update 2026-12-23 22:54 SGT".
