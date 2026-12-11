# ORRERY Studio — Editable analog backing workstation

Implementation plan for Codex | FM1-Dock | 2026-12-10 | Revision 2: performance macros and live editing

## 1. Objective and relationship to ORRERY 2.0

Read `ORRERY-2-PLAN.md` first. This addendum changes the release priority: editing and saving complete backing arrangements is a core requirement, not a stretch goal. Preserve the original plan's DSP reuse, transport, compatibility, realtime constraints, resource budgets and hardware tests. Where the documents disagree on scope or ordering, this addendum takes precedence. The owner has tested MINIPOPS; do not infer that every combination or new feature has been tested on hardware.

Build a compact, standalone electronic music workstation for creating atmospheric, sequenced backing music in the spirit of Oxygene and Equinoxe. A musician should be able to start with a blank song or a factory scene, enter a chord progression, record a bass sequence, combine Mini Pops rhythms, add a repeating arpeggio and program slow filter/phaser changes. Then play an independent live lead. No external computer should be required for ordinary composition or performance.

This is not a request for a full DAW or a new DSP stack. Use existing ORRERY engines and KLINGKLANG tracker code wherever practical. Inspect the current checkout and actual FM-1 controls before choosing UI or engine mappings. All names, data structures and layouts below are proposals, not verified source symbols.

## 2. Musician-first workflow

Default launch: PERFORMANCE page with selected scene, tempo, key, play/stop, section and four useful macros. EDIT opens a shallow editor rather than forcing the musician into a tracker grid. Factory scenes are immutable; editing one creates a working copy. A user can audition changes before committing SAVE AS.

Target workflow:

1. Select an ambient or rhythmic factory template, or NEW.
2. Set tempo and loop length (default eight bars).
3. Choose STRINGS and capture four chords from the keyboard, two bars each.
4. Choose BASS, record a short sequence step by step, or record while looping.
5. Choose ARP and enter another independent pattern; optionally enable chord-follow.
6. Choose RHYTHM and audition Mini Pops combinations while playback continues.
7. Adjust phaser, filter, echo, reverb, levels and slow modulation.
8. Create INTRO and MAIN from the same clips, with different mutes and parameter offsets.
9. Play an independent live lead while everything loops. Use the four performance macros to move from a quiet introduction to a rhythmic climax.
10. Save the complete arrangement and its chosen macro defaults as a named user scene.

Targets: start a factory backing within ten seconds; create an eight-bar original backing within three minutes after learning the controls; change one note in no more than three ordinary navigation actions once its pattern is open. Validate targets with the owner, not just automated tests.

## 3. Logical tracks

| Track | Musical role | Editor |
|---|---|---|
| STRINGS | Eminent-style sustained polyphonic chords | Chord blocks / keyboard capture |
| BASS | ARP-style monophonic repeating sequence | Step editor / live capture |
| ARP | Independent melodic pulse | Step editor / optional arpeggiator |
| RHYTHM | Mini Pops 7 patterns and combinations | Native rhythm selector / variation |
| ATMOS | Noise, swells and parameter automation | Envelope / macro editor |
| LEAD | Independent keyboard instrument | Patch and mixer; recording optional after MVP |

These are logical tracks, not a requirement for six heavyweight DSP engines. Audit whether the current ARP engine can run separate bass, arp and lead instances within the device budget. First ship strings, bass, rhythm, automation and independent lead. Make ARP a separate MVP track if measured headroom permits; otherwise share a compatible existing lightweight engine or mark the extra voice clearly unavailable, and deliver it in the next milestone. Never silently steal the lead's voice or promise polyphony the hardware cannot sustain.

## 4. Screen model and navigation

Use existing Dock gestures and encoders. Confirm actual button count, display resolution, fonts and keyboard behavior. Keep the hardware view compact, one edit context at a time; the browser can show the same data in a wider arrangement grid.

Suggested pages:

- PLAY: scene, transport, section, queued section, tempo, key, four macros.
- TRACKS: selection, mute, solo, level, patch and pattern assignment.
- CHORDS: timeline of chord blocks, selected chord, duration, inversion, capture.
- STEPS: 8/16/32-step pattern, selected note, gate, accent, tie, slide, rest.
- RHYTHM: rhythm button combinations, A/B if supported, level, variation audition.
- MOTION: automation target, rate or duration, depth, offset and shape.
- SONG: section order and repeats, or eight-bar overview.
- SAVE: name, save as, duplicate, load, delete with confirmation.

Sketch of compact pattern page (not a pixel specification):

