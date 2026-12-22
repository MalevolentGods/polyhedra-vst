#!/usr/bin/env python3
"""Generates the factory preset bank (FR-008) as src/polyhedra/presets/
FactoryPresets.cpp: >=20 PHDPSET containers across the bowed/blown/struck/
resonant/space categories (SC-005), each validated by the build-time test.

Values follow the module's parameter semantics (contracts/parameters.md);
the ingest mapping for Modulation Speed/Strength is baked into the engine,
so presets store the native 0..1 values.
"""
from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "src" / "polyhedra" / "presets" / "FactoryPresets.cpp"


def encode_body(values: list[float], name: str, category: str, author: str, notes: str) -> bytes:
    out = bytearray()
    out += struct.pack("<I", 1)                      # patchVersion
    out += struct.pack("<I", len(values))            # parameterCount
    for v in values:
        out += struct.pack("<f", v)
    for text in (name, category, author, notes):
        raw = text.encode("utf-8")
        out += struct.pack("<I", len(raw)) + raw
    out += struct.pack("<I", 0)                      # uiBlock
    return bytes(out)


def container(values: list[float], name: str, category: str, author: str, notes: str) -> bytes:
    body = encode_body(values, name, category, author, notes)
    digest = hashlib.sha256(body).digest()[:16]
    out = bytearray(b"PHDPSET\0")
    out += struct.pack("<I", 1)            # formatVersion
    out += struct.pack("<I", 24)           # headerSize (structural; digest follows)
    out += struct.pack("<I", 1)            # bodyVersion
    out += struct.pack("<I", len(body))
    out += digest
    out += body
    return bytes(out)


def v(shape=.5, bow=.8, bowT=.5, blow=0.0, blowM=.2, blowT=.3, strike=.8,
      strikeM=.2, strikeT=.5, sig=.5, geo=.35, bri=.5, damp=.6, pos=.3,
      model=0, coarse=0, modSpeed=.5, modStrength=0.0, space=.5, spaceD=0,
      rdiff=.65, rlp=.5, mode=0):
    return [shape, bow, bowT, 0, blow, blowM, 0, blowT, 0, strike, strikeM, 0,
            strikeT, 0, sig, geo, 0, bri, 0, damp, 0, pos, 0, model, coarse,
            modSpeed, modStrength, space, spaceD, rdiff, rlp, 4, mode, 2,
            0.8, 0.7, 0, 0, 0, 0]


PRESETS: list[tuple[str, str, str, str, list[float]]] = [
    ("Cathedral Bow", "bowed", "Malevolent Gods",
     "Long sustained bowed strings in a vast space",
     v(bow=.9, damp=.25, geo=.2, space=1.6, rdiff=.8, rlp=.8)),
    ("Whisper Bow", "bowed", "Malevolent Gods",
     "Airy close bowed tone",
     v(bow=.6, bowT=.2, damp=.5, bri=.7, space=.4)),
    ("Cello Descant", "bowed", "Malevolent Gods",
     "Dark bowed mid-register",
     v(bow=.85, bowT=.35, geo=.45, damp=.45, bri=.35, space=.9)),
    ("Glass Bowing", "bowed", "Malevolent Gods",
     "Bright bowed glass",
     v(bow=.75, bowT=.8, geo=.15, damp=.35, bri=.9, pos=.6, space=1.2)),
    ("Breath Flute", "blown", "Malevolent Gods",
     "Soft flute-like blowing",
     v(bow=0.0, blow=.7, blowT=.3, blowM=.4, damp=.45, geo=.3, space=.8)),
    ("Tornado", "blown", "Malevolent Gods",
     "Aggressive turbulent blowing",
     v(bow=0.0, blow=1.0, blowT=.85, blowM=.7, damp=.3, geo=.6, bri=.8, space=1.1)),
    ("Cavern Wind", "blown", "Malevolent Gods",
     "Slow wind through a cavern",
     v(bow=0.0, blow=.55, blowT=.15, blowM=.6, damp=.2, geo=.25, space=.95, rlp=.9)),
    ("Pan Pipes", "blown", "Malevolent Gods",
     "Hollow pipe breath",
     v(bow=0.0, blow=.65, blowT=.45, blowM=.5, damp=.5, geo=.5, pos=.7, space=.7)),
    ("Mallet Forest", "struck", "Malevolent Gods",
     "Wooden mallets on resonant bars",
     v(bow=0.0, strike=.9, strikeT=.4, geo=.4, damp=.35, space=1.0)),
    ("Glass Strike", "struck", "Malevolent Gods",
     "Struck crystal",
     v(bow=0.0, strike=.85, strikeT=.85, strikeM=.6, geo=.2, damp=.3, bri=.95, space=1.3)),
    ("Iron Bells", "struck", "Malevolent Gods",
     "Dark metallic bell strikes",
     v(bow=0.0, strike=.8, strikeT=.7, strikeM=.8, geo=.1, damp=.25, pos=.8, space=1.5)),
    ("Felt Piano", "struck", "Malevolent Gods",
     "Felt-piano style strikes",
     v(bow=0.0, strike=.75, strikeT=.25, geo=.55, damp=.55, bri=.4, space=.6)),
    ("Drum Kit Echo", "struck", "Malevolent Gods",
     "Percussive kit with space",
     v(bow=0.0, strike=.95, strikeT=.5, strikeM=.9, geo=.7, damp=.4, space=1.4)),
    ("Modal Choir", "resonant", "Malevolent Gods",
     "Vowel-like modal resonance",
     v(bow=.5, strike=.4, geo=.5, bri=.45, damp=.5, pos=.35, space=1.1)),
    ("String Theory", "resonant", "Malevolent Gods",
     "Sympathetic string model",
     v(bow=.6, strike=.3, model=1, geo=.6, damp=.4, bri=.55, space=.9)),
    ("Duet Strings", "resonant", "Malevolent Gods",
     "Five-string chord model",
     v(bow=.65, strike=.35, model=2, geo=.65, damp=.45, pos=.5, space=1.0)),
    ("Frozen Hall", "space", "Malevolent Gods",
     "Raise Space to 1.75 to freeze the wash",
     v(bow=.4, strike=.2, space=1.0, rdiff=.9, rlp=1.0)),
    ("Ghost Cathedral", "space", "Malevolent Gods",
     "Deep cathedral reverb",
     v(bow=.5, strike=.3, space=1.7, rdiff=.85, rlp=.85)),
    ("Ambient Bed", "space", "Malevolent Gods",
     "Soft ambient pad bed",
     v(bow=.45, strike=.25, space=1.45, rdiff=.7, rlp=.7)),
    ("Stem Cell", "resonant", "Malevolent Gods",
     "Tight percussive modal cell",
     v(bow=.3, strike=.6, geo=.8, damp=.7, bri=.6, pos=.2, space=.3)),
    ("Alternate Omen", "resonant", "Malevolent Gods",
     "The easter-egg alternate voice",
     v(bow=.5, strike=.4, space=1.0, mode=1)),
]


