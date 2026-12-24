# WideSky next-build scope

Prepared 24 December 2026. No build, commit, push, package, install or merge is authorised by this document.

## Current built state

- Public GitHub repository: `Cosmo-K-444/wide-sky-resona`.
- WideSky v3 pedal build installed 24 December 2026 on a Resona Box running firmware 1.06.
- Editor main `802881b`: compact one-screen mobile layout and dynamic knob name/value display.
- v3 hardware proof is still pending for input lag, type-switch click, limiter and Hit meter, dynamic fade timing, Freeze dry signal, tooltips, stepped-knob wheel sensitivity, editor buttons and phone touch knobs.
- Bluetooth MIDI disconnect after about 29 seconds is a known Resona platform issue on firmware 1.06. It is not treated as a WideSky-only fault.

## Item 1: MIDI learn

### Mapping model

- Machine controls map by control position, not by function.
- Current types have five controls each, so the shared pool is Control 1 to Control 5.
- A future type with more controls expands the pool. A type with fewer controls uses the first pool mappings.
- Learn targets:
  - Reverb on/off
  - Machine
  - Decay
  - Pre-delay
  - Mix
  - Tone
  - Modulation
  - Freeze
  - Infinite
  - Limiter on/off
  - Limiter Ceiling
  - Limiter Knee
  - Preset Program Change, learned per preset
  - Preset knob scroll
  - Preset Next
  - Preset Previous
  - Direct preset buttons, added multiple times
  - Shared Control 1 to Control 5 pool
- Store CC number only.
- Existing global MIDI channel selection decides the accepted channel.
- Duplicate learned CC is shared. Both controls keep the same CC and move together.
- Fixed CC20 to CC32 is removed. Only learned mappings control WideSky.
- Mappings are global across presets.
- Mappings are included in editor backup and restore.
- Learn waits until capture or cancel. No timeout.

### Switch and knob behaviour

- Reverb, Freeze, Infinite and Limiter behaviour is chosen per control:
  - Follow CC value: 64 to 127 on, 0 to 63 off.
  - Toggle on press, release ignored.
- Knob type is chosen per learned knob:
  - Absolute CC 0 to 127 across the full control range.
  - Relative 65-63 binary offset.
  - Relative 1-127 two's complement.
- Switch and knob type settings are available in the editor and Resona MIDI learn window.

### Preset controls

- Preset knob scrolls through all 12 UI presets and wraps at the ends, matching Preset Next and Previous.
- Preset Next and Preset Previous move one preset per press and wrap at the ends.
- Mapping only Preset Next or only Preset Previous is allowed.
- Direct preset button mapping can be added multiple times.
- Each direct preset mapping chooses one preset and learns one button CC or Program Change.
- Preset Program Change learns one Program Change number per WideSky preset, preset by preset.

### Capture routes

- Direct controller to Resona capture in the Box App, by USB or Bluetooth.
- Phone web editor middleman capture and live forwarding, with controller and Resona both connected to the phone.
- Web editor can trigger learn for the direct route.
- Editor trigger route avoids the same USB or Bluetooth conflict:
  - Editor USB with controller Bluetooth.
  - Editor Bluetooth with controller USB.
  - Phone middleman when both devices connect to the phone.
- NexFoot direct routes included:
  - NexFoot USB-A HOST to Resona USB-C.
  - NexFoot Bluetooth direct to Resona.
- NexFoot Bluetooth direct end-to-end hardware proof is still pending.
- Resona Bluetooth disconnect after about 29 seconds may affect Bluetooth routes.

### Editor MIDI learn

- Editor shows every learn target and its learned CC or Program Change.
- Editor starts and cancels learn.
- Editor clears one mapping.
- Editor resets all mappings with confirmation.
- Editor sets switch behaviour and knob type per control.
- Editor adds direct preset button mappings and chooses the preset for each mapping.
- Editor middleman forwards live CC and Program Change from controller to Resona.
- Editor backup and restore include mappings.

### Resona MIDI learn window

- CUSTOMIZE press opens the MIDI learn window.
- CUSTOMIZE scroll selects the target.
- CUSTOMIZE press selects the target and starts learn.
- Long press exits the window or cancels learn waiting.
- Long press in MIDI learn mode is swallowed. It must not trigger Freeze or Infinite.
- SELECTOR scroll remains control and page navigation.
- SELECTOR scroll is not swallowed by the MIDI learn window.
- Type, clear one, reset all and direct preset choice are rows at the end of the same CUSTOMIZE-scroll target list.
- Reset all needs confirmation.

### Storage and preservation

- Storage update preserves stored presets, live unsaved settings and limiter settings.
- Earlier feasibility check found 340 bytes spare in WideSky storage.
- Final mapping storage size must be checked against the full target list, per-preset Program Change mappings and direct preset button mappings before build scope is treated as build-ready.
- Maximum direct preset button mappings: 12, matching the 12 presets shown in the UI.

## Item 2: Resona screen text

- Make WideSky text on the Resona screen bigger.
- Text fits almost the full screen width.
- Font style: elegant italic serif.
- Mockup was shown and option A was chosen.
- No build is authorised yet.

## Item 3: Editor auto Read All

- After connection and same-device guard verification, editor reads all WideSky state automatically.
- Read All button is removed.
- Auto Read All never runs before guard verification passes.
- Status and log show connecting, verified, reading, ready and failure in plain lines.

## Item 4: Editor knob drag stutter

- Local drag value stays authoritative while pointer is down.
- Readback does not overwrite the knob during drag.
- Internal drag value stays smooth and continuous.
- Display rounding does not step the internal value.
- Sends are throttled with latest value only.
- Final value is committed on pointer up.

## Items kept logged, not in this build scope

- Future chain Box App that loads WideSky and other Sound Modules in a chain.
  - Module list, chain order, storage, editor, MIDI and naming are undecided.
- Ringing feedback filter investigation.
  - Analysis only.
  - No design chosen.
  - No filter added until hardware proof names a specific ringing machine and frequency.

## Open decisions before build

1. Whether v3 hardware proof adds fault fixes to this same consolidated build.
2. Build order and builder choice.
3. Exact go-ahead for build, then separate go-ahead for commit and push, then separate go-ahead for install.

## Build rules

- All WideSky work and prompts point to public GitHub `Cosmo-K-444/wide-sky-resona` only.
- No new branch without single approval in one single decision point.
- Builder prompt is handed over as a text file outside the repo.
- No silent guards, limits, curves, levels, options or guesses.
- Install preserves stored preset values and live unsaved settings.
- Report real, model and placeholder status in plain terms.
