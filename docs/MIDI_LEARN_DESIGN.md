# WideSky MIDI learn design

## Mapping model

- Machine controls map by **control position**, not function (Decision 1). the user rejected functional groups (24 Dec 2026) and decided by example: map a CC pool by control position up to the largest control count among types — a type with 7 controls uses pool CC1–7, a type with 5 uses the first 5 pool CCs. All current WideSky types have 5 controls, so the pool is Control 1–5; a future larger type expands the pool and existing mappings are preserved.
- Targets (Decision 3, option C): Reverb on/off, Machine, Decay, Pre-delay, Mix, Tone, Modulation, Freeze, Infinite, Limiter on/off/Ceiling/Knee, Preset Program Change, and the shared Control 1–5 pool.
- Store CC number only (Decision 4, B): the existing WideSky global MIDI channel selection decides the accepted channel; no per-mapping channel.
- Duplicate learned CC is shared (Decision 5, B): both controls keep the same CC and move together.
- Fixed CC20–32 are removed if this is built (Decision 6, C): only learned CC mappings control WideSky.
- Switch behaviour per control (Decision 7, C): Reverb/Freeze/Infinite/Limiter each set to follow CC value (64–127 on, 0–63 off) or toggle on press, settable in the editor and on the Resona MIDI learn page.
- Clear one mapping and reset all, in editor and Resona page, with confirmation before reset all (Decision 8, A).
- Absolute and relative encoder CC both supported (Decision 9), with the relative type set per learned knob in editor and Resona page (Decision 10, A): Absolute / Relative 65-63 binary offset / Relative 1-127 two's complement, like Lowtide.
- Mappings are global across presets and included in editor backup/restore (Decision 15, A).
- Learn waits until capture, no timeout; cancel by the same learn control again or a cancel control (Decision 14, A).

## Preset controls

- A knob can scroll through all presets; a button can scroll presets with each press; a button can map to one specific preset and switch to it when pressed (added 24 Dec 2026). Preset knob scroll wraps at the ends, matching Preset Next and Previous. Direct preset button maximum is 12, matching the 12 presets shown in the UI.
- Preset Next and Preset Previous targets: press moves one, wraps at the ends; mapping only one of them is allowed (Decision 12, A).
- Direct preset button mapping can be added multiple times; each chooses one preset and learns one button CC or Program Change (Decision 13, A).
- Preset Program Change: learn one PC number per WideSky preset, learned preset by preset (Decision 11, B). Direct preset buttons, preset knob and Next/Previous remain separate.

## Capture routes

- Both routes (Decision 2, C): direct controller→Resona capture in the Box App, and phone web-editor middleman capture/forwarding. The direct route's learn trigger also comes from the web editor — the user: easier to use the web editor than Resona itself because of limited navigation controls. The editor trigger route must avoid the same USB/Bluetooth conflict (editor USB + controller Bluetooth, editor Bluetooth + controller USB, or middleman).
- The Box App also gets a MIDI learn page on the Resona screen, in addition to the web editor trigger/middleman.
- NexFoot routes: direct USB-A HOST → Resona USB-C device, Box App captures CC; NexFoot can also Bluetooth direct to Resona — its firmware/SDK has BLE MIDI central TRANS-SEARCH scan/connect matching the standard BLE MIDI UUID (corrected 24 Dec 2026; the earlier peripheral-only note is superseded). End-to-end hardware proof is still pending, and the Resona ~29 s Bluetooth disconnect known issue may affect it. TRS MIDI OUT has no Resona input. NexFoot on Resona USB means editor USB cannot run at the same time, so a pedal-start learn route is needed when the editor cannot share the route.
- Simultaneous connections: no documented Resona multi-central BLE MIDI; phone Bluetooth MIDI editor + NexFoot Bluetooth MIDI is expected to allow one central only, hardware proof pending. Working combinations: phone/computer USB editor + NexFoot Bluetooth; phone Bluetooth editor + NexFoot USB-A HOST; phone Bluetooth audio + NexFoot Bluetooth MIDI may coexist (Bluetooth audio+MIDI simultaneous is documented).
- Phone middleman: NexFoot and Resona both connect to the phone; the web editor captures the learn CC and forwards live CC/PC NexFoot→Resona. The phone is BLE central to both, avoiding the Resona multi-central limit. Costs: editor page must stay open and connected, extra latency, Resona ~29 s Bluetooth disconnect risk, Chrome permissions/foreground behaviour unproven on hardware.

## Resona page navigation

Navigation was Decision 16, chosen 24 Dec 2026. The page's layout and scope beyond navigation were not decided.

- CUSTOMIZE press opens the MIDI learn window; CUSTOMIZE scroll selects the target; CUSTOMIZE press selects the target and starts learn; long press exits/cancels. In this mode the long press is swallowed and must not trigger Freeze or Infinite.
- SELECTOR scroll remains global control/page navigation and the exit route; the MIDI learn page must not use or swallow SELECTOR scroll for its mapping list, or the user gets trapped. Exit/back stays available at all times, including while learn is waiting.

- Type, clear one, reset all and direct preset choice are rows at the end of the same CUSTOMIZE-scroll target list.
