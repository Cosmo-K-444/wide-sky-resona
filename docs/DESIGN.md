# WideSky — BigSky-Style Reverb for Resona Box — Design Document

Product name: WideSky. Repository name: wide-sky-resona. Private repository. Personal use only, no distribution.

Status: v0.1.0 built and host-verified (no hardware install, commit, or push yet). See Section 12 and docs/BUILD_REPORT_0.1.0.md.

## 1. Purpose

1. Design an original multi-machine reverb for the LIVTRA Resona Box, inspired by the musical ideas of a large studio reverb pedal with many named machines.
2. The design is built from published material and known public reverb methods only.
3. No decompiled code is used. No proprietary constants are copied. No third-party branding is used as product naming.
4. The result is a BigSky-style reverb in musical intent, not a copy of proprietary algorithms.

## 2. Honest limits

1. The Resona Box is mono at 48 kilohertz. Stereo width, stereo early reflections, and stereo modulation of the original hardware cannot be reproduced exactly.
2. The module parameter limit is twelve. Every control must fit inside twelve module parameters, with folding used only where a folded meaning is stated plainly.
3. The screen is 320 by 172 pixels, with two knobs named SELECTOR and CUSTOMIZE. Control layout must be readable at that size.
4. Processor budget is planned at 80 percent of the available audio budget. Any machine that cannot fit must be simplified openly, never silently degraded.
5. Memory must be calculated per machine before build. A larger memory request needs explicit approval, with preset-switching consequences stated.
6. Approximation labels stay honest. A dispersive spring approximation is labelled an approximation. A reduced mono plate tank is labelled reduced and mono.

## 3. Platform facts used

1. Audio runs at 48 kilohertz, mono, floating point.
2. A Sound Module exposes at most twelve parameters.
3. A Box App controls the screen and the two knobs, and can drive the Box preset chain.
4. There are 50 preset slots. A slot can hold a factory chain or one module package.
5. Preset names, used state, load, and save with name are available to the App.
6. Modules never receive raw MIDI. Apps receive raw MIDI, so fixed MIDI control mapping lives in the App.
7. Creator Lab preview is a static render. The Box screen itself, or a photo of it, is exact screen evidence.

## 4. Machine list

Machine structure examples, each with a different structure. All twelve machines listed after examples are in scope. One shared structure with different numbers is not acceptable, because that failure mode was already heard and rejected in earlier reverb work.

1. Room.
   - Early reflections packed inside about 30 milliseconds.
   - Short pre-delay, about 10 milliseconds.
   - Small diffuse wash.
   - Darker damping, short tail range.
2. Hall.
   - Early reflections spread to about 85 milliseconds.
   - Longer pre-delay, about 30 milliseconds.
   - Full-size diffuse wash.
   - Warm damping, longer tail range.
3. Plate.
   - Reduced mono plate tank in the Dattorro family: input diffusion, two cross-fed modulated loops, bright damping.
   - No room early reflections.
   - Dense, bright, immediate build.
4. Spring.
   - Dispersive allpass approximation with band-limited input and feedback delay.
   - Drip control for the chirp character.
   - Labelled an approximation, not a physical spring tank.
5. Cloud.
   - Input diffusion, large wash, dark damping.
   - Slow swell over about 0.8 seconds.
   - Gentle slow modulation.
   - Long tail range.
6. Shimmer.
   - Diffusion and wash with pitch-shifted feedback.
   - Pitch steps are musical: minus 12, minus 7, minus 5, 0, plus 5, plus 7, plus 12 semitones.
   - Default pitch is plus 12 semitones.
   - Pitch change uses short click smoothing, stated in milliseconds in the build report.

All twelve machine families are in scope from the start, in one consolidated build: Room, Hall, Plate, Spring, Swell, Bloom, Cloud, Chorale, Shimmer, Magneto, Nonlinear, and Reflections. Each machine needs its own structure, memory calculation, matched loudness work, and hardware ear test. Machine order is the owner's decision.

## 5. Controls

Core controls, following the published large-pedal idea in plain words:

1. Machine select.
2. Decay time, in milliseconds, with a stated range per machine.
3. Pre-delay, in milliseconds.
4. Mix, wet level against dry.
5. Tone, bright to dark damping control.
6. Modulation amount.
7. Five fixed machine controls per type, shown together on one page. No assignment. Meaning follows the selected machine and is labelled on screen. Full table with range, default, and explanation per control is in Machine controls section.
8. Reverb on and off toggle, remembered in presets.
9. Freeze and infinite sustain are both included. CUSTOMIZE long-press toggles freeze. SELECTOR long-press toggles infinite sustain. Toggling the same gesture again releases, so a held tail can never trap the unit.

Control rules:

1. Every default value is stated in approved numbers and machine controls table. No voicing number is chosen silently.
2. Matched loudness across machines is a design goal, measured in the model with the same test note and stated tail, then judged by ear on hardware.
3. Dimmed controls keep their values. Switching machine never resets a kept value silently, except pre-delay loads factory value by explicit decision stated in approved numbers.
4. Knob accelerator included with exact approved step sizes in approved numbers. Choice controls remain one click one step.
5. MIDI mapping is fixed, appended in order, and existing control numbers never shift meaning.

## 6. Presets and live settings

1. Presets are internal presets inside WideSky, twelve in total, no overwrite warning, save overwrites directly by explicit decision. One copy always loaded, switching writes new knob values into the running copy.
2. Rename happens on the save screen. Maximum name length is 16 characters. Allowed characters are alphabets, numbers, space, hyphen, underscore, and plus.
4. Stored slot values are preserved exactly across installs. Live unsaved settings survive boot and install. Boot readback never overwrites live settings with stored values.
5. Explicit preset load makes the preset the truth. Partial load failure keeps current live settings and reports plainly.
6. Identity mismatch warns only. It never blocks playing.

## 7. Safety behaviour

1. No guard may silence the whole unit during live performance.
2. No fail-closed behaviour. If a preset cannot load, the current preset keeps working.
3. Every guard, limit, curve, level, and default needs specific approval before build. Approval of a build list is not approval of each guard inside it.
4. Bad values are clamped and shown truthfully on screen. Dry signal is never zeroed by bad-value handling.
5. Machine switching while ringing must not produce silence, clicks beyond stated smoothing, or unbounded feedback.

## 8. Reference material

1. Published manuals and machine descriptions for control ranges and documented behaviours such as freeze, infinite sustain, spillover, and pre-delay.
2. Known public methods: Schroeder and Freeverb structures, Dattorro plate tanks, early reflection geometry, diffusion networks, modulated allpass chains, pitch-shifted feedback, and dispersive spring approximations.
3. Lawfully obtained impulse responses and recordings may be studied as reference for decay shape and tone, after licence terms are checked. An impulse response is a recorded snapshot, not an algorithm.
4. Community check already done: the Livtra Tone Library contained no Strymon pedal tone or recording at the time of search. TONE3000 contained BigSky impulse responses, including a 100 percent wet pack over twelve decay times.
5. Capture measurement done for personal use, no distribution. Pack: 204 impulse responses, stereo 48 kilohertz 24-bit, all twelve machines, decay settings from 1 second upward, longer ambient captures to 12 seconds. Files stay personal and are never shipped in any repository.
6. Measured at 2.5 second decay setting, mono sum. Overall level is normalised across machines, root mean square about minus 53.6 decibels for every machine, so matched loudness is a design target, not an accident.
7. Build time to peak envelope at 2.5 second setting: Room 10 milliseconds, Reflections 10 milliseconds, Plate 20 milliseconds, Spring 50 milliseconds, Magneto 70 milliseconds, Hall 100 milliseconds, Shimmer 110 milliseconds, Chorale 120 milliseconds, Nonlinear 150 milliseconds, Swell 390 milliseconds, Bloom 450 milliseconds, Cloud 530 milliseconds. Slow build is the defining trait of Swell, Bloom, and Cloud.
8. Early energy inside 50 milliseconds at 2.5 second setting: Reflections 73.5 percent, Room 43.1 percent, Plate 21.7 percent, Spring 16.7 percent, Magneto 11.0 percent, Hall 2.1 percent, Chorale 2.1 percent, Shimmer 0.8 percent, Nonlinear 0.2 percent, Swell, Bloom, and Cloud near zero. Early reflection weight separates Room and Reflections from ambient machines.
9. Energy decay to minus 20 decibels at 2.5 second setting: Reflections 0.14 seconds, Room 0.35 seconds, Nonlinear 0.51 seconds, Plate 0.79 seconds, Spring 0.81 seconds, Magneto 0.88 seconds, Hall 1.18 seconds, Chorale 1.51 seconds, Swell 1.74 seconds, Shimmer 1.74 seconds, Bloom 1.76 seconds, Cloud 2.18 seconds. Cloud holds energy longest at the same decay setting.
10. Tone brightness, spectral centre early then late at 2.5 second setting: Shimmer about 8017 then 6566 hertz, brightest. Plate about 7888 then 5915 hertz. Chorale about 3680 then 2417 hertz, darkest. Magneto and Spring darken most through the tail. Room stays near 5076 then 5058 hertz, almost no darkening.
11. Measured at 12 second setting for ambient machines: energy decay to minus 60 decibels lands near 9.4 to 10.2 seconds, shorter than the file length and shorter than the setting name. Build time grows with decay setting: Cloud peak envelope 530 milliseconds at 2.5 second setting, 590 milliseconds at 12 second setting. Bloom 450 then 690 milliseconds. Swell 390 then 530 milliseconds.
12. Design targets from measurement: matched loudness across machines, per-machine build time, per-machine early energy weight, per-machine damping darkening, and decay curve shape following measured energy decay, never one shared structure with different numbers.

