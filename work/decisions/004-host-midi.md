# 004 — Host MIDI timing: what ORRERY takes from the Dock (M6-01)

Status: accepted, scope A: the Dock's MIDI clock as it is (owner, 2026-12-25; proposed by claude, 2026-12-23). M6-02
builds on it.

## What the Dock already gives a module

The Dock as released (v1.0.0 onward, commit 7c67655 "MIDI clock and transport reach the module on time, from the TRS
jack too"; read on fm1-dock main at 2358f4f = v1.1.3-25, 2026-12-19) already does most of what M6-01 asked the host
for:

| Need | Dock today | Where |
| --- | --- | --- |
| F8 clock, FA start, FB continue, FC stop on time | Taken in TIMER5 from USB, BLE and the TRS/DIN jack into `rt_q` (64 bytes); handed to `midi(st, 0, 0)` in the audio interrupt just before `render()`, if the module sets `HB_F_MIDI_RT` (16). At most one block (256 frames, 5.3 ms) late. | `firmware/src/dock.c` `rt_in`, `app_audio`; `hb_module.h` `HB_F_MIDI_RT` |
| Real-time bytes inside other messages | The DIN parser takes bytes >= F8 anywhere, between a message's data bytes too, and leaves running status alone. | `dock.c` din_pull / din_get |
| Running status | The DIN parser keeps a status byte for its data bytes; system common and SysEx end it. USB-MIDI packets carry their status. BLE-MIDI's running status is decoded in the BLE stack. | `dock.c` `din.st`; `src/ble/ble_midi.c` |
| Old behaviour | Without `HB_F_MIDI_RT` the same bytes go to `rt_late` and reach `midi()` from the main loop, between screen frames: late and in bursts (ATEK303's 16ths came every ~177 ms instead of 125). | `dock.c` `rt_late` |
| MIDI out | `host->midi_send(st, d1, d2)`, to USB, BLE and the SMK-37's TRS jack. | `hb_module.h` |
| Capacity | 64 real-time bytes between two blocks. A block at 240 BPM holds at most 0.5 clock pulses, so the queue never fills from clock; when it is full, a byte is dropped (`rt_in` checks `rt_w - rt_r < RTQ`). | `dock.c` `rt_in` |

## What it does not give

1. **F2, song position pointer.** The DIN parser ends running status on it and drops its two data bytes. USB's goes to the
   ordinary ring and reaches `midi()` from the main loop, if at all. It is not on the real-time path anywhere.
2. **The source.** The host knows whether a byte came from USB, BLE or the jack (`from` = 1, 2, 3 in its main loop), but
   `midi()` gets no source. Two clocks at once (a DAW over USB and a drum machine on the jack) would mix.
3. **A time inside the block.** A byte arrives "before this block", not "at frame k". Pulses are jittered by up to one
   block (5.3 ms).
4. **A deadline for MIDI out.** `midi_send` sends now. Clock ORRERY sends out lands where the block is computed, not where
   it sounds.

## Proposal

- **ORRERY uses what is there.** M6-02 sets `HB_F_MIDI_RT` and follows F8/FA/FB/FC in `midi()`. Jitter is removed in the
  module, not the host. ORRERY steps on its own transport (`core/transport.c`); clock only steers its tempo and phase,
  through a phase-locked loop averaged over pulses, so a pulse one block late moves no step. The plan's rule stands: one
  MIDI clock pulse is four internal ticks.
- **One clock source at a time.** Without a source tag, ORRERY follows whatever clock comes. Two at once is a setup
  mistake. The manual says so.
- **No F2.** Continue (FB) resumes where ORRERY stopped, not at a DAW's song position. This is documented as a limit.
- **MIDI clock out** is sent from the block, at most one block early or late, measured against the audio. The deadline
  queue waits for a host that needs it.
- **Old hosts:** a Dock before v1.0.0 ignores the flag and sends clock from the main loop, in bursts. ORRERY states no
  minimum Dock version today (checked module.cfg, README, MANUAL). The PLL still holds the tempo there, only coarsely.
  The manual will name v1.0.0 as the first Dock that follows clock well.
- **Header:** fm1-harbor-proc's copy of `hb_module.h` (orrery-engines, the build ORRERY uses) predates the flag. ORRERY
  defines `HB_F_MIDI_RT` as 16 when the header does not, the same bit as the Dock's.

## Left for the owner

M6-01's acceptance asks for separate fm1-harbor work: source-tagged, timestamped input, F2, and a deadline queue for
output, with byte-level host tests. This proposal does none of that, because the released Dock is good enough for
following one clock. Choose one:

- **A. Accept this scope.** M6-01 is this decision plus the module-side tests in M6-02. Source tags, F2 and timestamps
  become a later Dock feature.
- **B. Do the host work.** That is a change and a PR in fm1-dock (another repository, with its own sessions working in it).
  It needs approval to write there.