```text
BASS A       85 BPM   >
01 02 03 04 05 06 07 08
 A  E  G  E  A  E  C  E
09 10 11 12 13 14 15 16
 A  E  G  E  C  E  G  --
STEP 05 A2  GATE 55%
POS     NOTE    GATE  MORE
```

Keep playhead and edit cursor visually distinct. Encoders should navigate quickly without accidentally changing values; use an explicit value-edit mode if current conventions require it. Make note entry by playing a keyboard key the fastest route. A dedicated rest/tie action may be a menu item if no suitable physical button exists. Never steal host HOME or panic gestures. Provide exact hardware mapping in the user guide after implementation.

## 5. Chord editor — most important for Jarre-style backgrounds

Each event has a start position, duration, root, quality and inversion or explicit captured pitches. Support major, minor, sus2, sus4, 7, maj7, m7, add9 and m9 initially, bounded by actual string polyphony. Explicit chord capture preserves unusual voicings. Offer root/quality editing for players who prefer encoder input.

Two modes:

- STEP CAPTURE: select a chord slot, hold notes and confirm capture (or capture on final release with an explicit armed state). Advance by its configured duration.
- EDIT: adjust duration, inversion, octave, chord root/quality, replace, duplicate, delete or insert. Preview without changing backing transport. Overlap and gap behavior must be explicit.

Chord-follow is per pattern: OFF (absolute MIDI notes), ROOT (transpose relative semitones with the chord root), or TONES (root/third/fifth/seventh/octave roles). Define fallback for absent chord tones and rests. Captured chords with no known quality must either use their explicit pitch set or disable ambiguous role mapping. Keep live keyboard chromatic. Changing a chord should update all following tracks on the selected musical boundary without interrupting unrelated lead notes. Use common-tone retention and voice-leading where practical; respect actual polyphony.

## 6. Step sequencer and arpeggiation

Provide 8, 16 and 32 steps at sixteenth-note resolution initially, with per-pattern rate if supported. Each step stores pitch or relative role, rest/note/tie, gate, velocity/accent and slide. Support octave transpose, copy/paste, clear, duplicate, rotate, and pattern length changes. Do not lose hidden steps unexpectedly when shortening; document whether they are retained.

Two input workflows:

- STEP: select step, play key to assign and advance; rest and tie advance without sounding a new note. Audition using the selected track's patch.
- LIVE: arm a specific track, optional one-bar count-in, record note events against the shared clock, optionally quantize to step grid. Provide replace versus overdub explicitly. A monophonic step track must have documented last-note/priority behavior. Implement one level of undo for the last recording take or destructive edit. Do not record the live lead unintentionally.

Pattern bank: begin with four reusable patterns per sequenced track (A-D). An arrangement references pattern IDs, not copied step arrays. Duplicate creates a new independent ID where capacity allows. Editing a shared pattern affects all references; make that visible and provide MAKE UNIQUE. Gate/tie/slide semantics must be deterministic and tested at loop wrap, including stop and transpose. Support one simple arpeggio mode UP/DOWN/UP-DOWN or existing equivalent if engine/CPU permits; explicit step patterns are the priority.

## 7. Mini Pops and atmosphere editors

Expose actual Mini Pops rhythm names and valid combinations from the existing engine; do not invent IDs. Show selected buttons and native A/B state where implemented. Audition rhythm changes immediately or queue at next bar, with a clear pending indicator. Provide pattern-level level and optional manual percussion triggers. Do not require per-hit editing of the original drum machine in v1. A custom rhythm grid can be added later if native rhythm semantics remain intact.

For ATMOS, reuse existing noise generators, filter/phase controls and shared FX. A simple automation editor should offer a bounded selection of existing parameters: bass cutoff, phaser depth/rate, pad level, noise level, echo send and reverb send where supported. Implement a small ramp/LFO editor first: target, shape (up/down/triangle or supported LFO), duration in bars, start/end or depth, and repeat. Add four-point envelopes only if storage and UI permit. Smooth control changes; clamp feedback/resonance; no new heavy DSP for automation.

## 8. Arrangement and performance

Scene = track patches + mixer + patterns + chord progression + rhythm settings + automation + sections. Pattern loop lengths can differ; choose a master section length and explicitly define local pattern phase reset versus continuous phase. Default 4/4, 4/8/16-bar loop. Preserve shared transport and fractional timing from the base plan.

Sections initially INTRO, MAIN, LIFT and OUTRO; each references reusable patterns and chord events and stores mute/level/automation overrides. A small optional song chain lists section IDs and repeat counts, e.g. INTRO x2 / MAIN x4 / LIFT x2 / MAIN x2 / OUTRO x1. Manual mode loops indefinitely. Queue section changes at the next bar or section end with an indicator. Do not reset effects tails unnecessarily. Stop backing leaves live lead active; panic clears both.