## 9. Open decisions

Each decision is explained one at a time, with buttons, before any build.

1. Where the reverb lives: decided. Separate Sound Module plus Box App. Design document first, no build yet.
2. Repository visibility: decided, then corrected by the owner. Private repository, wide-sky-resona. Personal use only, no distribution. Capture study for personal use is inside the checked T3K licence words: download and use in software is allowed, upload and distribution are not used.
3. Freeze and infinite sustain: decided. Both included. CUSTOMIZE long-press toggles freeze. SELECTOR long-press toggles infinite sustain. Toggling the same gesture again releases.
4. Machine scope and order: decided. All twelve machine families in scope from the start, one consolidated build. Order follows the published pedal order: Room, Hall, Plate, Spring, Swell, Bloom, Cloud, Chorale, Shimmer, Magneto, Nonlinear, Reflections.
5. Decay display and ranges: decided. Match the published pedal display style: milliseconds below one second, seconds above, RT60 value, range per machine. Published ranges: Room 200 milliseconds to beyond 20 seconds; Hall, Plate, Swell, Bloom, Chorale, Shimmer 500 milliseconds to beyond 20 seconds; Spring 800 milliseconds to 10 seconds; Cloud 1 second to beyond 50 seconds; Magneto 200 milliseconds to 1.50 seconds; Nonlinear 50 milliseconds to 2 seconds; Reflections 133 to 400 milliseconds. Any hardware cap below a published maximum is stated plainly in the build report. Defaults per machine are stated in approved numbers.
6. Mix law: decided. Match the published pedal mix law: 100 percent dry at minimum to 100 percent wet at maximum, equal mix at the 3 o'clock position. Matched loudness across machines at the same mix and decay, measured in the model and judged by ear on hardware. Exact wet level numbers per machine are stated in approved numbers.
7. Tone control: decided. Match the published pedal tone control: high end only, balanced at the 12 o'clock position, darker and warmer below, brighter and crisper above. Damping follows tone. Exact damping numbers per machine are stated in approved numbers.
8. Modulation: decided. Match the published pedal control: one MOD control, off at minimum, light and natural at lower settings, stronger above. Modulation rate follows each machine. Exact rate and depth numbers per machine are stated in approved numbers.
9. Machine-specific controls: decided. Five fixed machine controls per type on one page, no assignment. Meaning follows selected machine and is labelled on screen. Exact meanings, ranges, defaults, and explanations are in Machine controls table.
10. Knob acceleration: decided. Included, because long decay ranges need it. Exact step sizes and tier thresholds are stated in approved numbers. Hardware feel is judged by hand after install.
11. Presets: decided, then superseded by decision 12. Rename editor included, maximum 16 characters, alphabets, numbers, space, hyphen, underscore, and plus, no overwrite warning by explicit decision. Factory presets: one per machine, twelve in total, exact revised values recorded in approved numbers.
12. Preset route and memory: decided. Internal presets inside WideSky. One copy always loaded. Switching writes new knob values into the running copy, with no second copy and no memory peak. Stated costs, accepted by the owner: internal presets live in App storage of about 4 kilobytes, which caps preset count; survival across Box App change is unproven; no proven backup route exists for App-internal storage; factory restore clears App storage. Internal preset count is twelve by explicit Detail 1 decision 23 Dec 2026, superseding fifty. Every preset stores all sixty remembered per-machine values plus current values exactly, no rounding.
13. Internal preset count: superseded by Detail 1 decision 23 Dec 2026 (item 49 below). Twelve internal presets, MIDI program change 0 to 11 (12 to 127 ignored with plain message).
14. Companion web editor: decided, added to combined scope of next build. A web editor mainly for changing settings on a large screen: live settings and preset values, plus list, rename, reorder, copy, delete, back up, and restore internal presets. Transport: MIDI system-exclusive messages over USB and Bluetooth between web editor and Box App, following the proven community pattern of internal named presets edited from a computer. Backup behaviour is approved, hardware proof with WideSky itself is reported plainly in build report. Web editor source lives inside the private wide-sky-resona repository, one version number, protocol kept in step. Web editor runs separately in a computer browser, never from the Box App. USB Web MIDI needs no server; direct Web Bluetooth requires `http://localhost` (tiny `editor/serve.py` included) or HTTPS.

## 10. Build gate

1. No build starts without a literal go ahead for an exact scope.
2. Building is not installing. Installing needs its own go ahead, with stored values and live settings preserved.
3. Scope and order are the owner's decisions only. Nothing listed is labelled optional or deferred by anyone else.
4. Real, model, and placeholder status are reported separately, in full plain terms, after any build.

## 11. Approved numbers

1. Decay defaults and caps approved by the owner, with one correction. Room default 1.2 seconds, range 200 milliseconds to 4 seconds. Hall default 2.5 seconds, range 500 milliseconds to 12 seconds. Plate default 2.0 seconds, range 500 milliseconds to 10 seconds. Spring default 1.8 seconds, range 800 milliseconds to 10 seconds. Swell default 4.0 seconds, range 500 milliseconds to 12 seconds. Bloom default 5.0 seconds, range 500 milliseconds to 12 seconds. Cloud default 8.0 seconds, range 1 second upward. Chorale default 4.0 seconds, range 500 milliseconds to 12 seconds. Shimmer default 5.0 seconds, range 500 milliseconds to 12 seconds. Magneto default 600 milliseconds, range 200 milliseconds to 1.50 seconds. Nonlinear default 800 milliseconds, range 50 milliseconds to 2 seconds. Reflections default 250 milliseconds, range 133 to 400 milliseconds.
2. Cloud correction: Cloud decay must prove beyond 20 seconds toward 50 seconds on hardware. Cloud long decay is in scope, not dropped and not capped silently at 20 seconds. Memory and feedback stability proof for Cloud beyond 20 seconds is stated plainly in the build report. If hardware proof fails at a stated point, failure point and measured limit are reported plainly for owner decision, never silently shortened.
3. Switching machine keeps decay value, clamped to new machine range, shown truthfully on screen.
4. Wet levels and matched loudness approved. Mix law: 100 percent dry at minimum, 100 percent wet at maximum, equal mix at 3 o'clock position. Default mix 35 percent wet. Matched loudness target: every machine within plus or minus 1 decibel overall level at same mix and decay, measured in model, judged by ear on hardware. Starting wet trims: Room 1.00, Hall 1.00, Plate 0.95, Spring 1.00, Swell 1.05, Bloom 1.05, Cloud 1.10, Chorale 1.00, Shimmer 0.95, Magneto 1.00, Nonlinear 1.00, Reflections 0.90. Final trims after model measurement stated in build report with measured level per machine.
5. Damping numbers approved. Starting damping at balanced tone: Room 0.55, Hall 0.65, Plate 0.35, Spring 0.70, Swell 0.60, Bloom 0.65, Cloud 0.70, Chorale 0.75, Shimmer 0.40, Magneto 0.75, Nonlinear 0.65, Reflections 0.45. Tone down raises damping toward 0.90 maximum. Tone up lowers damping toward 0.15 minimum. Damping change smoothed over 20 milliseconds.
6. Modulation rates and depths approved. Rate hertz and maximum depth milliseconds at MOD maximum: Room 0.8 and 0.4, Hall 0.6 and 0.8, Plate 0.5 and 0.6, Spring 1.2 and 0.3, Swell 0.4 and 1.0, Bloom 0.35 and 1.2, Cloud 0.25 and 1.5, Chorale 0.45 and 1.0, Shimmer 0.5 and 0.8, Magneto 0.7 and 0.5, Nonlinear 0.9 and 0.4, Reflections fixed with MOD dimmed and value kept. Default MOD 30 percent. Depth scales in straight line from zero. Rate follows machine only. Phase keeps running across machine switch.
7. Machine controls expanded by decision: five machine controls per type, all candidates included, shown together on one page. Total module parameters twelve of twelve, nothing spare. Packing several values into one number is forbidden except freeze, infinite, and reverb on/off states, explicitly approved 23 Dec 2026 after builder blocker report. Future extra control would force further packing, stated plainly before any such build.
8. Correction: five machine controls shown together on one page per type, no main and tune split. Screen page holds five machine controls with core controls on separate pages as designed.

## Machine controls, five per type, one page

