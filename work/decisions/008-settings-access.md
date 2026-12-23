# 008 — Settings access: a parameter inside a sound, with no instance (API 3)

Task: M4-01 (revision for the owner's "can we adjust all the effects"). Owner: claude. Status: proposed for review.
Date: 2026-12-22. Amends decisions 002 and 005's descriptor contract. Parameter IDs, settings versions, payloads,
the project layout, HB_ABI and DSP do not change.

## Problem

A knob on the panel changes one parameter: echo feedback, the effects box's DECAY, the 2600's cutoff. The project
keeps sounds and effect settings as the descriptors' opaque payloads (decision 002), so the editor needs that
parameter's value in a payload and the payload with it changed. Decision 005 gave current-value readback from a
live instance, which runs in audio's context. The other generic route, a scratch instance on the main loop, costs
the largest state: the echo's 24.6 KiB, the reverb's 19.6 KiB, the Synthex's 18.1 KiB. The module has about 73 KiB
of RAM free (bss 205,532 of 278,528 B), so that route is too dear. Decoding payloads in the editor would put
engine knowledge where decision 005 forbids it.

## Decision

`MD_API_VERSION` 3. Both descriptor types get two optional, pure callbacks:

```c
int (*settings_get)(const uint8_t *src, uint32_t bytes, md_param_id_t id, int32_t *value);
int (*settings_set)(uint8_t *dst, uint32_t bytes, md_param_id_t id, int32_t value);
```

The adapter owns its payload format (encode, apply), so it also says where each parameter sits in it. **The rule:
writing parameter p = v into a payload must leave it exactly as an engine playing that payload is left by the
PARAM event p = v.** The Ensemble's PRESET event loads the preset (ens_load), which brings its ATTACK, RELEASE,
ENS and TONE, so its settings_set writes those bytes too (found in review, B1). The pump replays a difference as
parameters in descriptor order, so a parameter that loads others must come before them (PRESET is the first). NULL means
not offered: md_edit_param refuses with UNSUPPORTED (the fakes stay NULL). A declared parameter the payload does not
hold is NOT_FOUND. That is a live control: the effects box's KIT SOUND, which chooses the kit sound held now, and
the 2600's pitch wheel if it were a parameter. Checked wrappers: `md_sound_param_get` / `md_sound_param_set` and
`md_effect_settings_get` / `md_effect_settings_set`. They validate the payload (and its version) first, check
range and read-only, write into a copy, validate the result, and only then copy it back (a backend that writes an
invalid payload is MD_ERR_STATE and changes nothing). The limit is 256 bytes (`MD_SETTINGS_EDIT_MAX`); the longest
payload now is the 2600's 36.

Every shipped processor offers it: ARP 2600 (its field table), Eminent (bytes 0..5 and 7), Ensemble, Harmonic,
MiniPops and Synthex (a byte a parameter, `MD_ADAPTER_BYTE_ACCESS`), the effects box (its encode order; WIND,
WIND COLOUR and SPREAD need the 18- and 19-byte payloads, as apply reads them), and echo, reverb, filter and phaser
(two bytes a parameter, `fx_settings_param` / `fx_settings_store`).

## How the editor uses it

`md_edit_param(e, track, target, value)` takes decision 002's namespaced target: the track's instrument, its two
inserts, its mixer, or the echo, reverb and master filter. It rewrites the stored payload and is one gesture per
parameter. Publication diffs the payloads: when the parameters explain the whole difference (writing them into the
old payload gives the new one, byte for byte), audio gets those parameters (`md_session_param`, which also moves the
session's base under any lock). Otherwise, as for the effects box's seed bytes, it gets the whole sound. An undo of
a knob is sent the same way. md_edit_sound, md_edit_instrument and md_edit_effect replace whole, and are sent
whole.

## Evidence

After review: test_event_path compares the event path with the stored path for all 828 parameters (0 mismatches;
before the fix there were 67, all Ensemble PRESET), and replays 262 preset-to-preset changes as parameters in
descriptor order.

tests/native/settings_access_test.c checks every preset of every instrument and the defaults of every effect: 828
parameters. For each one, the payload's value equals the engine's readback after applying that payload. A written
value loads back exactly, with every other parameter unchanged. Out of range is refused, with the payload left
untouched. Also checked: the 13 KIT SOUND live controls, no-access and read-only refusals, an invalid payload, and
the short effects-box payload. tests/native/edit_test.c test_params and test_session_publication show a knob turn
and its undo reaching a real session as a parameter with no sound reload, and an echo parameter reaching the
session's echo bus.
