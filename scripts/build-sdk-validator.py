#!/usr/bin/env python3
"""VST3 validator gate (constitution gate 5): runs the plugin through the
OpenStudio SDK scan/qualification probe (22 checks incl. editor, state
round-trip, per-rate processing) and reports pass/fail.

Usage: python3 scripts/build-sdk-validator.py [path/to/Polyhedra.vst3]
"""
import subprocess, sys, os, tempfile
from pathlib import Path
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parent.parent
BUNDLE = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "dev" / "Polyhedra.vst3"
OPENSTUDIO = Path("/Applications/OpenStudio.app/Contents/MacOS/OpenStudio")


def main() -> int:
    if not BUNDLE.exists():
        print(f"validator: {BUNDLE} missing", file=sys.stderr)
        return 1
    if not OPENSTUDIO.exists():
        print("validator: OpenStudio not installed — validator gate skipped (CI runs it)", file=sys.stderr)
        return 0
    with tempfile.TemporaryDirectory() as tmp:
        home = Path(tmp) / "profile"
        home.mkdir()
        env = dict(os.environ, HOME=str(home))
        report = Path(tmp) / "scan.xml"
        subprocess.run(
            [str(OPENSTUDIO), "--plugin-scan-probe-headless", str(BUNDLE),
             "--plugin-format", "VST3", "--plugin-qualify", "--plugin-editor-check",
             "--report", str(report)],
            env=env, check=True, timeout=180,
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        tree = ElementTree.parse(report)
        q = tree.getroot().find("QUALIFICATION")
        success = q is not None and q.get("success") == "1"
        failed = [c.get("id") for c in q.findall("CHECK") if c.get("status") != "pass"]
        print(f"validator: qualification {'PASS' if success else 'FAIL'} — "
              f"{len(q.findall('CHECK'))} checks, failures: {failed or 'none'}")
        return 0 if success else 1


if __name__ == "__main__":
    raise SystemExit(main())