| Type | Control | Range | Default | Short explanation |
|---|---|---|---|---|
| Room | Early level | 0-100 percent | 60 | Loudness of first wall reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 43.1 percent inside 50 milliseconds, build time 10 milliseconds. |
| Room | Room size | 0-100 percent | 50 | Spacing of reflections and wash, larger sounds like bigger room. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 43.1 percent inside 50 milliseconds, build time 10 milliseconds. |
| Room | Early spread | 15-60 milliseconds | 30 | Time window holding early reflections, packed sounds tight and spread sounds larger. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 43.1 percent inside 50 milliseconds, build time 10 milliseconds. |
| Room | Diffusion amount | 0-100 percent | 50 | Smearing of wash, low keeps separate echoes and high melts into smooth wash. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 43.1 percent inside 50 milliseconds, build time 10 milliseconds. |
| Room | Wall damping | 0-100 percent | 50 | Brightness of early reflections only, high sounds soft-walled and dark. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 43.1 percent inside 50 milliseconds, build time 10 milliseconds. |
| Hall | Early level | 0-100 percent | 40 | Loudness of first wall reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 100 milliseconds. |
| Hall | Hall size | 0-100 percent | 60 | Spacing of reflections and wash, larger sounds like bigger hall. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 100 milliseconds. |
| Hall | Early spread | 30-120 milliseconds | 85 | Time window holding early reflections, packed sounds tight and spread sounds larger. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 100 milliseconds. |
| Hall | Diffusion amount | 0-100 percent | 60 | Smearing of wash, low keeps separate echoes and high melts into smooth wash. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 100 milliseconds. |
| Hall | Wall damping | 0-100 percent | 50 | Brightness of early reflections only, high sounds soft-walled and dark. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 100 milliseconds. |
| Plate | Plate size | 0-100 percent | 50 | Spacing of tank delays, larger sounds like bigger plate. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 21.7 percent, build time 20 milliseconds, bright tail. |
| Plate | Diffusion amount | 0-100 percent | 70 | Smearing of wash, low keeps grain and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 21.7 percent, build time 20 milliseconds, bright tail. |
| Plate | Input bandwidth | 0-100 percent | 60 | Brightness entering plate tank, low sounds mellow and high sounds crisp. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 21.7 percent, build time 20 milliseconds, bright tail. |
| Plate | Tank damping | 0-100 percent | 50 | Darkness growth inside plate tank, high darkens tail faster. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 21.7 percent, build time 20 milliseconds, bright tail. |
| Plate | Modulation depth trim | 0-100 percent | 50 | Scales modulation depth, zero stills movement and high deepens shimmer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 21.7 percent, build time 20 milliseconds, bright tail. |
| Spring | Drip amount | 0-200 percent | 100 | Spring chirp strength on attack, high gives classic splash. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 16.7 percent, build time 50 milliseconds, tail darkens strongly. |
| Spring | Spring tension | 0-100 percent | 50 | Tightness of spring response, tight sounds brighter and quicker. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 16.7 percent, build time 50 milliseconds, tail darkens strongly. |
| Spring | Spring length | 0-100 percent | 50 | Delay spacing inside spring model, longer sounds looser and darker. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 16.7 percent, build time 50 milliseconds, tail darkens strongly. |
| Spring | Input drive | 0-100 percent | 50 | Level pushing spring model, high adds grit and splash. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 16.7 percent, build time 50 milliseconds, tail darkens strongly. |
| Spring | Flutter amount | 0-100 percent | 40 | Wobble inside spring tail, high sounds unstable and vintage. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 16.7 percent, build time 50 milliseconds, tail darkens strongly. |
| Swell | Swell time | 50-2000 milliseconds | 400 | Time for wet sound to rise after note, longer sounds slower and more ambient. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 390 milliseconds. |
| Swell | Swell sensitivity | 0-100 percent | 50 | How easily playing level triggers swell rise. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 390 milliseconds. |
| Swell | Attack shape | 0-100 percent | 50 | Curve of swell rise, gentle start or firm start. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 390 milliseconds. |
| Swell | Diffusion amount | 0-100 percent | 70 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 390 milliseconds. |
| Swell | Early level | 0-100 percent | 30 | Loudness of first reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 390 milliseconds. |
| Bloom | Bloom time | 100-3000 milliseconds | 600 | Time for wet sound to rise after note, longer sounds slower and more ambient. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 450 milliseconds. |
| Bloom | Diffusion amount | 0-100 percent | 80 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 450 milliseconds. |
| Bloom | Bloom level | 0-100 percent | 60 | Thickness of wash body. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 450 milliseconds. |
| Bloom | Early level | 0-100 percent | 20 | Loudness of first reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 450 milliseconds. |
| Bloom | Modulation trim | 0-100 percent | 50 | Scales modulation depth, zero stills movement and high deepens shimmer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 450 milliseconds. |
| Cloud | Swell time | 100-3000 milliseconds | 800 | Time for wet sound to rise after note, longer sounds slower and more ambient. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 530 milliseconds, energy held longest. |
| Cloud | Diffusion amount | 0-100 percent | 90 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 530 milliseconds, energy held longest. |
| Cloud | Cloud density | 0-100 percent | 70 | Thickness of wash body. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 530 milliseconds, energy held longest. |
| Cloud | Early level | 0-100 percent | 10 | Loudness of first reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 530 milliseconds, energy held longest. |
| Cloud | Modulation trim | 0-100 percent | 50 | Scales modulation depth, zero stills movement and high deepens shimmer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy near zero, build time 530 milliseconds, energy held longest. |
| Chorale | Vowel amount | 0-100 percent | 60 | Strength of vowel colouring in tail. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 120 milliseconds, darkest tail. |
| Chorale | Resonance | 0-100 percent | 50 | Sharpness of vowel peaks, high sounds more vocal and focused. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 120 milliseconds, darkest tail. |
| Chorale | Vowel shape | 0-100 percent | 50 | Which vowel colour dominates tail. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 120 milliseconds, darkest tail. |
| Chorale | Formant rate | 0-100 percent | 40 | Speed of vowel movement, slow drifts and fast warbles. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 120 milliseconds, darkest tail. |
| Chorale | Diffusion amount | 0-100 percent | 70 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 2.1 percent, build time 120 milliseconds, darkest tail. |
| Shimmer | Pitch step | -12, -7, -5, 0, +5, +7, +12 semitones | +12 | Musical interval of pitch shift. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.8 percent, build time 110 milliseconds, brightest tail. |
| Shimmer | Shimmer amount | 0-100 percent | 50 | Loudness of pitch-shifted layer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.8 percent, build time 110 milliseconds, brightest tail. |
| Shimmer | Pitch feedback | 0-100 percent | 50 | How much shifted layer recirculates and compounds. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.8 percent, build time 110 milliseconds, brightest tail. |
| Shimmer | Diffusion amount | 0-100 percent | 70 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.8 percent, build time 110 milliseconds, brightest tail. |
| Shimmer | Brightness trim | 0-100 percent | 50 | High frequency level of shimmer layer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.8 percent, build time 110 milliseconds, brightest tail. |
| Magneto | Head spacing | 0-100 percent | 50 | Time gap between echo heads. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 11.0 percent, build time 70 milliseconds, tail darkens strongly. |
| Magneto | Feedback amount | 0-100 percent | 50 | Repeats strength. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 11.0 percent, build time 70 milliseconds, tail darkens strongly. |
| Magneto | Head count | 2-4 | 3 | Number of echo heads. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 11.0 percent, build time 70 milliseconds, tail darkens strongly. |
| Magneto | Tape saturation | 0-100 percent | 40 | Soft grit on repeats. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 11.0 percent, build time 70 milliseconds, tail darkens strongly. |
| Magneto | Wow amount | 0-100 percent | 40 | Slow pitch wobble on repeats. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 11.0 percent, build time 70 milliseconds, tail darkens strongly. |
| Nonlinear | Shape | Gated, reverse, swell | Gated | Envelope kind shaping tail. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.2 percent, build time 150 milliseconds. |
| Nonlinear | Shape time | 50-2000 milliseconds | 400 | Length of envelope. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.2 percent, build time 150 milliseconds. |
| Nonlinear | Diffusion amount | 0-100 percent | 60 | Smearing of wash, low keeps separate echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.2 percent, build time 150 milliseconds. |
| Nonlinear | Early level | 0-100 percent | 40 | Loudness of first reflections, higher sounds closer. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.2 percent, build time 150 milliseconds. |
| Nonlinear | Gate threshold | 0-100 percent | 50 | Level where gated shape cuts tail. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 0.2 percent, build time 150 milliseconds. |
| Reflections | Reflection level | 0-100 percent | 80 | Loudness of discrete reflections. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 73.5 percent, build time 10 milliseconds. |
| Reflections | Wall distance | 0-100 percent | 50 | Delay before reflections arrive, farther sounds larger. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 73.5 percent, build time 10 milliseconds. |
| Reflections | Reflection spread | 0-100 percent | 50 | Time window holding reflections. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 73.5 percent, build time 10 milliseconds. |
| Reflections | Wall damping | 0-100 percent | 50 | Brightness of reflections, high sounds soft-walled and dark. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 73.5 percent, build time 10 milliseconds. |
| Reflections | Diffusion amount | 0-100 percent | 30 | Smearing of reflections, low keeps discrete echoes and high melts smooth. Low end keeps effect subtle. High end makes effect strong. Measured: early energy 73.5 percent, build time 10 milliseconds. |
9. Item 5 approved: machine controls table, sixty controls, five per type on one page, full explanations, stale information removed.
10. Knob accelerator approved: decay 100ms/500ms/1s, pre-delay 10/50/100ms, percent controls 1/5/10 percent, machine time controls 10/50/100ms, spread 1/5/10ms, choices one click one step. Medium at streak four or event three clicks, fast at streak ten or event six clicks, reset on reversal, knob change, pause over fifteen frames. Screen shows true clamped value.
12. Item 7 revised factory presets approved with published pedal anchors, superseding earlier factory values: Room decay 1.2s pre-delay 0 mix 30; Hall decay 3.5s pre-delay 30ms mix 35 modulation 50; Plate decay 2.0s pre-delay 20ms mix 35 tone 60; Spring decay 1.8s pre-delay 10ms mix 30 drip 100; Swell decay 4.0s pre-delay 50ms mix 40 swell time 300ms; Bloom decay 5.0s pre-delay 50ms mix 40 bloom time 600ms; Cloud decay 12.0s pre-delay 750ms mix 45 modulation 58 swell time 800ms; Chorale decay 4.0s pre-delay 40ms mix 40 vowel 60; Shimmer decay 5.0s pre-delay 40ms mix 40 pitch +12 amount 50; Magneto decay 600ms pre-delay 20ms mix 35 heads 3 feedback 50; Nonlinear decay 800ms pre-delay 10ms mix 35 shape gated shape time 400ms; Reflections decay 250ms pre-delay 0 mix 25 reflection level 80. Tone balanced 50 and modulation 30 unless stated, machine controls table defaults unless stated.
13. Long-press reset removed by explicit decision. Freeze CUSTOMIZE long-press, infinite SELECTOR long-press, same gesture releases. Reset through preset load or manual knob turn.
14. Guard 1 approved with condition: limiter ceiling 95 percent, knee 70 percent, dry never zeroed, limiter hit shown, limiter disabled for first run. First run means first hardware test build, limiter code present but off, clipping behaviour observed and reported plainly before any enable decision.
15. Guard 2 approved: wet signal bound plus or minus 2, soft shape, dry untouched, no whole-unit silence, bound hit count reported.
16. Guard 3 approved: feedback gain clamp 0 to 0.98 normal, freeze and infinite feedback 1.0 stated exceptions, wet bound active during held states, smooth release.
17. Guard 4 approved: preset load failure keeps current preset playing, invalid preset rejected whole, plain message shown, empty slot and MIDI program change same rule.
18. Guard 5 approved: invalid control values clamped to nearest range end, true clamped value shown, choice controls clamp to end choice, no sample zeroing anywhere.
19. Guard 6 approved: continuous control smoothing 20 milliseconds, choice click smoothing 8 milliseconds, machine switch and preset load wet fade 50 milliseconds, dry continuous, freeze and infinite smoothing 20 milliseconds.
20. Guard 7 rejected by explicit decision: no overwrite warning. Save into used preset slot overwrites directly, rename editor follows, no warning screen.
21. Guard 8 approved: identity mismatch warning only, sound continues, plain message shown, parameter mismatch keeps current preset playing.
22. Guard 9 approved: web editor checks source backup file in browser before restore, format, version, count, ranges, names, completeness. Failure keeps presets untouched. Older known version converts with fill, drop, clamp, replacement counts reported and confirmation click. Newer unknown version stops with plain message.
23. Guard 10 approved: storage full or write failure keeps current preset playing, plain message shown, existing presets untouched, no automatic deletion, factory restore warning and confirmation required.
24. Guard 11 approved: MIDI values clamped with true value shown, unknown control numbers ignored, program change 12-127 ignored with plain message, rename protected from program change.
25. Guard 12 approved: boot restores live settings exactly, freeze and infinite start released, twelve stored presets preserved through boot and install, read failure plain message while sound plays, first run writes twelve factory presets.
26. Web editor protocol approved: private opening mark, nine commands read all, read one, write one, write all, rename, delete, reorder, read live, write live. Reply confirmation every write, two second timeout no automatic retry, readable text backup file with opening mark, version, count, per preset values and names, ending mark. USB and Bluetooth transport both included, disconnect plain message, editor stored writes only on user click, live control changes send immediately.
27. Web editor purpose correction: web editor is not just for backup. Web editor is used for changing settings: live settings edited in browser send immediately and change sound while listening, stored preset edits save only on save click, read back true values shown. Backup and restore are additional functions, not main purpose.
28. Web editor live editing approved: live control changes send immediately and change sound while listening, reply confirmation and true value read back, preset selection loads on Box, stored preset edits save only on save click, rename copy delete reorder confirmed and read back, freeze and infinite buttons show true state, backup additional.
29. MIDI mapping approved with channel correction: fixed CC20 machine, CC21 decay, CC22 pre-delay, CC23 mix, CC24 tone, CC25 modulation, CC26-CC30 machine controls one to five following current machine, CC31 freeze, CC32 infinite, program change 0-11 loads presets 1-12. MIDI channel follows pedal global setting per Detail decision, default expectation channel 1, channels other than selected ignored, web editor system-exclusive independent of channel, no MIDI learn first build.
30. Pre-delay machine switch decision: manual machine switch loads machine factory pre-delay value from revised Item 7, true value shown. Preset load loads stored pre-delay. Range 0-1500 ms.
31. Combined scope of next build approved items 1-17 as presented 23 Dec 2026. Builder prompt prepared as text file outside repository. No build, commit, push, package, or install authorised by scope approval.
32. Blocker 1 decision option B approved 23 Dec 2026: strict twelve module parameters. Freeze, infinite, and reverb on/off states packed into shared parameter number under explicit exception to no-packing rule. Fourteen-parameter firmware acceptance test not chosen. Builder must document exact packed state values in build report, preset storage and web editor readback must decode packed states identically, older backup conversion must preserve packed state meaning.
33. Hardware note 23 Dec 2026: WideSky installs on second Resona pedal, separate from Loop+Tail pedal. Loop+Tail App replacement concern does not apply to WideSky pedal.
34. Blocker 2 decision option A approved 23 Dec 2026: Route A preset slot route. WideSky Sound Module loads into active preset slot on second Resona pedal, Box App drives module through normal preset controls. Install slot number stated plainly before install go-ahead. App-owned private sound chain not chosen.
35. Blocker 3 decision option A approved 23 Dec 2026: Guard 3 unchanged, normal feedback clamp 0 to 0.98, freeze and infinite exceptions 1.0. Cloud loop lengths sized reaching 50.0 seconds maximum decay, Cloud decay range 1.0 to 50.0 seconds knob end-stop, MIDI CC21 scaling and Guard 5 clamping use 50.0 seconds maximum. Hardware proof measures actual decay reach beyond 20 seconds toward 50 seconds, failure point reported plainly.
36. Blocker 4 decision option A approved 23 Dec 2026: web editor system-exclusive messages chunked, one preset per message under 256 byte incoming limit, slot index, total count, checksum, per-message acknowledgement, two second timeout, no automatic retry. Builder defines exact opening mark, command numbers, encoding, checksum method, error codes, documents every exact value in build report and design document update. Opening mark must not reuse forbidden example mark stated by builder.
37. Blocker 5 decision option A approved 23 Dec 2026: web editor both routes built, USB plus Bluetooth. Editor implements browser MIDI access covering USB and paired Bluetooth MIDI port, plus direct Bluetooth access where browser allows. Bluetooth direct access requires secure page address or localhost serving, documented plainly in editor instructions, tiny local server or exact serving command included. Hardware proof USB and Bluetooth separately, failure route reported plainly.
38. Blocker 6 Question 1 decision option B approved 23 Dec 2026: mix screen percent means knob travel position matching BigSky pedal feel. Equal mix at 75 percent travel, 3 o'clock position. Dry full 0 to 75 percent travel, wet rises straight line 0 to 100 percent of machine trim across 0 to 75 percent travel, wet full 75 to 100 percent travel, dry fades straight line full to zero across 75 to 100 percent travel. Mix 35 percent travel gives wet about 46.7 percent of trim. Factory preset mix numbers mean knob travel percent. Pedal exact curve unpublished, straight line assumption documented, ear judged.
39. Blocker 6 Question 2 decision option B approved 23 Dec 2026: Guard 1 limiter sits on wet reverb path only, before mixing with dry. Dry path untouched at full level. Limiter ceiling 95 percent full scale, knee 70 percent, soft gain reduction, dry never zeroed, whole unit never silenced, limiter hit shown on screen meter. Limiter disabled first run, clipping behaviour observed and reported plainly before enable decision. Combined dry plus wet clipping remains possible and must be reported honestly.
40. Blocker 6 Question 3 decision option A approved 23 Dec 2026: manual machine switch keeps per-machine remembered values for five machine controls. Each machine restores its own five values exactly as left. Raw number carry-over across unrelated meanings forbidden. Table defaults load only first run, factory restore, or preset load stating defaults. Preset load loads stored current machine values exactly. Live settings boot restore includes remembered per-machine values. Builder must state plainly in build report whether preset save stores current machine values only or all remembered machine values, with no silent choice.
41. Blocker 6 Question 4 decision option B approved 23 Dec 2026: modulation depth trim for Plate, Bloom, Cloud uses 50 percent as unity point equal to approved maximum depth. Trim 100 percent doubles approved maximum depth: Plate 1.2 ms, Bloom 2.4 ms, Cloud 3.0 ms before main MOD scaling. Trim 0 percent gives no modulation depth. Main MOD control scaling still applies after trim.
42. Blocker 6 Question 5 decision option B approved 23 Dec 2026: MIDI CC21 decay and CC22 pre-delay use curved scaling with finer steps at short times and larger steps at long times. Builder documents exact curve formula and step sizes at minimum, middle, maximum in build report. Screen shows actual decay seconds and pre-delay milliseconds after mapping. Guard 11 clamping unchanged.
43. Blocker 6 Question 6 decision option B approved 23 Dec 2026: decay knob steps finer below one second, 10 ms slow, 50 ms medium, 100 ms fast. Approved Item 6 decay steps 100 ms slow, 500 ms medium, 1 s fast kept at and above one second. Screen shows true clamped decay value.
44. Blocker 6 Question 7 decision option A approved 23 Dec 2026: full approved control names shown on Box screen, smaller text or two-line layout where names are long. Internal module labels may use CTRL 1 to CTRL 5 for twelve-character limit. Web editor shows full names. No shortened screen names.
45. Blocker 6 Question 8 decision option A approved 23 Dec 2026: preset values stored as exact decimal numbers, exact editor readback, no rounding. Fifty presets fit App storage budget per builder maths, final storage report must include remembered per-machine live values cost plainly.
46. Blocker 6 Question 9 decision option B approved 23 Dec 2026: WideSky MIDI channel follows pedal global MIDI channel setting. No separate WideSky channel stored in App storage. Default channel expectation 1 on second pedal, web editor shows true pedal global channel, editor channel change changes pedal global setting with plain warning shown before writing. Channels other than selected ignored, editor system-exclusive independent of channel.
47. Blocker 6 Question 10 decision option A approved 23 Dec 2026: backup file plain readable text, opening mark, version 1, count 12, per-preset slot, used flag, name, exact values, ending mark. Guard 9 checking and older-version conversion unchanged.
48. Blocker 6 Question 11 noted 23 Dec 2026: Item 1 machine defaults and Item 7 revised factory presets both stand. Manual machine switch loads Item 7 pre-delay only, plus remembered per-machine control values per Question 3 decision. Preset load loads stored values exactly.
49. Detail 1 decision option A approved 23 Dec 2026, superseding fifty preset scope: twelve internal presets total. Every preset stores all sixty remembered per-machine values plus current values exactly, no rounding. Twelve factory presets fill all slots, zero empty slots, saving overwrites directly with no warning per Guard 7 decision, rename editor follows. MIDI program change 0-11 loads presets 1-12, program change 12-127 ignored with plain message per Guard 11. Web editor count, backup count, Guard 9 count checking use twelve. Builder confirms exact byte layout and storage total in build report.
50. Detail 2 decision option A approved 23 Dec 2026: freeze and infinite mutually exclusive. Activating freeze releases infinite, activating infinite releases freeze, only one held state at any moment. Screen and web editor show one true held state. Boot starts both released per Guard 12.

