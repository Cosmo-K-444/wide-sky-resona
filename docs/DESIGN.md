# WideSky — BigSky-Style Reverb for Resona Box — Design Document

Product name: WideSky. Repository name: wide-sky-resona. Private repository. Personal use only, no distribution.

Status: design only. No build yet.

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
13. Internal preset count: decided. Fifty internal presets, matching Box slot count, MIDI program change 0 to 49.
14. Companion web editor: decided, added to combined scope of next build. A web editor mainly for changing settings on a large screen: live settings and preset values, plus list, rename, reorder, copy, delete, back up, and restore internal presets. Transport: MIDI system-exclusive messages over USB and Bluetooth between web editor and Box App, following the proven community pattern of internal named presets edited from a computer. Backup behaviour is approved, hardware proof with WideSky itself is reported plainly in build report. Web editor source lives inside the private wide-sky-resona repository, one version number, protocol kept in step. Web editor runs separately in a computer browser, never from the Box App. No server is needed for personal use.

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
