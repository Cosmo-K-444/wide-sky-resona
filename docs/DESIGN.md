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

Starting machines, each with a different structure. One shared structure with different numbers is not acceptable, because that failure mode was already heard and rejected in earlier reverb work.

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
7. Two fixed machine controls, following the published pedal layout positions. No assignment. Meaning follows the selected machine and is labelled on screen. Examples: spring drip, shimmer pitch, cloud swell time.
8. Reverb on and off toggle, remembered in presets.
9. Freeze and infinite sustain are both included. CUSTOMIZE long-press toggles freeze. SELECTOR long-press toggles infinite sustain. Toggling the same gesture again releases, so a held tail can never trap the unit.

Control rules:

1. Every default value is stated in the build report. No voicing number is chosen silently.
2. Matched loudness across machines is a design goal, measured in the model with the same test note and stated tail, then judged by ear on hardware.
3. Dimmed controls keep their values. Switching machine never resets a kept value silently.
4. Knob acceleration, if included, needs specific approval with exact step sizes per control, because one click one step is the standing rule until changed explicitly.
5. MIDI mapping is fixed, appended in order, and existing control numbers never shift meaning.

## 6. Presets and live settings

1. Presets are internal presets inside WideSky, fifty in total, with overwrite warning for used presets. One copy always loaded, switching writes new knob values into the running copy.
2. Rename happens on the save screen. Maximum name length is 16 characters. Allowed characters are alphabets, numbers, space, hyphen, underscore, and plus.
3. SELECTOR click on a warning means No only, and stays on the preset page.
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
5. Decay display and ranges: decided. Match the published pedal display style: milliseconds below one second, seconds above, RT60 value, range per machine. Published ranges: Room 200 milliseconds to beyond 20 seconds; Hall, Plate, Swell, Bloom, Chorale, Shimmer 500 milliseconds to beyond 20 seconds; Spring 800 milliseconds to 10 seconds; Cloud 1 second to beyond 50 seconds; Magneto 200 milliseconds to 1.50 seconds; Nonlinear 50 milliseconds to 2 seconds; Reflections 133 to 400 milliseconds. Any hardware cap below a published maximum is stated plainly in the build report. Defaults per machine are stated in the build report.
6. Mix law: decided. Match the published pedal mix law: 100 percent dry at minimum to 100 percent wet at maximum, equal mix at the 3 o'clock position. Matched loudness across machines at the same mix and decay, measured in the model and judged by ear on hardware. Exact wet level numbers per machine are stated in the build report.
7. Tone control: decided. Match the published pedal tone control: high end only, balanced at the 12 o'clock position, darker and warmer below, brighter and crisper above. Damping follows tone. Exact damping numbers per machine are stated in the build report.
8. Modulation: decided. Match the published pedal control: one MOD control, off at minimum, light and natural at lower settings, stronger above. Modulation rate follows each machine. Exact rate and depth numbers per machine are stated in the build report.
9. Machine-specific controls: decided. Fixed machine controls, no assignment. Control meaning follows the selected machine and is labelled on screen. Exact meanings and defaults per machine are stated in the build report.
10. Knob acceleration: decided. Included, because long decay ranges need it. Exact step sizes and tier thresholds are stated in the build report. Hardware feel is judged by hand after install.
11. Presets: decided, then superseded by decision 12. Rename editor included, maximum 16 characters, alphabets, numbers, space, hyphen, underscore, and plus, overwrite warning with SELECTOR click meaning No. Factory presets: one per machine, twelve in total, exact values stated in the build report.
12. Preset route and memory: decided. Internal presets inside WideSky. One copy always loaded. Switching writes new knob values into the running copy, with no second copy and no memory peak. Stated costs, accepted by the owner: internal presets live in App storage of about 4 kilobytes, which caps preset count; survival across Box App change is unproven; no proven backup route exists for App-internal storage; factory restore clears App storage. Exact internal preset count from storage maths is stated in the build report. Storage estimate: about 40 bytes per preset with name, fifty presets about 2,000 bytes, ceiling estimate about eighty presets.
13. Internal preset count: decided. Fifty internal presets, matching Box slot count, MIDI program change 0 to 49.
14. Companion web editor: decided, added to combined scope of next build. A web editor to list, rename, reorder, copy, delete, back up, and restore internal presets, and edit values on a large screen. Transport: MIDI system-exclusive messages over USB and Bluetooth between web editor and Box App, following the proven community pattern of internal named presets edited from a computer. Backup is promised only after the reply route is proven on hardware with WideSky itself. Web editor source lives inside the private wide-sky-resona repository, one version number, protocol kept in step. Web editor runs separately in a computer browser, never from the Box App. No server is needed for personal use.

## 10. Build gate

1. No build starts without a literal go ahead for an exact scope.
2. Building is not installing. Installing needs its own go ahead, with stored values and live settings preserved.
3. Scope and order are the owner's decisions only. Nothing listed is labelled optional or deferred by anyone else.
4. Real, model, and placeholder status are reported separately, in full plain terms, after any build.