## 12. Build v0.1.0 Exact Implementation & Protocol Reference

Source report: `docs/BUILD_REPORT_0.1.0.md`. Build date: 23 Dec 2026. No hardware install, commit, or push performed.

### 12.1 Built RBX1 Artifacts
- Sound Module: `module/build/com-cosmo-widesky-reverb.rpk` (21,392 B; ABI 2; 19,896 B code, 193 relocations, 612 B fast SRAM state, 672 KB PSRAM across 3 buffers: 288 KB pre-delay, 320 KB shared tank/delay arena, 64 KB aux/ER/diffuser/shimmer/reverse/fade).
- Box App: `app/build/com-cosmo-widesky-app.rpk` (18,404 B; Platform API 1; 17,616 B image, 16 B bss, 164 relocations, 0 constructors, 4,492 B state).
- Companion Web Editor: `editor/index.html`, `editor/app.js`, `editor/serve.py` (`http://127.0.0.1:8765/`).

### 12.2 Packed Parameter 12 (Index 11, `STATE`) — Blocker 1 + Detail 2
Valid mutually exclusive values (parameter `STATE`, `0..5`):
- `0`: Reverb OFF, Freeze OFF, Infinite OFF
- `1`: Reverb ON, Freeze OFF, Infinite OFF (default)
- `2`: Reverb OFF, Freeze ON, Infinite OFF
- `3`: Reverb ON, Freeze ON, Infinite OFF
- `4`: Reverb OFF, Freeze OFF, Infinite ON
- `5`: Reverb ON, Freeze OFF, Infinite ON
- `6` and `7` (both Freeze and Infinite set): forbidden; stored preset load rejects whole (Guard 4), live clamps by clearing Infinite bit so Freeze takes precedence. Boot clears Freeze and Infinite bits, preserving Reverb ON/OFF (Guard 12).