On-device overview can show one track and a few bars at a time. Full multitrack grid and piano roll are useful in the browser, but do not require them to complete the device workflow. Do not make a new browser application a blocker for the first hardware release.

### 8.1 Four expressive performance macros (required for Studio)

Studio supersedes the base plan's proposed macro labels with the following four controls. Reuse its modulation machinery rather than creating a parallel system. Retain the ordinary mixer for balance and individual track levels.

| Macro | Musical intent | Example targets (use actual supported parameters) |
|---|---|---|
| INTENSITY | Build from a quiet pad introduction to a rhythmic climax | Bass/arp/rhythm levels and accents, modest pad level compensation |
| MOVEMENT | Make a static scene evolve | Phaser rate/depth, filter LFO depth, slow atmosphere modulation |
| BRIGHTNESS | Dark, distant sound to open, vivid analog textures | Bass and arp cutoff, string tone where available; do not increase resonance automatically |
| SPACE | Dry, intimate backing to wide atmospheric sound | Echo and reverb sends, bounded feedback where available |

Expose these on the default PLAY page. Map to the four available encoder actions only if the physical controls support this; otherwise use the shallowest existing Dock control-page convention. Show values and the selected macro, with a reset-to-scene-defaults action. Keep performance control available without stopping transport or stealing live keyboard notes.

Each macro uses normalized 0..127 input and a small bounded set of parameter mappings with per-scene baseline/default and signed depth. Apply scene baseline, section offsets, automation, then macro offsets in a documented deterministic order; clamp to actual parameter ranges and smooth continuous changes. Define discrete layer changes explicitly at musical boundaries; avoid using hard mutes as the default intensity mapping. Respect explicit track mutes, preserve headroom and effects tails, and avoid clicks, feedback runaway and sudden loudness jumps. Do not silently substitute unsupported parameters. Do not write flash for live movements; SAVE explicitly commits defaults. Keep live lead patch unaffected unless the musician explicitly enables a lead mapping.

Acceptance exercise: start with quiet strings and atmosphere, raise INTENSITY to introduce the pulse, increase MOVEMENT and BRIGHTNESS through several bars, then increase SPACE and return to the original scene defaults. The backing clock and live keyboard must remain uninterrupted, and restoring defaults must recover the original parameter state. Test all macro extremes together, simultaneous automation, changes during recording, and save/reload of macro defaults. Measure audio headroom on physical hardware.

### 8.2 Edit while playing

Make play-through editing the normal workflow: chords, step notes, pattern selection, rhythm combinations, mixer and automation are editable without transport stop. Immediate smoothed changes for continuous parameters; quantized commits for structural and rhythm changes, with visible pending state. Pattern preview must not inject notes into the live lead. Provide undo for edits and a clear unsaved-change indicator. If an operation genuinely requires stopping (e.g. incompatible scene load or storage maintenance), explicitly document it and ask before interrupting transport. Do not use global transport restart as an edit implementation shortcut.

## 9. Data and persistence

Inspect existing bank capacity, format and allocation; the base plan reports small per-module settings and shared 8 KiB banks, but verify actual limits. Use bounded compact binary records with version and validated lengths; no runtime JSON parser on FM-1. Calculate worst-case bytes per user scene before committing capacities. If four patterns per track and eight-bar scenes do not fit, report exact limits and choose smaller initial capacities or an existing supported song storage mechanism. Never use another module's bank or change flash layout without approval.

A canonical host-side JSON or existing tracker representation may be compiled into device records. Include stable patch IDs, pitch mode, step data, chord events, rhythm mask, automation targets, sections and mixer. Validate all references and bounds before publishing an edit snapshot. Provide explicit save, save as, rename, duplicate and user-scene export/import through the existing Dock tooling if supported. Protect factory data and previous user scenes on failed saves. Reuse existing atomic/checksummed persistence or document its power-loss behavior and limitations. No flash writes in the audio callback or on every encoder move.

For live editing, use a small bounded working copy or staged edit commands and publish a coherent snapshot at a musical boundary. Do not double-buffer large DSP state. Preserve clear ownership across UI, audio callback and core 1. Use note ownership to reconcile deleted/changed currently sounding notes and never leave stuck notes. Keep a single transport.

## 10. Browser editor and interoperability (after hardware core)

Reuse existing FM1-Dock emulator / Big Screen assets. Expose a wider six-row arrangement grid, chord blocks, piano roll, step controls, rhythm selectors and automation curves. The browser and hardware must share the same scene semantics and validated import/export; avoid a second incompatible song engine. If the browser executes emulator firmware, prefer using its actual scheduler for audition. Keep editor usable without a connected device; optional transfer uses existing supported deployment/preset paths and explicit user approval. MIDI file import/export and MeloDock interoperability are later extensions, not new dependencies for the hardware editor.

