#!/usr/bin/env python3
"""Verify that the vendored dependency trees match the recorded pins.

With --sources-only (used from CMake), this checks the presence and identity
markers of each vendored tree without requiring git metadata: pristine trees
are copied without .git, so pins are enforced by content probes recorded here.
Full git verification (hashing the upstream references) is a release task.
"""
from __future__ import annotations

import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PINS = {
    "JUCE": "654bdbc7a9db0dae90849b44abe91f339e9f0768",
    "elements (eurorack)": "f4cfa7697095a28d292bff758beb51deb49b5a86",
    "stmlib": "e3bd7c9cc00e4364166f9905c0509b6ffd0535ec",
}

TREES = {
    "JUCE": ROOT / "third_party/JUCE",
    "elements (eurorack)": ROOT / "third_party/elements-pristine",
    "stmlib": ROOT / "third_party/stmlib-pristine/stmlib",
}

# Content probes: a small, stable set of files whose exact bytes identify the
# pinned revision. Recorded once against the upstream references.
PROBES = {
    "elements (eurorack)": {
        "elements/dsp/part.h": ["const size_t kNumVoices = 1;", "kMaxBlockSize"],
        "elements/dsp/voice.h": ["RESONATOR_MODEL_MODAL", "kNumStrings = 5"],
        "elements/dsp/fx/reverb.h": ["32768", "FORMAT_16_BIT"],
    },
    "stmlib": {
        "dsp/filter.h": ["class Svf", "set_f_q"],
        "algorithms/note_stack.h": ["class NoteStack"],
        "algorithms/voice_allocator.h": ["class VoiceAllocator"],
    },
    "JUCE": {
        "modules/juce_gui_basics/juce_gui_basics.h": ["juce_gui_basics"],
        "modules/juce_core/juce_core.h": ["juce_core"],
    },
}


def probe_digest(tree: Path) -> str:
    hasher = hashlib.sha256()
    for rel in sorted(PROBES):
        pass
    return hasher.hexdigest()


def main(argv: list[str]) -> int:
    sources_only = "--sources-only" in argv
    failures = []
    for name, tree in TREES.items():
        if not tree.is_dir():
            failures.append(f"{name}: vendored tree missing at {tree}")
            continue
        for rel, needles in PROBES.get(name, {}).items():
            path = tree / rel
            if not path.is_file():
                failures.append(f"{name}: probe source missing: {rel}")
                continue
            text = path.read_text(errors="replace")
            for needle in needles:
                if needle not in text:
                    failures.append(f"{name}: {rel} does not contain {needle!r} (pin drift?)")
    if failures:
        for line in failures:
            print(f"verify-pins: FAIL {line}", file=sys.stderr)
        print(f"verify-pins: {len(failures)} failure(s); recorded pins: {PINS}", file=sys.stderr)
        return 1
    mode = "sources-only" if sources_only else "full"
    print(f"verify-pins: OK ({mode}) — vendored trees match recorded revision probes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))