### 12.3 Exact `app_store` Byte Layout (Detail 1)
- `ws_store_header`: 32 B (magic `0x57534B59`, version `1`, count `12`, active `-1..11`, flags, reserved[2], IEEE CRC-32)
- `live` (`ws_snapshot`: 7 core `float32` + 60 per-machine `float32`): 268 B (remembered per-machine live values = 240 B)
- `presets[12]` (`12 × 288 B`: `1 B used` + `16 B name` + `3 B pad` + `268 B snapshot`): 3,456 B
- Total: **3,756 / 4,096 B** (340 B spare). Note: `ws_snapshot.core[6]` holds the packed state (distinct from module parameter index `11`).

### 12.4 SysEx Protocol (`shared/widesky_sysex.h`) — Blocker 4
- Opening mark: `F0 7D 57 53` (`"WS"`, avoiding platform-reserved `F0 7D 4E 43`).
- Frame layout: `[F0, 7D, 57, 53, ver(01), cmd, seq, len_hi, len_lo, 8-in-7 payload..., xor_chk(&7F), F7]`.
- Encoding: 8-in-7 packed payload (every payload byte `0..127`). Checksum: XOR of bytes `[4..9+enc_len-1]` masked with `0x7F`.
- Timeout: 2,000 ms per message, no automatic retry. All frames strictly `< 256 B`.
- Commands: `0x01 READ_ALL`, `0x02 READ_ONE`, `0x03 WRITE_ONE`, `0x04 WRITE_ALL`, `0x05 RENAME`, `0x06 DELETE`, `0x07 REORDER`, `0x08 READ_LIVE`, `0x09 WRITE_LIVE`, `0x0A LIVE_PARAM`, `0x0B LOAD_PRESET`, `0x0C COPY_PRESET`, `0x0D GET_INFO`, `0x0E SET_MIDI_CH`, `0x0F SET_STATE`.
- Replies: `0x40 ACK`, `0x41 PRESET_DATA`, `0x42 LIVE_DATA`, `0x43 INFO_DATA`.
- Error codes (`ACK[1]`): `0x00 OK`, `0x01 BAD_FRAME`, `0x02 BAD_CHECKSUM`, `0x03 BAD_CMD`, `0x04 BAD_SLOT`, `0x05 BAD_CHUNK`, `0x06 BAD_NAME`, `0x07 BAD_VALUE`, `0x08 STORAGE`, `0x09 MODULE`, `0x0A BUSY`, `0x0B BAD_MIDI_CH`.
- Measured frame sizes: `preset_c0 = 195 B`, `preset_c1 = 162 B`, `live_c0 = 175 B`, `live_c1 = 160 B`, `live_param = 17 B`.

### 12.5 MIDI CC21 & CC22 Curved Scaling — Blocker 6 Q5
- CC22 Pre-delay (`0–1500 ms`): `1500 * (cc / 127)^2` — `cc0 = 0.00 ms (+0.09)`, `cc64 = 380.93 ms (+11.81)`, `cc127 = 1500.00 ms (+23.53)`.
- CC21 Decay (`[min, max]` ms): `min * (max / min)^(cc / 127)`:
  - Room `200.0 (+4.8) | 905.0 (+21.1) | 4000.0 (+93.3)`
  - Hall/Swell/Bloom/Chorale/Shimmer `500.0 (+12.7) | 2480.3 (+61.3) | 12000.0 (+296.6)`
  - Plate `500.0 (+11.9) | 2262.6 (+52.7) | 10000.0 (+233.1)`
  - Spring `800.0 (+16.1) | 2856.7 (+56.3) | 10000.0 (+196.9)`
  - Cloud `1000.0 (+31.3) | 7180.8 (+217.8) | 50000.0 (+1516.7)`
  - Magneto `200.0 (+3.2) | 552.1 (+8.7) | 1500.0 (+23.6)`
  - Nonlinear `50.0 (+1.5) | 320.9 (+9.2) | 2000.0 (+57.3)`
  - Reflections `133.0 (+1.2) | 231.7 (+2.0) | 400.0 (+3.5)`

