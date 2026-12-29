#!/usr/bin/env python3
"""Static guard for 4SAD factory presets: module IDs, parameter IDs and ranges.

This does not claim to validate audio quality. It catches broken preset data
before the JUCE plugin is built.
"""
from __future__ import annotations

import ast
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Source"
PRESETS = SOURCE / "Presets.h"
THEME = SOURCE / "UI" / "Theme.h"
PANEL = SOURCE / "UI" / "Panel.h"
MODULE_FILES = [
    SOURCE / "Modules" / "ToneModules.h",
    SOURCE / "Modules" / "SpaceModules.h",
    SOURCE / "Modules" / "PitchModules.h",
    SOURCE / "Modules" / "Rack.h",
]

def fail(message: str) -> None:
    print(f"PRESET VALIDATION ERROR: {message}", file=sys.stderr)
    raise SystemExit(1)

def parse_presets(text: str):
    # FactoryPreset initializers use adjacent C++ string literals for values.
    pattern = re.compile(
        r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*((?:"(?:\\.|[^"\\])*"\s*)*)\}',
        re.S,
    )
    found = []
    for name, order, literals in pattern.findall(text):
        values = "".join(ast.literal_eval(x) for x in re.findall(r'"(?:\\.|[^"\\])*"', literals))
        found.append((name, order.split(","), values))
    return found

def parameter_schema(texts):
    schema = {}
    for text in texts:
        # Float parameter IDs and numeric min/max bounds.
        for m in re.finditer(
            r'addFloat\s*\(\s*l\s*,\s*"([^"]+)"\s*,\s*"[^"]*"\s*,\s*'
            r'(-?\d+(?:\.\d*)?)f?\s*,\s*(-?\d+(?:\.\d*)?)f?',
            text,
        ):
            schema[m.group(1)] = (float(m.group(2)), float(m.group(3)))
        # Choice IDs and the number of legal zero-based indices.
        for m in re.finditer(
            r'addChoice\s*\(\s*l\s*,\s*"([^"]+)"\s*,\s*"[^"]*"\s*,\s*\{\s*([^}]*)\}',
            text, re.S,
        ):
            count = len(re.findall(r'"[^"]*"', m.group(2)))
            schema[m.group(1)] = (0.0, float(max(0, count - 1)))
        # Parameters generated from each modulation module's getId().
        if 'i + "_rate"' in text:
            for module_id in ("chorus", "flanger", "flangus"):
                schema[module_id + "_rate"] = (0.05, 5.0)
                schema[module_id + "_depth"] = (0.0, 100.0)
                schema[module_id + "_mix"] = (0.0, 100.0)
    # Tune note toggles are generated in a loop.
    for note in range(12):
        schema[f"tune_n{note}"] = (0.0, 1.0)
    return schema

def main():
    preset_text = PRESETS.read_text(encoding="utf-8")
    presets = parse_presets(preset_text)
    if len(presets) != 10 or presets[0][0] != "Init":
        fail(f"expected Init + 9 factory presets, found {len(presets)} entries")
    module_texts = [p.read_text(encoding="utf-8") for p in MODULE_FILES]
    schema = parameter_schema(module_texts)
    module_ids = set(re.findall(r'add<Sad\w+>\s*\(\s*\)', module_texts[-1]))
    # Rack's concrete module IDs are the stable IDs passed to Module's ctor.
    module_ids = set(re.findall(r'Module\s*\(\s*"[^"]+"\s*,\s*"([^"]+)"', "\n".join(module_texts)))
    module_ids.update(("chorus", "flanger", "flangus"))
    theme_text = THEME.read_text(encoding="utf-8")
    panel_text = PANEL.read_text(encoding="utf-8")
    skin_ids = set(re.findall(r'\{\s*"([^"]+)"\s*,\s*"[^"]+"\s*,\s*"[^"]+"', theme_text))
    panel_ids = set(re.findall(r'id\s*==\s*"([^"]+)"', panel_text))
    errors = []
    for module_id in sorted(module_ids):
        if module_id not in skin_ids:
            errors.append(f"module {module_id}: missing UI skin")
        if module_id not in panel_ids:
            errors.append(f"module {module_id}: missing UI panel controls")
    for name, order, value_text in presets:
        unknown_modules = sorted(set(order) - module_ids)
        if unknown_modules:
            errors.append(f"{name}: unknown modules {unknown_modules}")
        if len(order) != len(set(order)):
            errors.append(f"{name}: duplicate module in chain")
        seen_parameters = set()
        for pair in filter(None, value_text.split(";")):
            if "=" not in pair:
                errors.append(f"{name}: malformed parameter token {pair!r}")
                continue
            key, raw = pair.split("=", 1)
            if key in seen_parameters:
                errors.append(f"{name}: duplicate parameter {key}")
                continue
            seen_parameters.add(key)
            if key not in schema:
                errors.append(f"{name}: unknown parameter {key}")
                continue
            try:
                value = float(raw)
            except ValueError:
                errors.append(f"{name}: non-numeric value for {key}: {raw!r}")
                continue
            lo, hi = schema[key]
            if not lo <= value <= hi:
                errors.append(f"{name}: {key}={value} outside [{lo}, {hi}]")
        if name != "Init":
            required_gate = {"noise_thresh", "noise_reduce", "noise_attack", "noise_release", "noise_hold", "noise_hysteresis"}
            missing_gate = sorted(required_gate - seen_parameters)
            if missing_gate:
                errors.append(f"{name}: missing reference-specific gate controls {missing_gate}")
            if "air" in order:
                required_air = {"air_amount", "air_freq", "air_drive", "air_mix"}
                missing_air = sorted(required_air - seen_parameters)
                if missing_air:
                    errors.append(f"{name}: missing AIR controls {missing_air}")
    if errors:
        for error in errors:
            print(error, file=sys.stderr)
        raise SystemExit(1)
    print(f"Validated {len(presets) - 1} factory presets (plus Init): module IDs, unique parameter IDs and ranges OK.")

if __name__ == "__main__":
    main()
