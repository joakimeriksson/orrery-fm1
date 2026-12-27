# ARGO STAGE for SMK-37 Pro

A separate fm1-dock module for rehearsing a fixed backing while playing the CS-80 Blade Lead across the keyboard. Existing ARGO scenes and banks stay in ARGO. The default build plays a short single-note sound check. Music and recordings stay local.

## Rehearsal

Use **<** and **>** for sections. The first entry plays the entire arrangement. Other entries stop at the next section or the end. **SEQ PLAY** starts with four clicks or stops playback. **SEQ** toggles repeat. A section change during playback restarts the count. Repeats continue without another count. The screen counts down in beats and then shows lead bars and beats. Optional guide labels replace the bar caption.

**FADER BANK** cycles the four rows. Use faders 1–4 for absolute levels or K5–K8 for relative adjustments without jumping to the fader position. BT saves levels to this module's settings. The first four bottom pads toggle temporary mutes in the current row. The top pads bend the lead. Set Dock PADS to NOTES for both functions. The pitch and modulation wheels control bend and pressure.

| Bank | 1 | 2 | 3 | 4 |
| --- | --- | --- | --- | --- |
| MAIN | Live lead | Strings | Sequenced bass | Held bass |
| KIT | Drums | Snare | Tick | Pitched rolls |
| SKY | Bells | Sweeps | Air | Reeds |
| FX | Lead echo send | Hall return | Backing echo send | Backing level |

A silent part may have no events in the selected section. Mutes fade over several blocks and effect tails decay naturally.

## Building

From a checkout of this branch, point HB_MOUNT at the checkout root and run the Dock builder from its directory.

```sh
export HB_MOUNT="$PWD"
cd "$DOCK"
./build.sh --board smk37 --only --modules "$HB_MOUNT/stage"
```

For a private build place a trusted local C header at stage/track.h. The compiler selects it instead of calibration.h. Use the same array names and types as the calibration fixture. This is a compile-time interface. Never compile an untrusted header.

- TEMPO is quarter notes per minute. STEPS and LEAD use zero-based sixteenths. Keep the song under 6,000 steps. Section zero starts at zero. Section one anchors the bass pattern. Keep subsequent section offsets ascending and supply one short title per entry.
- bassline contains one key per tick, with zero for a rest. Use MIDI keys 36–96. Chord rows hold up to five notes until changed. Drum rows use tick, frequency in Hz and amplitude.
- Sorted hit and sweep times use 44.1 kHz frames. Phase increments use a full turn of 2^32. Up to 16 ringing modes share a pool. Sweep knots run 2,048 frames apart, with zero amplitude closing a gesture.
- Bass tables use two 512-point signed waveforms and 200-point Q12 envelopes. Optional GUIDE selects a guide array of text labels indexed by sixteenth from LEAD.

Run the native check from the checkout root with DOCK pointing to fm1-dock. Run the binary in a scratch directory because it writes check.raw.

```sh
cc -std=c11 -O2 -fsanitize=address,undefined -fno-sanitize-recover=all \
  -I"$DOCK/firmware/dock" -I. -Iengines -idirafter module -x c stage/test.inc \
  instruments/cs80.c core/instrument.c core/effect.c effects/reverb.c effects/echo.c -o /tmp/stage-test
(cd "$(mktemp -d)" && /tmp/stage-test)
```