### 12.6 Offline Model Verification Summary
- Host tests (`tests/widesky_host_tests.cpp`): **85 passed, 0 failed**.
- SDK stress checks (`resona-lab check module`): **41 / 41 passed, 0 failed** (including `deterministic after reset`).
- App preview (`resona-lab app preview`): **320×172 PNG rendered, 0 unsupported calls**.
- Web editor syntax (`node --check editor/app.js`): **passed**. Capture `.wav` files in repository: **0**.
- Calibrated wet trims (0.5 s 220 Hz burst, **0.28 dB spread**, `-16.12` to `-15.84 dB`): Room `0.26`, Hall `0.95`, Plate `0.22`, Spring `0.92`, Swell `1.34`, Bloom `1.26`, Cloud `2.35`, Chorale `4.76`, Shimmer `1.65`, Magneto `0.64`, Nonlinear `0.25`, Reflections `0.68`.
- Guard 1 (limiter OFF first run) pre-trim wet clipping on 0.95 peak burst: Room `1.216` (`4,396` >0.95 hits), Plate `1.495` (`5,672` hits), Nonlinear `1.270` (`3,930` hits); all machines `0` Guard 2 (`±2.0`) hits.
- Cloud offline RT60 probe (Tone 100%, `g ≤ 0.97998`, 0 NaN/Inf): `12 s → 10.69 s`, `20 s → 17.66 s`, `35 s → 28.08 s`, `50 s → 31.22 s` wideband est. RT60.

### 12.7 Pending Hardware Proof (Gate 3 — Not Yet Tested)
- On-device RBX1 CPU budget, live PSRAM/SRAM admission, Cloud hardware decay reach beyond 20 s toward 50 s, limiter-disabled hardware clipping listening test, USB & Bluetooth editor links separately, Route A preset slot switching, knob accelerator feel, and ear-judged matched loudness.
- Install requires a separate go-ahead with the exact target preset slot number stated plainly beforehand.

## 13. Hardware faults, research, next build scope

51. Logged hardware fault 23 Dec 2026, WideSky 0.1.0 installed slot 50 second pedal, log only, not built: in the preset page, SELECTOR click both loads the preset and moves to the next page. One click must do one action only. Fix direction needs owner decision before any build.
52. Owner correction 23 Dec 2026: CUSTOMIZE click is save on preset page, cannot be used for load. Option B withdrawn. Remaining fix direction: SELECTOR click loads and stays on preset page, second SELECTOR click moves to next page. Log only until owner confirms and gives build go-ahead.
53. Owner question 23 Dec 2026, question only, log only: can double click SELECTOR load preset on preset page. Feasibility and timing consequence explained in chat. No decision recorded yet.
54. Decision option A approved 23 Dec 2026: on preset page, double click SELECTOR loads preset and stays on preset page. Single click SELECTOR moves to next page after short double-click wait, about 350 ms. CUSTOMIZE click remains save. Logged for next build, not built, build needs separate go-ahead.
55. Logged hardware fault 23 Dec 2026, WideSky 0.1.0 slot 50 second pedal, log only: all machines sound the same and no reverb heard. Diagnosis read-only first, no build without go-ahead.
56. Screen evidence 23 Dec 2026 photo: WIDESKY CLOUD, ON, P06, 0 percent meter, MACHINE CLOUD, DECAY 5.0 S, PRE-DELAY 750 MS, MIX 40 percent, TONE 50 percent, MODULATION 30 percent, REVERB ON, LIM 0. Values sensible and wet should be audible, so fault sits in audio path or parameter delivery, not user settings. Log only.
57. Owner question 23 Dec 2026, question only, log only: can build a sound module and use web editor to change settings. Answer in chat: yes with Box App bridge, module alone cannot receive editor messages directly.
58. Owner question 23 Dec 2026, question only, log only: can load and change to other box app in pedal. Answer in chat: yes by installing other App over USB, one App at a time, no on-pedal switcher, WideSky internal preset survival across App change unproven.
59. Research 23 Dec 2026: changing firmware to run two Box Apps or interchange Apps on pedal. Conclusion: no documented route, firmware signed and closed, one App replaces interface and restarts Box. Workarounds: one combined App containing both modes, Sound Modules inside factory or RBOX95 chain, USB install and reboot interchange, two pedals. Log only.
60. Correction research 23 Dec 2026: Isamu ITG Effect Series video shows 5 pedals in 1 pedal cycling Drop, Whammy, Harmonizer, Feedbacker, then reboot screen before Strobo Tuner. Evidence fits combined launcher App with modes plus reboot interchange for tuner, not two separate Box Apps running together. Earlier conclusion stands with this example added.
61. Future build idea logged 23 Dec 2026, log only, no build authorised: new Box App that can load WideSky Sound Module and a few other Sound Modules in a chain. Scope, module list, chain order, storage, editor and naming undecided.
62. Next build scope decision 23 Dec 2026 Option A: next build fixes both hardware faults only, with hardware proof of audible reverb and preset double-click behaviour. Web editor USB/Bluetooth proof excluded from next build by owner choice. No build authorised until literal go-ahead naming builder and exact build action.



## Editor rebuild status, 2026-12-23

- Hardware sound working and hardware navigation working were reported after second App fix.
- Full editor rebuild uses React, Vite, TypeScript, and Zustand.
- Editor interface mimics pedal face with knobs for every setting and no sliders.
- Preset management UI sits in preset column, twelve preset buttons removed, A/B/C buttons removed.
- Connection controls sit above preset UI in same column, log sits below preset column, each log entry starts on own line.
- Knob interaction uses vertical drag, mouse wheel, and touchscreen drag, with no reset and value label under knob.
- Bluetooth pacing uses 10 millisecond chunk gap, 30 millisecond live-send throttle, latest value only, and one command queue.
- One device selector is used, with same-device input/output port guard and WideSky reply check before Connected.
- Editor rebuild replaced `editor/` folder on branch `fix/widesky-faults-1-2`; `editor-mockup/` remains reference only.
- Editor Pages link is https://cosmo-k-444.github.io/wide-sky-resona/ from `gh-pages` branch.
- Blank-screen Pages fault came from absolute `/assets/...` paths under project path; Vite base `./` fixed asset loading to `./assets/...`.
- Next-build note: once connected to Resona and guard verified, auto Read All runs without Read All button; Read All button is removed in next build.
- Auto Read All keeps proven pacing: `GET_INFO`, `READ_LIVE`, then sequential `READ_ONE` presets 0-11 with 150 millisecond pause between presets.
- Hardware proof still needed for USB, Bluetooth stability, rapid knob changes, preset save/readback, two-Resona ambiguous pairing stop, touchscreen drag, backup round trip, MIDI channel write/readback, and Freeze/Infinite/Reverb readback.


## Logged and tested status, 2026-12-23

### Hardware sound and navigation

- Hardware sound was reported working on 2026-12-23 at 19:07 SGT after the second App fix.
- Hardware navigation was reported working on 2026-12-23 at 19:07 SGT.
- Later hardware report on 2026-12-23 at 19:34 SGT: very little or no reverb heard.
- Creator Lab chain audio checks after reboot showed 3.5% to 3.8% of 80% budget.
- WideSky Reverb preset remained present at pedal slot 50, zero-based slot 49, effect count 1, parameter count 12, asset id 95, CRC32 3757573890, enabled true.
- Pedal INFO screenshot on 2026-12-23 at 19:41 SGT showed WIDESKY CHORALE, ON, P07, MODULE OK (FX 0, ROUTE A), PARAM TX 12 OK / 0 ERR (RC 0), STORE 3756 / 4096 B OK, GLOBAL MIDI CH OMNI (0), LOAD 0%, IN 0, OUT 0, LIM OFF.
- Second INFO screenshot showed LOAD 0%, IN 3, OUT 3, LIM OFF.
- User report after INFO meter fix install: everything static, no reverb, input max 100%.
- INFO screen refresh code was checked: timer event reads meters every 250 ms in earlier build; frame-loop meter reading every 3 frames was added and installed; screen still reported static.
- Code difference logged: WideSky App calls screen_present(0, 0, 0, 0); proven Loop+Tail App calls screen_present(0, 0, 320, 172).
- App module-load retry fix was built and installed; chain audio remained dry level and reverb remained absent.
- Current fault remains open: static INFO screen and no reverb with max input.

### Editor logged next-build items

- Auto Read All after connection and same-device guard verified; remove Read All button.
- Knob stutter back and forth while moving; local drag value must stay authoritative while pointer is down, throttled latest live send, no readback overwrite during drag, final value commit on pointer up.
- Replace Reverb, Freeze, Infinite pill buttons with earlier mockup A, B, C round buttons.
- Space A, B, C buttons same as BigSky photo buttons.
- Bluetooth disconnect fix, single device selector, same-device input/output guard, no small explanatory UI text, sequential Read All pacing, and log entries each on own line remain logged requirements.
- Editor rebuild is published at https://cosmo-k-444.github.io/wide-sky-resona/ and connected to Resona Box in screenshot on 2026-12-23 at 19:35 SGT.

### Future logged item

- Future Box App loading WideSky Sound Module and a few other Sound Modules in a chain remains logged only.
- Module list, order, storage, editor, MIDI, and naming remain undecided.

## Sound working, 2026-12-23

- Hardware sound working reported 2026-12-23 20:27 SGT.
- Fixed module installed slot 50: asset id 96, CRC32 1974187855, bytes 21968, running true, active preset 49, parameter count 12.
- Chain audio 58.0% of 80% budget after install.
- Clean build root cause: project untrusted; fix was resona-lab trust allow module --acknowledge-native-code.
- Import root cause: PowerShell stripped JSON quotes; Creator Lab error key must be a string at line 1 column 2; fix was escaped JSON quotes.