## 11. Implementation order and gates

0. Inspect repository, AGENTS.md, hardware controls, tracker, engine instances, parameters and bank format. Record current build and measured baselines. Choose reuse architecture before coding.
1. Play one original scene with synchronized strings, bass, Mini Pops and independent lead; preserve existing scenes. Use actual existing engine APIs. Build and test.
2. Implement editable chord slots, keyboard capture, duration and chord-follow. Save/load a working variation. Build and test.
3. Implement step editor and keyboard step capture, pattern A-D where capacity permits, gate/rest/tie, copy/undo. Verify editing during playback.
4. Implement native rhythm selection, mixer, slow automation and the four performance macros; add independent arp if budget allows. Verify full live lead and continuous edit-through-playback while backing runs.
5. Implement live record with quantization, section overrides and simple chain. Complete explicit scene persistence and migration.
6. Deliver five editable original factory templates from the base plan and a blank template. Add exact-control quick start and musical examples. Audit all hardware controls and resource limits.
7. Extend browser editor and file interoperability only after the standalone workflow works.

Each gate needs an actual build, relevant automated tests and a short report. No publishing or hardware flashing without authorization. If physical device is unavailable, state that rather than marking hardware tests passed.

## 12. Acceptance tests

- From a blank eight-bar scene, enter four chords by keyboard, edit an inversion, and verify chord-follow bass/arp transposition at boundaries.
- Enter a 16-step sequence with rests, ties, accented notes and varying gates. Duplicate, edit, undo and switch patterns while playback continues.
- Record a simple phrase live, quantize, loop, and overdub/replace according to the selected mode. Verify no lead notes are accidentally recorded.
- Change Mini Pops rhythm combination, mute/unmute and switch section; verify rhythmic phase and no stuck notes.
- Program a slow filter/phaser movement and verify bounded smoothed modulation over multiple loops.
- Exercise INTENSITY, MOVEMENT, BRIGHTNESS and SPACE together during playback; verify smoothing, safe limits, reset, persistent defaults and uninterrupted live lead. Verify all ordinary edit pages work while the transport runs.
- Save a named variation, reboot, recall and compare musical data. Export/import if available. Verify malformed data rejection and preservation of old factory presets and other module banks.
- Stress edit at loop wrap, sustain, tempo change, repeated section queue, lead polyphony, display refresh and simultaneous automation. Zero audio overruns; use the base plan's block deadline and measured headroom target. Report actual resource use and limitations.
- Run a 30-minute hardware session on the heaviest supported scene after owner-authorized deployment. Verify no accumulating timing drift, crashes, clicks or hung notes. Do not treat emulator performance as physical evidence.
- Musician acceptance: build a new backing without a computer, save it, then improvise for five minutes with no manual chord changes. Validate edit speed and navigation on real controls.

## 13. Original starter exercise

Use this original eight-bar composition to validate the editor, not as a transcription of a Jarre recording:

- 85 BPM, A minor; Am9 / Fmaj7 / Dm9 / Em7, two bars each.
- Strings: use a supported ensemble patch and inversion/common-tone voicing; slow phaser and modest reverb.
- Bass A: R 5 7 5 | R 5 8 5 | R 5 7 5 | 3 5 7 5; chord-tone mode; gate around 55%.
- Optional arp: R 3 5 8 | 5 3 5 8, at a separate octave with a short gate and subtle echo.
- Rhythm: audition Rumba + Bossa Nova or another verified native combination; keep it quiet.
- Motion: bass cutoff rises over eight bars and falls over eight bars; adjust within safe actual parameter bounds.
- INTRO: strings and atmosphere. MAIN: add bass and rhythm. LIFT: add arp or brighten bass. OUTRO: remove rhythmic layers and retain tails.

The musician must be able to create and modify this example using only the actual device controls. Existing factory examples and this exercise use original note material. Do not bundle copyrighted song transcriptions or recordings; enable users to enter their own material.

## 14. Deliverables

Updated module, tests, reproducible build and scene format documentation, resource and timing report, original editable templates, exact control map, screenshots and short audio captures if available. Final report should identify which features are complete, which are limited by hardware/storage, and which hardware tests were not performed. Keep the existing module catalog, license notices and original presets intact.

**First Codex task:** inspect the checkout and report the architecture and resource implications of reusing the existing tracker and sequencers. Then implement the smallest complete editable vertical slice: one chord progression, one bass pattern, Mini Pops rhythm, independent live lead, and save/reload. Expand only once that works.
