# ORRERY 2.0 — Oxygène / Équinoxe-inspired performance backgrounds

**Implementation brief for Codex | FM1-Dock | 2026-12-10**

## 0. Mission and working agreement

Upgrade ORRERY from a collection of vintage synth setups into a self-contained, live-playable electronic music workstation. Press PLAY and get a musically complete, evolving backing arrangement; use the FM-1 keys for an independent lead, and the encoders for expressive control. No external computer, DAW, MIDI sequencer or network is required to perform.

The owner reports that MINIPOPS has been tested. Do not equate that with verification of every ORRERY feature. Preserve working hardware behavior. The first release should deliver five excellent original backgrounds rather than dozens of shallow patches. The next release can expand to 20–30 scenes.

**Codex instructions:** Start by inspecting the current checkout, including AGENTS.md if present. Work incrementally, keep the working tree's unrelated changes intact, and use the repository's existing conventions and tests. Do not replace working DSP or invent a new tracker if existing code meets the requirements. Do not publish, push, flash hardware, overwrite user banks or change bootloader/flash layout without authorization. Record actual test results, including tests not run. Treat all API names in the proposed design below as illustrative until mapped to the checkout.

## 1. Grounding and constraints

Public references consulted for this plan:

- [FM1-Dock repository and README](https://github.com/joakimeriksson/fm1-dock)
- [FM1-Dock catalogue and developer information](https://joakimeriksson.github.io/fm1-dock/)

The catalogue describes ORRERY with Eminent 310 strings, Small Stone phasing, ARP 2600 lead and sequenced bass, Mini Pops 7, echo, reverb, and 17 setups. Dock 1.1 documents multitimbral packs and a tracker via KLINGKLANG. The public listing has reported ORRERY at approximately 176 KiB. These are starting points, not proof of the current checkout's implementation. Direct source-directory inspection was unavailable when drafting this plan; Codex must inspect the actual tree before deciding how much needs building.

Published baseline limits (verify against headers and the build):

| Resource | Published baseline | Design requirement |
|---|---:|---|
| Sample rate / block | 44.1 kHz / 256 frames | No new latency at the audio interface |
| Block deadline | ~5.805 ms | Never miss; target <=70% worst measured load in stress test |
| CPU | Two 240 MHz cores | Use existing core-1 interface only when beneficial |
| Module data + BSS | 272 KiB | Leave measurable headroom; target <=90% |
| RAM code | 16 KiB | Respect linker limits |
| Deploy file | <=272 KiB | Prefer <=200 KiB if practical; report growth from baseline |
| Settings | 240 bytes per module | Store small preferences only |
| Preset banks | 9 shared banks x 8 KiB | Never claim all banks or overwrite other modules |

Flash space depends on package and fragmentation. A file fitting the total free capacity is not proof that it can deploy. Use the existing allocation and deployment checks. Prefer no additional sample packs and no new host ABI in v1. The host's audio block is the hard deadline; emulator wall-clock performance is not hardware evidence.

## 2. Phase A — repository reconnaissance (first commit or report)

Inspect these known entry points and discover actual engine/pack paths:

```sh
git status --short
git rev-parse HEAD
git ls-files | grep -Ei 'orrery|klingklang|minipops|eminent|arp2600|ensemble|tracker|sequenc|hb_module|module.cfg'
```

Read `firmware/dock/hb_module.h`, the relevant module configs, `tools/hbmod.py`, `tools/dock.py`, `docs/modules/modules.json`, `LICENSING.md`, existing tests and the player/developer guides. Trace the following:

- ORRERY preset representation, UI pages, mixer, clock, note routing, bass pattern and percussion control. Determine whether chord automation or modulation already exists.
- KLINGKLANG pack engine registration, per-channel routing, tracker/song format, transport, mixer, persistence and host integration. Identify reusable code, dependencies, and whether it is host-independent.
- Existing DSP ownership, buffers, voice limits, patch IDs, parameter ranges, sample generation, effects routing, and use of core 1.
- Mini Pops rhythm IDs and bitmask semantics; verify which combinations and A/B variations are valid. Check whether individual percussion levels really are exposed.
- Device button/encoder mappings, HOME/SEL behavior, FM-1 versus SMK-37, MIDI realtime flags, internal keyboard routing, and emulator support.
- Baseline build size, `.data`, `.bss`, RAM code, render cycles, and sound examples; note unavailable measurement environments.

Produce `docs/orrery-2-baseline.md` (or repository-equivalent location) with actual paths, symbols, measurements and a reuse decision. If the code already provides an item below, test and extend it rather than duplicating it.

### Architecture decision gate

1. Prefer using the existing pack/tracker mechanism if it supports synchronized pad, bass, drums and independent live lead without requiring duplicated engine state or UI regressions.
2. If the tracker lacks chord/root semantics, compile scene descriptions into its existing events or add a thin chord/scene layer on top. Do not create a second transport.
3. If ORRERY's current internal sequencer is more suitable, extend it and share small proven utilities with KLINGKLANG only where the benefits justify the change.
4. Keep ORRERY as one playable module; standalone engines remain independently deployable. Do not try to call across independently loaded modules unless an existing supported API explicitly permits that.

## 3. Functional scope and architecture

```text
          scene library / user overrides
                       |
        transport + musical timeline + scene state
           |          |           |          |
        chords    bass steps    rhythms    automation
           |          |           |          |
        Eminent    ARP 2600     Mini Pops   FX/noise
           +----------+-----------+----------+
                       |                     |
keys / external MIDI --> independent ARP lead |
                       |                     |
                       +-- mixer + sends ----+
                               |
                       echo / stereo reverb
                               |
                          Dock audio out
```

The five logical layers are STRINGS, BASS, RHYTHM, ATMOSPHERE, and LIVE LEAD. Atmosphere can reuse existing noise/effects or inexpensive modulation; do not add a heavyweight synth just for this. A shared stereo effect chain is preferable to a separate reverb for each part. Lead patch, level, pitch bend, glide and note priority must remain independent of backing transposition.

### MVP user stories

- Select a scene, press PLAY, and hear a complete repeating background with no keys held.
- Play a solo over it; keyboard note-off never stops backing notes.
- Change key, tempo, intensity, or layer levels while playing without hanging notes or clicks.
- Move between musical sections at a predictable boundary, with reverb/echo tails intact where feasible.
- Stop backing without killing live playing. Explicit panic clears all voices and resets relevant MIDI state.
- Save a personal variation and recall it after power cycling. Old presets remain readable.
- Use the existing browser emulator to try and hear the same scenes before deploying to hardware.

## 4. Musical transport and event scheduler

Use one master musical clock for every timed part, including drums, bass, chord changes and automation. Reuse an existing sample-accurate or block-aware scheduler if available. If absent, implement bounded integer/fixed-point timing with fractional carry (no long-term truncation drift). A proposed internal resolution is 96 PPQN, but use the existing tracker resolution when it is adequate. Derive event positions from sample time, not UI polling. Segment a render block around events where supported; otherwise document and test the actual timing granularity.

- Internal tempo default from the scene, editable 40–180 BPM for v1. Store tempo as an integer or fixed-point value consistent with existing code.
- 4/4 in MVP. Sixteenth-note step length is one quarter beat. Support 8/16/32-step bass patterns and 4/8/16-bar scene loops as needed.
- Correctly handle notes crossing the loop boundary, ties, gate percentages, rests, accents and retrigger policy. Maintain explicit note ownership so backing stop does not silence unrelated lead notes.
- At identical timestamps, apply section/chord/root changes before new notes; process old note-offs before replacement note-ons. Document any deliberate legato exceptions.
- Live scene/section changes default to next bar; optional next-loop transition. Show queued versus active state. A second request replaces the pending request predictably.
- Tempo changes preserve musical phase. Key changes affect backing at the next bar, with deliberate release/retrigger behavior. Keep the keyboard chromatic; do not silently transpose live notes.
- External MIDI clock (24 PPQN), Start, Continue and Stop should use the existing host API if supported. Check `HB_F_MIDI_RT` and callback context. Define timeout and fallback: do not switch clocks silently in mid-song; stop or hold according to documented policy and indicate loss of sync. Internal clock remains the default.
- Swing is optional for MVP; if provided, apply it consistently to intended subdivisions without accumulating drift. Do not distort Mini Pops native rhythm timing unless explicitly enabled.
- No allocation, logging, flash writes, blocking locks or unbounded loops in render or realtime callbacks. Transfer UI edits through the existing safe mechanism or bounded queue/snapshot. Document ownership between main loop, audio IRQ and core 1.

## 5. Scene model — arrangements, not only synth patches

A scene is a versioned description of the entire background plus performance defaults. Reuse existing patch IDs and tracker patterns. Proposed conceptual fields (not a required binary ABI):

```c
// Illustrative; adapt to real types and storage conventions.
Scene {
    stable_id, name, schema_version;
    bpm, tonic, mode, beats_per_bar, loop_bars;
    pad_patch_id, bass_patch_id, lead_patch_id;
    chord_events[], bass_patterns[], rhythm_patterns[];
    sections[], automation_lanes[];
    layer_levels[], layer_pan[], layer_sends[], mute_mask;
    effect_settings, performance_macro_defaults;
};
```

Chord events contain duration, relative root, chord quality or explicit intervals, voicing and inversion. Use bounded compact representations and static tables, not heap objects. Factory scene arrays can live in read-only flash. Keep scene descriptions portable and engine-specific parameter mapping in the adapter. A small offline authoring format (JSON or existing song format) and deterministic compiler is desirable, but use the repository's toolchain instead of adding a runtime JSON parser. Reject invalid patch references, excessive event counts, ranges, unsupported rhythm masks and incorrect loop lengths before deployment.

### Chord track

- Hold polyphonic string chords automatically; smooth changes through common-tone retention and bounded voice leading.
- Fit voicings to the actual voice count. For 4 voices use root/third/seventh/extension or omit root if the bass supplies it. Avoid doubling low roots unnecessarily. Never assume a six-voice engine if ORRERY allocates fewer.
- Store note-on state per voice or per chord. Release non-common tones, keep common tones, and apply new notes deterministically. Handle scene stop/transpose safely.
- Set attack/release to create overlap while bounding total voices and avoiding voice stealing artifacts.

### Bass track

Use relative semitone offsets or chord-tone roles. For the proposed demo patterns below `R` means root, `5` means fifth, `8` means octave, `3` means the current chord's third and `7` its appropriate seventh; `-` means rest. Determine pitch from scene tonic + chord root + role and a bounded octave. The chord quality is authoritative (minor third versus major third etc.). Apply gate, accents and glide as patch/step options.

### Drum track

Use existing Mini Pops 7 rhythm combinations and native sound generation. Start it phase-aligned to the transport, support mute without desynchronizing, and preserve native rhythmic feel. Add fill or variation only if the engine supports it safely; if not, use a section-level rhythm-mask change on a bar boundary. Do not generate a generic drum machine in place of Mini Pops. Provide manual quijada/guiro/tambourine triggers if already available and if controls permit.

## 6. Five factory backgrounds (original musical material)

All patterns below are newly specified starting recipes inspired by the era, not transcriptions, stems or claims of exact Jarre settings. BPM and macro values are targets to audition on the real device. Map normalized values to actual parameter ranges; do not assume every knob exists. Use equivalent supported rhythms if labels differ, and document the mapping. Preserve existing 17 setups under their existing IDs; add new IDs.

| Scene | BPM | Key | Chord loop (2 bars per chord unless stated) | Rhythm | Intent |
|---|---:|---|---|---|---|
| 01 Oxygen Clouds | 120 | A minor | Am9 / Fmaj7 / Dm9 / Em7 | Slow Rock + Rock, if supported | Bright phased strings and bouncy bass |
| 02 Ocean Drift | 85 | D minor | Dm9 / Bbmaj7 / Gm7 / Cadd9 | Rumba + Bossa Nova, if supported | Soft, rolling percussion and spacious pad |
| 03 Evening Horizon | 85 | A minor | Am9 / Cmaj7 / Fmaj7 / Em7 | Quiet rhythm or off | Hypnotic sequenced pulse and warm strings |
| 04 Neon Equinox | 125 | E minor | Em7 / Cmaj7 / Gadd9 / Dsus4 (1 bar each) | Audition Rock or driving variation | Energetic moving bass and bright lead |
| 05 Blue Atmosphere | 65 | C minor | Cm9 / Abmaj7 / Fm9 / Gm7 | Off initially | Deep evolving soundscape, no rhythmic dependence |

Suggested 16-step bass roles (sixteenth notes, `!` = accent, lower-case suffixes not needed):

```text
01  R! 5 7 5 | R 5 8 5 | R! 5 7 5 | 3 5 7 5
02  R  - - 5 | - 7 - - | R  - 8 - | 5 - - -
03  R! 5 8 5 | R 5 3 5 | R! 5 8 5 | 7 5 3 5
04  R! R - 8 | R 5 R - | R! R 7 8 | R 5 - 3
05  -  - - - | - - - - | -  - - - | - - - -
```

Gate targets: 01 55%, 02 70%, 03 45%, 04 40%. Scene 05 bass disabled; an optional sparse drone can be introduced as a section. For suspended chords use explicit roles (replace `3` with the fourth where appropriate). For add9 chords without a seventh, resolve `7` to an explicitly chosen scale tone or substitute `5`; do not invent chord tones accidentally. Implement those substitutions in factory data or validated role mapping.

### Suggested mix and effect targets

The numbers are normalized UI intentions (0–100), not direct DSP coefficients. Keep output headroom and tune by ear. A dash means muted/off.

| Scene | Strings | Bass | Drums | Air | Lead | Phaser depth | Echo wet | Reverb wet |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Oxygen Clouds | 75 | 45 | 40 | 10 | 65 | 70 | 30 | 25 |
| Ocean Drift | 85 | 25 | 35 | 25 | 60 | 80 | 35 | 45 |
| Evening Horizon | 85 | 50 | 15 | 20 | 65 | 55 | 35 | 35 |
| Neon Equinox | 60 | 65 | 45 | 10 | 65 | 45 | 25 | 20 |
| Blue Atmosphere | 90 | 0 | 0 | 40 | 60 | 80 | 35 | 50 |

For Eminent: use available string registrations, strong stereo ensemble, slow phaser and a release that overlaps without washing out harmony. Suggested chorus depth 75–90% where supported. Start with moderate brightness and vary per scene. For bass: use available ARP saw/pulse or equivalent, short envelope, moderate-low resonance and filtered high end to leave space for lead. For lead: expressive vibrato, mild glide and echo; verify aftertouch/mod-wheel routing only if supported. Avoid raising resonance or feedback beyond safe bounds.

### Section variations and performance flow

Each scene has INTRO, MAIN, LIFT and OUTRO variants, preferably implemented as parameter/layer overrides referencing one shared progression. Default PLAY starts MAIN for instant gratification; allow INTRO as explicit selection. INTRO fades in pad and air; MAIN adds bass and drums; LIFT opens the filter and raises rhythm energy; OUTRO drops bass/drums and allows tails. All sections loop until the user queues another section; optional automatic progression can be a later feature. Do not introduce a mandatory end after a fixed number of bars.

## 7. Evolution and expressive macros

Implement inexpensive modulation of existing parameters with fixed-point ramps/LFOs, seeded deterministic variation when used, and bounded depths. Avoid abruptly rewriting an entire patch each block. Prefer control-rate updates with smoothing where appropriate. Proposed slow modulation: phaser cycle ~8–20 seconds; filter movement over 4–16 bars; subtle air swell over 8 bars. Audit existing LFOs first. Do not modulate pitch or harmony randomly by default.

Performance macros (map onto available encoders and pages):

- **Motion:** phaser depth/rate and bounded filter movement.
- **Energy:** bass cutoff/accent and rhythm level; never silently change tempo.
- **Space:** echo/reverb send and safe feedback limits; tails survive section changes if compatible.
- **Balance:** backing-versus-lead level, smoothed to avoid clicks.

Respect per-scene baseline parameters; apply macro offsets relative to them, clamp and smooth. Never write macro automation back to flash on every change. Provide a reset-to-scene-defaults action.

## 8. FM-1 user experience

Match the existing ORRERY/Dock navigation rather than inventing physical controls. Verify all real button mappings before implementing. Preserve HOME, host options and emergency behavior. The target is immediate playability with four encoders or the actual available controls.

Conceptual screen (adapt to real screen dimensions/font):

```text
ORRERY    PLAY 085  A min
03 EVENING HORIZON  2:3
MAIN          NEXT: LIFT
STR  BASS  DRUM  AIR  LEAD
 ON   ON    ON    ON   ON
MOTION ENERGY SPACE BAL
```

Pages:

| Page | Controls / information |
|---|---|
| PLAY | Scene, section, tempo, key; active/queued status, bar/beat |
| MIX | Layer select, gain, mute/solo, send; live lead remains independently accessible |
| MOTION | Motion, energy, space, balance |
| CHORD / SEQ | Read-only overview in MVP; edit root/pattern/step gates if feasible via existing tracker |
| SAVE | Save variation, load, reset, confirmation for destructive operations |

Keep frequently used actions within one or two navigation steps. Press PLAY from the selected scene without visiting an editor. If buttons are scarce use the existing page/shift conventions, not new global gestures. Update display only when necessary; no display calls from audio interrupt. LED indication for beat, play and queued section should use existing facilities. Add a one-page quick-start with exact final bindings and an emulator screenshot.

## 9. Audio engineering and real-time safety

- Reuse the existing fixed-point signal format, engine render APIs, and effect buffers. Use sufficiently wide accumulation with explicit saturation at the final conversion; avoid overflow and clipping on simultaneous voices.
- Design gain staging for all layers plus maximum live polyphony and effect feedback. Use a simple low-cost protection stage only if existing mixer policy permits; do not hide bad gain staging behind heavy limiting.
- Smooth levels, mute/unmute, patch parameter moves and filter changes. Drum mute should maintain transport phase. Use short fades at scene boundaries if necessary. Ensure delay-time changes do not click or introduce uncontrolled pitch jumps.
- For core-1 jobs use only the supported `c1_run`/`c1_wait` protocol and existing fallback. No shared mutable DSP state without clear ownership. Verify both cores and safe 1CPU behavior, including deterministic voice reduction if needed. If the full scene cannot run on one core, degrade gracefully and indicate it rather than forcing a crash.
- No uncontrolled noise DC, extreme resonance, feedback or parameter overflows. Add tests for maximum macro values and malformed scene data.
- Track actual code/data/BSS sizes and worst audio cycles per build. Use existing logging/diagnostics outside realtime, never printf in audio code. Optimize measured hotspots before adding features. Share effect buffers and avoid duplicate tables where licensing permits.

## 10. MIDI, persistence and interoperability

Use the existing host MIDI routing and channel conventions. Proposed logical mapping, only if compatible and not conflicting: lead ch1, pad ch2, bass ch3, drums ch10. Internal FM-1 keys route to live lead independently of backing event channels. Document how external controllers select parts and what happens to sustain, pitch bend, aftertouch and CCs. Treat CC123/all-notes-off and panic according to existing host conventions; test lead and backing ownership separately. MIDI output of backing is optional and off by default to avoid feedback loops; no new SysEx protocol unless existing methods cannot support a clear need.

Persist last scene and lightweight preferences in settings. Store user variations in the existing bank mechanism with stable IDs, schema version, size validation, and migration from existing ORRERY presets. Prefer sparse overrides over copying factory DSP data. Preserve old records or report incompatible formats without destructive writes. Save only on explicit action or existing controlled policy; validate writes and recover from interrupted/malformed data. Support existing `.hbk` export/import, including a round-trip test. Use data packs only if the measured binary size requires them; a built-in fallback scene must work if an optional pack is missing.

Future (not MVP): browser/Big Screen scene editor, portable scene files, reuse of engine registry in MeloDock, MIDI clip export, more advanced tracker editor. Do not block MVP on these.

## 11. Implementation sequence and checkpoints

| Phase | Deliverable | Exit condition |
|---|---|---|
| A | Reconnaissance and baseline | Paths, existing features, architecture choice and baseline measured/reported |
| B | Single transport and note ownership | Start/stop/loop tests; original ORRERY presets still work |
| C | Chord + bass + Mini Pops synchronization | One complete scene, independently playable lead, no stuck notes |
| D | Factory scene model and all five scenes | Deterministic factory data, validated patterns, working section queue |
| E | Performance UI, mixer, macro modulation | Real device control map; no clicks or state corruption in scripted tests |
| F | User variation persistence and compatibility | Existing preset migration and backup/restore verified |
| G | Emulator and hardware performance | Audio captures, budgets, stress tests, hardware checklist |
| H | Documentation and packaging | Reproducible `.dock`, catalog metadata, quick start, release notes |

Commit in small logical units; build and run relevant tests after each. Do not begin optional features before C works. Use the existing build and release machinery. Add tests in the existing test layout. If a hardware or toolchain prerequisite is unavailable, complete host-side tests and report the exact blocked commands and manual verification steps rather than claiming success.

## 12. Test plan and definition of done

### Automated tests

- Clock: reference timing at 40, 65, 85, 120, 125 and 180 BPM; internal drift <= one sample relative to ideal fractional timing after 30 minutes if sample-accurate, otherwise explicitly bound event jitter to scheduler granularity and verify no accumulated drift. Test tempo changes and phase continuity.
- Sequencer: note-on/off pairs, ties, rests, gate at loop edge, transposition, chord changes and common tones, chord voice limit, identical-time event ordering, section queue replacement and stop/panic semantics.
- Scene validation: unknown patch, bad rhythm mask, invalid interval, truncated data, excessive counts, invalid version and zero-duration events rejected safely. All five scenes reproducible; existing preset IDs preserved.
- Audio: deterministic render with fixed seed; silence or documented decaying tail after stop; no numeric overflow; no hard clipping in reference renders at default gain; no stuck notes in stress tests. Check parameter ramps and DC. Record stereo WAV where tooling allows, not just screenshots.
- MIDI: lead playing while bass changes root, sustain/panic, external clock start/continue/stop/loss if implemented, no self-echo loop.
- Persistence: explicit save, reboot recall, old preset compatibility, corrupted record rejection and `.hbk` round trip. No changes to another module's bank.
- UI: scripted navigation and screen/LED snapshots in emulator, queued state indication, no host gesture regression, usable FM-1 and SMK-37 mapping if supported.

### Build and emulator (documented starting commands; verify locally)

```sh
python3 tools/hbmod.py modules/orrery   # replace path if checkout differs
./build.sh                            # full build when required
# Inspect the built .dock and module-size report.
python3 tools/dock.py --help
python3 tools/dock.py emu --help
# Use the actual emulator arguments and paths discovered in Phase A.
# Published example form:
# tools/dock.py emu --fwsc build/fm1-dock.fwsc --deploy <module.dock> --ms 6000
```

Use the existing `fm1-live` / browser Try it pipeline and regression tests (including `tests/tryit_test.py` if still applicable). Build target hardware and test the same module artifact in emulator. Save representative 30–60-second captures of each factory scene and transitions if supported. Avoid changing global firmware purely to deliver a module.

### Physical FM-1 acceptance (owner-authorized deployment only)

1. Query device info, free space and largest gap. Back up ORRERY preset banks and record current firmware/module versions. Verify device variant and deploy only the intended module, using established deployment tools. Never force past a flash allocation error.
2. Check original presets, MINIPOPS behavior and all five new scenes. Play immediately from each scene without holding keys, then play live lead with backing running.
3. Change tempo, key, section, mute, solo and macros during performance. Hold/release keys and sustain; verify no stuck notes or audible discontinuities. Exercise external MIDI if enabled.
4. Run each scene for >=5 minutes; run the heaviest scene >=30 minutes with full live polyphony, active effects, rapid controls and display activity. Record worst render load, overruns, crash logs, memory and flash footprint. Target <=70% worst block load and zero overruns/crashes; if load exceeds 70%, optimize or document and obtain owner approval before release. Never accept missed deadlines.
5. Test power-cycle recall and backup/import, 1CPU fallback if safely accessible, switching to other modules and back, and host recovery behavior without intentionally causing destructive faults.
6. Listen through headphones and line output: strings spacious but not harsh, bass intelligible, Mini Pops recognizable, lead sits above backing, stereo coherent, no excessive noise or clipping.

### Musical acceptance

The owner should be able to select a scene and hear a convincing background within ten seconds, play independently over it for five minutes without repetitive glitches or manual chord input, and shift between sparse and full arrangements without stopping. At least one scene should emphasize each of phased strings, native Mini Pops groove, hypnotic analog bass and free ambient soundscape. Tune levels by ear on actual hardware; do not claim exact reproduction of any record.

## 13. Deliverables and final Codex report

- Modified ORRERY implementation and reusable components only where justified.
- Five original factory scenes with INTRO/MAIN/LIFT/OUTRO overrides.
- Automated tests, scene validation and reproducible build instructions.
- Baseline and final resource reports, timing evidence, audio captures where available.
- Updated module catalogue / emulator assets using repository conventions, and quick-start guide with exact button mapping. Do not mark hardware-tested on the basis of emulator results.
- Updated license/attribution information where needed. Keep project license and third-party DSP notices; use original pattern data, no copyrighted song transcriptions or unlicensed recordings.
- Final report: changed files, architecture choice, actual commands and results, resource comparison, known limitations, unperformed tests, manual hardware steps, and next milestone. Provide artifact path for `.dock` and do not claim to have published it unless explicitly authorized and actually done.

## 14. Stretch roadmap after a successful MVP

1. Expand to 20–30 curated original scenes, with distinct chord progressions and rhythms rather than just knob variations.
2. User chord and bass pattern editing with the existing tracker, optional song-chain arrangement and musical fills.
3. Browser/Big Screen scene editor and import/export using the same schema; offline authoring without modifying DSP.
4. Host-independent engine adapters and shared typed parameter registry for eventual MeloDock interoperability, only where this reduces duplication.
5. Additional modulation lanes, tasteful deterministic arrangement variations and external MIDI accompaniment output.

**First action for Codex:** inspect the checkout and write the baseline/architecture note. Then implement the smallest vertical slice: one original scene, synchronized strings + bass + Mini Pops + independent live lead. Build, test and measure it before expanding the rest.