## Testing, decisions and design update, 2026-12-23

### Hardware testing status

- WideSky sound working reported 2026-12-23 20:27 SGT.
- Fixed module installed slot 50, asset id 96, CRC32 1974187855, bytes 21968.
- Chain audio after fixed module install 58.0% of 80% budget.
- Chorale heard louder than other machines.
- Hardware proof still open: INFO dynamic Load/In/Out, machine switch reverb, CUSTOMIZE save, Cloud decay beyond 20 s toward 50 s, freeze/infinite, editor USB/Bluetooth, two-Resona same-device guard.

### Next build decisions

- Builder changed to Antigravity by Kramer instruction 2026-12-23.
- Only log and analyse until Kramer says go ahead.
- Next build scope: editor changes, Box App particle visualizer, Chorale trim fix, one consolidated build.
- Future chain Box App stays logged separate.
- Local editor packaging form: Chrome installable app.
- Chorale trim fixed in code at 0.85, no user control, hardware ear proof after build.
- Particle visualizer: 1500 fine particles, less-thick horizontal row, slow constant movement, all vibrate together, spread further with longer reverb, wake on SELECTOR or CUSTOMIZE.
- Limiter: own row above Global Pedal MIDI Channel, title Limiter, ON/OFF button, Ceiling knob 50% to 100% default 95%, Knee knob 0% to 100% default 70%, Hit meter shows limiter gain reduction, settings stored per preset.
- Editor buttons: MPC-style shape and color, dark background, no bracket text, no green panel ever, no word wrapping inside words.
- Remove Move Up, Move Down, Load on Box, Omni, Write Global Ch, Read All buttons.
- Auto Read All after connection and guard verified.
- Preset dropdown selection loads automatically on Box.
- MIDI channel dropdown selection takes effect immediately. Dropdown shows All instead of Omni (0).
- Editor display shows Decay next to decay value, for example Decay 50000 ms.
- A/B/C round footswitch buttons: A Reverb, B Freeze, C Infinite, spacing same as BigSky photo buttons.
- Knob stutter fix: local drag authoritative, throttled latest send, final commit on pointer up.

## Logged items and analysis, 2026-12-23 21:37-22:01 SGT

### Install and editor state

- Antigravity consolidated build committed and pushed to public GitHub repo main, commit e85017f436df747335818b180e07e513332521ea, no branch created, no merge, no pedal install by Antigravity.
- Module installed slot 50, asset id 97, CRC32 220164116, bytes 22364, running true, parameter count 12.
- Box App installed and verified running, WideSky 0.1.0 on firmware 1.05, chain audio 45.8 percent of 80 percent budget after install.
- GitHub Pages editor updated from main editor/dist, Pages commit 9dd1663942d5fab16e29d8ebfec0f62e37535991, new editor JavaScript assets/index-DUBLHWBs.js verified live, Load on Box, Move Up, Move Down, Omni, Write Global absent, Limiter, Ceiling, Knee, Hit present.

### Next build list

1. Restore previous approved editor color, color was changed.
2. Fix Bluetooth disconnect after Read All, GET_INFO cmd=0xd timeout, limiter cmd=0x10 timeout.
3. Fix constant popping noise with no signal passing.
4. Fix knob stutter still present.
5. Fix pedal audio input lag, note delayed before signal comes out.
6. Fade Infinite sound to silence when Infinite turned off.
7. Fade Freeze sound to silence when Freeze turned off.
8. Freeze and Infinite can both be on at same time.
9. Reverb off turns Freeze and Infinite off and fades both to silence.
10. Fix limiter proven not working, ceiling 50 percent, Hit meter registers nothing.
11. Plate causes feedback.
12. Editor log always stays at bottom, latest entry visible.
13. Future chain Box App logged separate, WideSky plus few other Sound Modules in chain.

### Scope chosen for next build

- Scope items 2, 3, 4, 5, 6, 7, 9, 10, 12 only.
- Items 1, 8, 11, 13 remain logged, not dropped.
- Prompt prepared outside repo, no build yet.

### Analysis

- Color changed: screenshot pedal face dark teal, display black, Decay text blue, selected Room orange outline, A/B/C silver footswitches. Exact previous approved color reference required before builder changes color, no guessing.
- Bluetooth disconnect: Connected Resona Box Midi, Read All complete, TIMEOUT cmd=0xd seq=49, seq=50, BLE disconnected, TIMEOUT cmd=0xd seq=51. Later TIMEOUT cmd=0xd seq=90 and TIMEOUT cmd=0x10 seq=34. Basic connection and preset reading work, failure starts with repeated GET_INFO and limiter command timeout. Fix direction: stop repeated GET_INFO after first timeout, pace Bluetooth writes, verify GET_INFO and limiter reply format, keep connection alive without polling flood.
- Popping noise: constant popping with no signal means wet path clicks by itself or audio blocks interrupted. Likely causes: parameter push click, limiter gain readback state change, particle visualizer draw load, Bluetooth polling load, tank clear or machine state reset repeating.
- Knob stutter: still present after consolidated build. Local drag fix did not fully stop stutter. Readback, Bluetooth queue, GET_INFO polling, or state update still overwrites knob during drag. Dragged value must stay authoritative until pointer up.
- Pedal input lag: playing a note has lag before signal comes out on pedal, not editor control lag. Dry path delayed by buffering, pre-delay applied to dry path, limiter lookahead, wet/dry routing, or module processing delay. Measure Mix 0, reverb OFF, limiter OFF, each machine, visualizer inactive and active.
- Infinite fade: turning Infinite off fades held wet sound smoothly to silence, dry continues, whole unit does not silence.
- Freeze fade: turning Freeze off fades held wet sound smoothly to silence, dry continues, whole unit does not silence.
- Both on together: Freeze and Infinite can both be on at same time, supersedes earlier mutually exclusive decision. Logged, not in chosen next build scope.
- Reverb off: A Reverb off clears B Freeze and C Infinite true states in editor, Box App, MIDI state, module state, both held sounds fade to silence, dry continues.
- Limiter: proven hardware fault, ceiling 50 percent, Hit meter registers nothing. Do not defer proof. Limiter state may not reach module, limiter may not apply to wet path, gain reduction readback may not return, Hit meter may not update, Bluetooth timeout may block readback.
- Plate feedback: proven hardware fault, Plate tank feedback, decay mapping, diffusion, bandwidth, or trim too high and self-oscillates. Logged, not in chosen next build scope.
- Log bottom: editor log does not stay pinned to bottom, latest Bluetooth disconnect entry cut off. New entries must auto-scroll and latest entry fully visible.

## Logged items and analysis update 2026-12-23 22:54 SGT

### Installed build status

- Items 2, 3, 4, 5, 6, 7, 9, 10, 12 fix build was committed and pushed to public GitHub repo main as commit `68d87199a1602597a764ec38489150f626945e4d`.
- No new branch was created, no merge was done for that commit, and author and committer were CosmoK with the correct noreply email.
- Module was installed to slot 50 on the second Resona pedal: asset id 98, CRC32 434789972, 23,312 bytes, running true, parameter count 12.
- Box App was installed and verified running: WideSky 0.1.0 on firmware 1.05.
- Chain audio after install was 60.5% of the 80% budget.
- Preset slot 49 zero-based showed WideSky Reverb, enabled true, effect count 1, parameter count 12.
- No pre-commit guard is to be added to prompts or build flow without specific approval.

### Hardware results after install

- Popping noise is gone.
- Knob stutter is gone for USB, but Bluetooth still stutters.
- Bluetooth still disconnects with the latest editor after Read All completes, followed by GET_INFO cmd=0xd timeout.
- Wet signal volume drops by a lot: at 100% wet mix, output volume is about 50% of full dry.
- Pedal input lag remains and needs more optimizations.
- Switching reverb types still cuts off abruptly; changing type must not cut off residual signal and sound.
- Swell build-up time is okay, but once it peaks it drops off very rapidly.
- Bloom has the same rapid drop after peak.
- Swell and Bloom envelopes should be a bell shape, not sawtooth: smooth rise, rounded peak, smooth fall.
- Limiter still does not work: at 50% ceiling there is no Hit meter movement, and limiter on and off make no difference.
- Freeze behaviour is correct: frozen reverb holds and new signal plays dry over it, because new input does not enter the frozen tank.
- Infinite is different from Freeze: new signal should keep feeding the reverb with infinite decay.
- Reverb off fade does not cut off immediately, but still needs more delay before silence and is still abrupt.
- Infinite off fade is still abrupt and needs a longer smoother fade to silence.
- Freeze off fade has not been reported yet, so it is not claimed fixed.
- Editor log still does not stay at the bottom with the latest entry visible.

### Analysis