def main() -> int:
    if len(PRESETS) < 20:
        print("generate-factory-presets: need >=20 presets", file=sys.stderr)
        return 1
    parts = [
        "// SPDX-License-Identifier: AGPL-3.0-only",
        "// Factory preset resources (FR-008). GENERATED by",
        "// scripts/generate-factory-presets.py — do not edit by hand.",
        '#include "polyhedra/presets/FactoryPresets.h"',
        "",
        "namespace polyhedra::presets {",
        "namespace {",
        "struct Entry { const char* name; const char* category; const char* author;",
        "               const char* notes; std::string bytes; };",
        "",
    ]
    for index, (name, category, author, notes, values) in enumerate(PRESETS):
        data = container(values, name, category, author, notes)
        hex_bytes = ", ".join(f"0x{b:02x}" for b in data)
        parts.append(f"const unsigned char kData{index}[] = {{{hex_bytes}}};")
    parts.append("")
    parts.append("const std::vector<FactoryPreset>& presetTable() {")
    parts.append("  static const std::vector<FactoryPreset> kBank = [] {")
    parts.append("    std::vector<FactoryPreset> bank;")
    for index, (name, category, author, notes, values) in enumerate(PRESETS):
        c_name = name.replace('"', '\"')
        c_cat = category.replace('"', '\"')
        c_author = author.replace('"', '\"')
        c_notes = notes.replace('"', '\"')
        parts.append(f'    bank.push_back({{"{c_name}", "{c_cat}", "{c_author}", "{c_notes}",')
        parts.append(f'        std::string(reinterpret_cast<const char*>(kData{index}), sizeof(kData{index}))}});')
    parts.append("    return bank;")
    parts.append("  }();")
    parts.append("  return kBank;")
    parts.append("}")
    parts.append("")
    parts.append("}  // namespace (anonymous)")
    parts.append("")
    parts.append("const std::vector<FactoryPreset>& factoryPresets() { return presetTable(); }")
    parts.append("")
    parts.append("bool factoryPresetsContain(const std::string& name) {")
    parts.append("  for (const auto& preset : presetTable()) {")
    parts.append("    if (preset.name == name) return true;")
    parts.append("  }")
    parts.append("  return false;")
    parts.append("}")
    parts.append("")
    parts.append("}  // namespace polyhedra::presets")
    OUT.write_text("\n".join(parts) + "\n")
    print(f"generate-factory-presets: wrote {len(PRESETS)} presets → {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
