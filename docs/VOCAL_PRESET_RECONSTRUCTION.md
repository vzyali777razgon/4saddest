# Vocal reference reconstruction — engineering notes

## Scope

Build nine independent factory presets for the supplied references:

1. Паранойя — ALASKA PUFFER
2. Тёмный принц — PROJECT_1
3. MADK1D — Так похуй
4. 3UMPH, DOPE17 — Чёрный шёлк
5. LUCY BEDROQUE — JUSTIN BIEBER 2010
6. SLAYR — BRAND NEW
7. 3UMPH — Призрак оперы
8. CARDINPARIS — Красивое
9. КОРОЛЕВСКИЙ XVII — DE JURE

The presets must be distinct, reference-specific reconstructions, not genre templates.

## Evidence policy

- Confirmed: plugin names and routing explicitly supplied by the user.
- Measured: values extracted from audio or project data.
- Estimated: values selected by ear / comparative analysis where original project values are unavailable.
- Unknown: original plugin settings that cannot be inferred uniquely from a mastered stereo mix.

Never label estimated values as original session values. A finished stereo master is not sufficient to uniquely identify the original plugins, settings, or routing.

## Confirmed Паранойя routing clues

User-provided main vocal insert chain, in order:

1. Auto-Tune Pro
2. FabFilter Pro-G
3. FabFilter Saturn 2
4. The Glue
5. Fresh Air
6. SSL EQ
7. Fruity Limiter
8. Doubler2 Stereo
9. FabFilter Pro-DS
10. FabFilter Pro-Q 3

User also reports two parallel sends:
- CLA-76 parallel compression
- ValhallaRoom reverb

A separate screenshot description mentioned ValhallaDelay in an insert slot. Treat it as a separate possible delay insert, not as ValhallaRoom.

## Current 4SAD implementation findings

- The rack is a single serial chain (`Rack::process` iterates the live module IDs).
- Existing modules include SadTune, SadEQ, SadChEQ, SadComp, SadSat, SadDeEss, SadLimiter, SadDoubler, SadDelay, SadReverb, SadStereo and modulation effects.
- Existing SadEQ exposes only three bands (low shelf, one bell, high shelf); SadChEQ exposes HPF, low shelf, two bells and high shelf.
- SadComp provides Clean/FET/Opto modes, threshold, ratio, attack, release, makeup and wet mix.
- SadSat provides Tape/Tube/Solid/Rage modes, drive, tone, output and mix.
- SadDeEss provides Split/Wide modes, amount, frequency and mix.
- SadReverb provides Room/Plate/Chamber/Hall types, size, decay, pre-delay, cuts, modulation, mix and ducking.
- SadDoubler provides 2/4 voices, detune, delay, width and mix.
- There is currently no independent send/return bus or parallel compressor path in Rack.
- Existing factory presets are broad starter presets and do not yet encode the nine reference reconstructions.

## Required engineering work

1. Add parallel send/return processing with independent wet level and stable real-time behavior. The audio thread must not allocate or block.
2. Allow dedicated parallel compressor and reverb instances without reusing serial module state.
3. Preserve dry/wet alignment and account for latency in plugin-reported latency and bypass.
4. Serialize new controls through APVTS so host state and .sadpreset files restore correctly.
5. Add reference-specific factory preset entries only after the required controls exist.
6. Validate build, state round-trip, latency, mono/stereo behavior, and audio-thread safety.

## Acceptance criteria

- Nine separately named presets with distinct module orders and parameter values.
- No unsupported claim that the original third-party plugin knob values are known.
- Parallel sends behave as actual parallel paths, not as serial insert substitutes.
- All preset parameters survive save/load and DAW state restore.
- Build and runtime validation are reported separately; do not claim audio validation without rendering and listening to test material.

## Copyright notice

© SADWORLDWIDE 2026  
ALL RIGHTS RESERVED — EVEN AFTER DEATH.  
UNAUTHORIZED USE WILL BE HAUNTED.  
NO REPRODUCTION, NO RESURRECTION, NO MERCY.  
STAY DEAD. STAY ORIGINAL.