- Bluetooth analysis: editor polling, continuation header, pacing, and flash-save debounce fixes did not cure the disconnect or Bluetooth knob stutter, so remaining causes include Box App Bluetooth reply path, firmware Bluetooth timeout, visualizer or audio load, flash save still blocking, and GET_INFO reply size and pacing.
- Wet level analysis: wet path gain, machine trim, mix law, soft bound, or limiter placement is losing about half the level, so wet-only output should match full dry level without clipping.
- Limiter analysis: with wet output at about 50% of full dry, wet signal is already at or below the 50% ceiling, so the limiter has nothing to limit, on and off sound the same, and the Hit meter registers nothing.
- Wet level and limiter must be fixed together: raising wet level will push wet peaks into the limiter, then limiter and Hit meter must show real gain reduction at 50% ceiling, including firmware fractional gain-reduction readback through `WS_P_STATE`.
- Input lag analysis: host dry latency of 0 samples did not cure hardware lag, so remaining lag is platform buffering, DSP load, visualizer load, Bluetooth load, flash save, or wet processing cost delaying audio blocks.
- Type switch analysis: machine switch still clears or mutes the tank, so the old tail ends abruptly instead of continuing or crossfading into the new type while dry signal continues.
- Swell and Bloom analysis: envelope attack is correct, but release, detector release, gain curve, tank feedback, damping, or wet trim collapses the peak instead of sustaining and decaying naturally.
- Fade analysis: Reverb off and Infinite off fades exist but fade time is too short or curve too steep; longer smooth fades are required, dry continues, and Reverb off clears Freeze and Infinite and fades both to silence.
- Mouse wheel analysis: stepped choice knobs either have no wheel handler or move by a fraction that rounds back to the same choice, so the value never changes.

### Editor logged changes

- Add -3 and +3 to Shimmer pitch steps, full order: -12, -7, -5, -3, 0, +3, +5, +7, +12.
- Mouse wheel on the Shimmer pitch step knob does not work; one wheel notch must move exactly one pitch step with no wrap-around.
- Mouse wheel on the Nonlinear Shape knob does not work; one wheel notch must move exactly one choice in the order gated, reverse, swell, with no wrap-around.
- The same one-notch-one-step mouse wheel rule applies to every stepped knob in the editor.
- Nonlinear is the unnatural-envelope machine: gated cuts off abruptly at the set time, reverse swells backwards into the note, and swell rises in volume before decaying; controls are Shape, Time default 400 ms, Diffusion default 60, Early default 40, Threshold default 50.
- Reflections models only early reflections from room walls with no long tail; Decay sets room size, default 250 ms, range 133 ms to 400 ms; controls are Level default 80, Distance default 50, Spread default 50, Wall default 50, Diffusion default 30.

### Next build list

1. Restore the previous approved editor color, because the color was changed and the exact previous approved color reference is still missing.
2. Fix Bluetooth still disconnecting with the latest editor after Read All, with GET_INFO cmd=0xd timeout.
3. Fix wet signal volume drop, because at 100% wet mix the volume drops to about 50% of full dry.
4. Fix remaining pedal input lag with more optimizations, because a note is still delayed before the signal comes out.
5. Changing to a different reverb type must not cut off residual signal and sound, because switching types still cuts off abruptly.
6. Fix Swell envelope to a bell shape, not sawtooth, because build-up time is okay but once it peaks it drops off very rapidly.
7. Fix Bloom envelope to a bell shape, not sawtooth, because Bloom has the same rapid drop after peak.
8. Fix limiter still not working, because at 50% ceiling there is no Hit meter movement and no difference between limiter on and off.
9. Make Reverb off fade longer and smoother before silence, because it is still abrupt, and Reverb off must clear Freeze and Infinite and fade both to silence.
10. Add -3 and +3 to the Shimmer pitch steps, full order -12, -7, -5, -3, 0, +3, +5, +7, +12.
11. Fix mouse wheel on the Shimmer pitch step knob, because one wheel notch must move exactly one pitch step with no wrap-around.
12. Fix mouse wheel on the Nonlinear Shape knob and every stepped knob, because one wheel notch must move exactly one choice with no wrap-around.
13. Freeze and Infinite can both be on at the same time.
14. Fix Plate causing feedback.
15. Future chain Box App that can load WideSky Sound Module and a few other Sound Modules in a chain, with module list, order, storage, editor, MIDI, and naming still undecided.
16. Fix Bluetooth knob stutter, because knob stutter is gone for USB but Bluetooth still stutters.
17. Make Infinite off fade longer and smoother to silence, because Infinite off fade is still abrupt.
18. Fix editor log staying at the bottom, because the log still does not stay at the bottom with the latest entry visible.

- Logged items stay pending until removal, completion, or scope change is explicitly approved; no logged item is dropped silently.
- No build, commit, push, package, install, or merge for the next build list is authorised by this document update alone.


## Logged items and hardware testing results, 24 December 2026

Latest build tested: items 1-14 and 16-18, item 15 removed, commit `ab4c780`.

### Walkthrough results

- Item 1 editor pedal face colour: pass. Bright cyan-blue `#19b8d6` to `#0789b8`, dark display, no green panel, no button word wrapping inside a word.
- Item 2 Bluetooth disconnect after Read All: failed, known Resona Box issue, cannot fix for now. Bluetooth MIDI disconnects after about 29 seconds with Windows OS-level connection, LiteAmp editor, and macOS, tested on two Resona Boxes on firmware 1.06. Platform or firmware-level issue, not WideSky-only and not single-box hardware.
- Item 3 wet volume: pass, exact 100% wet match not confirmed by ear.
- Item 4 pedal input lag: failed in some types. Input lag still noticeable in some reverb types after optimization; exact types not yet named. Optimization in latest build removed software float division in fractional delay read and cached modulation LFO values once per audio block; chain audio on second pedal dropped from 60.5% to 36.6% of the 80% budget.
- Item 5 type switch residual: partial. Residual tail does not drop, but a click remains when switched.
- Item 6 Swell bell shape: pass. Smooth rise, rounded peak, natural decay, no rapid drop after peak.
- Item 7 Bloom bell shape: pass. Smooth rise, rounded peak, natural decay, no rapid drop after peak.
- Item 8 limiter: failed. No difference with or without limiter; Hit meter stays at 0% and never hits at 50% ceiling.
- Item 9 Reverb off fade: failed partial. No immediate cutoff, but rapid drop remains and depends on tail length. Next build direction is dynamic fade time based on tail length instead of fixed time.
- Item 10 Shimmer pitch steps: pass. Full order -12, -7, -5, -3, 0, +3, +5, +7, +12; -3 and +3 sound correct.
- Item 11 Shimmer Pitch mouse wheel: pass with caveat. One notch moves one step with no wrap-around, but wheel sensitivity is too fast.
- Item 12 every stepped knob mouse wheel: pass with caveat. Slight wheel move changes value from one end to the other, too fast. Same caveat applies to Shimmer Pitch. Next build direction is slower stepped-knob wheel sensitivity, one deliberate notch equals one step.
- Item 13 Freeze and Infinite mutually exclusive: partial, previous logged bugs stand. Freeze blocks dry signal until released. With Infinite sustaining, turning Freeze on keeps Infinite behaviour on while indicator shows Freeze on and Infinite off, and dry signal is silenced.
- Item 14 Plate feedback: pass. No runaway feedback at factory decay and maximum 10 second decay; tail decays cleanly to silence.
- Item 15 future chain Box App: removed, not pending.
- Item 16 Bluetooth knob stutter: blocked by known Bluetooth platform issue, no Bluetooth knob test recorded as pass.
- Item 17 Infinite off fade: pass, with dynamic timing based on tail length logged for next build.
- Item 18 editor log bottom: pass. Log stays pinned to bottom, latest entry fully visible without manual scrolling.

### New logged items

- Editor mouseover tooltip for each knob, using the long control explanations already built.
- Freeze bug: sustained reverb freezes, but dry signal is blocked from then on until Freeze is released. Expected behaviour is Freeze holds the tail while new dry input continues.
- Infinite to Freeze bug: Infinite behaviour stays on while indicator shows Freeze on and Infinite off, and dry signal is silenced.
- Dynamic fade timing based on tail length for Reverb off and Infinite off, instead of fixed time.
- Slower stepped-knob mouse wheel sensitivity for Shimmer Pitch, Nonlinear Shape, Magneto Heads, and every stepped knob.
- Small screen and mobile phone editor optimization, with phone layout and touch knob proof. Current editor has mobile viewport and one-column layout below 980 pixels, but no phone-specific breakpoint or phone proof recorded.
- Dedicated ringing feedback filter investigation, analysis only. Current WideSky has no dedicated ringing notch filter; prevention is feedback clamp 0.98 normally and Plate 0.93, damping low-pass inside the feedback loop, Plate DC blocker, and soft tanh loop limiting.
- Editor buttons different from approved mockup. Approved direction is MPC Sample reference picture shape and colour with dark background, no bracket text, no green panel, and no wrapping inside words. Latest editor buttons are generic dark rectangles, background `#1f2631`, corner radius 6 pixels, blue hover border, and orange on-state glow. Repository mockup example is a text list, not the visual reference, so exact approved button visual must be taken from the approved mockup reference before any fix.
- LiteAmp 1.3.2 Box App was installed on the firmware 1.06 box that had received WideSky `ab4c780`, replacing WideSky as active App on that box. Optional bundled NAM and Cab IR models were not installed.
