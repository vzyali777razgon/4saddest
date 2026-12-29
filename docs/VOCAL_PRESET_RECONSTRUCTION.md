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
- Existing modules include SadTune, SadEQ, SadChEQ, SadComp, SadSat, SadAir, SadDeEss, SadLimiter, SadDoubler, SadDelay, SadReverb, SadStereo and modulation effects.
- SadNoise's gate now exposes attack, release, hold and hysteresis rather than hard-coding all gate timing; each reference preset has its own estimated timing values.
- Existing SadEQ exposes only three bands (low shelf, one bell, high shelf); SadChEQ exposes HPF, low shelf, two bells and high shelf.
- SadComp provides Clean/FET/Opto modes, threshold, ratio, attack, release, makeup and wet mix.
- SadSat provides Tape/Tube/Solid/Rage modes, drive, tone, output and mix.
- SadDeEss provides Split/Wide modes, amount, frequency and mix.
- SadReverb provides Room/Plate/Chamber/Hall types, size, decay, pre-delay, cuts, modulation, mix and ducking.
- SadDoubler provides 2/4 voices, detune, delay, width and mix.
- There is currently no independent send/return bus or parallel compressor path in Rack.
- A first draft of all nine reference-named factory presets has now been added in `Source/Presets.h` (commit `ff7bcd0`). They use existing 4SAD modules and distinct chains/parameter sets; they are estimated starting points, not measured copies of the original sessions.
- The current Rack remains a serial module chain. This task does not require recreating the original DAW send routing: the goal is to build dedicated 4SAD DSP modules whose processing character approximates the named plugin roles.

## Required engineering work

1. Continue implementing missing plugin-role DSP as real processors, not renamed generic effects: improve the existing gate into a controllable expander where needed, add frequency-selective or multiband saturation, and extend the current harmonic exciter / EQ only where reference analysis shows a concrete gap.
2. Improve existing compressor, de-esser, pitch correction, doubler, delay and reverb only where reference analysis shows a concrete gap.
3. Keep all processing real-time safe: no audio-thread allocations, blocking locks or parameter-dependent buffer resizing.
4. Expose every new control through APVTS and preserve host state / .sadpreset round-trips.
5. Refine all nine presets together as modules become available; don't optimize one reference while leaving the other eight generic.
6. Validate build, state round-trip, latency, mono/stereo behavior, and audio-thread safety. Render and listen before claiming sound-quality validation.

## Acceptance criteria

- Nine separately named presets with distinct module orders and parameter values (first draft committed; refinement and validation remain).
- No unsupported claim that the original third-party plugin knob values are known.
- The serial rack is described honestly; internal wet-return-style modules are not claimed to reproduce the original DAW's parallel send routing.
- All preset parameters survive save/load and DAW state restore.
- Build and runtime validation are reported separately; do not claim audio validation without rendering and listening to test material.

## Copyright notice

© SADWORLDWIDE 2026  
ALL RIGHTS RESERVED — EVEN AFTER DEATH.  
UNAUTHORIZED USE WILL BE HAUNTED.  
NO REPRODUCTION, NO RESURRECTION, NO MERCY.  
STAY DEAD. STAY ORIGINAL.
