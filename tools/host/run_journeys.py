#!/usr/bin/env python3
"""OpenStudio journey driver (family pattern: the CUMULUS tools/host harness).

Runs the built Polyhedra.vst3 through the locally installed OpenStudio DAW in
a disposable private profile: the plugin is qualified by the SDK scan probe,
then a journey script is injected into the app's webui and executed against
the live host (window.__JUCE__.backend). Evidence (report JSON, host log,
renders) lands in build/journeys/<name>/.

Usage:
  python3 tools/host/run_journeys.py --all
  python3 tools/host/run_journeys.py insert-and-play
"""
from __future__ import annotations

import json
import shutil
import subprocess
import sys
import time
import uuid
from pathlib import Path
from xml.etree import ElementTree

ROOT = Path(__file__).resolve().parent.parent.parent
JOURNEYS = ROOT / "tools" / "host"
EVIDENCE = ROOT / "build" / "journeys"
OPENSTUDIO = Path("/Applications/OpenStudio.app/Contents/MacOS/OpenStudio")
PLUGIN = ROOT / "build" / "dev" / "Polyhedra.vst3"
BINARY = PLUGIN / "Contents" / "MacOS" / "Polyhedra"
TIMEOUT = 180


def file_digest(path: Path) -> str:
    import hashlib
    with path.open("rb") as stream:
        import hashlib
        return hashlib.file_digest(stream, "sha256").hexdigest()


def scan_qualify(root: Path) -> ElementTree.Element:
    """SDK validator gate (constitution gate 5): scan probe + qualification."""
    env = dict(HOME=str(root / "profile"))
    env.pop("CFFIXED_USER_HOME", None)
    with (root / "scan-console.log").open("w") as log:
        subprocess.run(
            [str(OPENSTUDIO), "--plugin-scan-probe-headless", str(PLUGIN),
             "--plugin-format", "VST3", "--plugin-qualify", "--report",
             str(root / "scan.xml")],
            env=env, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=90)
    report = ElementTree.parse(root / "scan.xml").getroot()
    plugin = report.find("PLUGIN")
    qualification = report.find("QUALIFICATION")
    if (report.get("status") != "ok" or plugin is None
            or plugin.get("name") != "Polyhedra" or plugin.get("format") != "VST3"
            or qualification is None or qualification.get("success") != "1"):
        raise ValueError("Missing or wrong OpenStudio scan candidate")
    checks = {item.get("id"): item for item in qualification.findall("CHECK")}
    failed = [cid for cid, check in checks.items() if check.get("status") != "pass"]
    if failed:
        raise ValueError("Failed qualification checks: " + ", ".join(failed))
    return report


def seed_plugin_catalog(root: Path, scan: ElementTree.Element) -> None:
    catalog = root / "profile" / "Library" / "Application Support" / "OpenStudio" / "Plugins"
    catalog.mkdir(parents=True, exist_ok=True)
    entry = ElementTree.parse(PLUGIN.parent.parent / "scan.xml").getroot().find("PLUGIN") \
        if False else ElementTree.fromstring(scan_element_xml(scan))
    plugins = ElementTree.Element("KNOWNPLUGINS")
    plugins.append(entry)
    ElementTree.ElementTree(plugins).write(catalog / "PluginList.xml")


def scan_element_xml(scan: ElementTree.Element) -> str:
    plugin = ElementTree.Element("PLUGIN")
    source = scan.find("PLUGIN")
    for key, value in source.attrib.items():
        plugin.set(key, value)
    return ElementTree.tostring(plugin)


def run_journey(name: str) -> bool:
    script = JOURNEYS / f"{name}.js"
    if not script.exists():
        print(f"journey {name}: script missing", file=sys.stderr)
        return False
    evidence = EVIDENCE / name
    if evidence.exists():
        shutil.rmtree(evidence)
    evidence.mkdir(parents=True)
    root = evidence / "host"
    root.mkdir()
    print(f"journey {name}: scan-qualifying {BINARY}")
    scan = scan_qualify(root)
    seed_plugin_catalog(root, scan)
    print(f"journey {name}: scan OK — injecting journey script")

    # Private-profile app copy with the journey injected into the webui.
    home = root / "profile"
    app = root / "OpenStudio.app"
    shutil.copytree(OPENSTUDIO.parent.parent, app, symlinks=True)
    web = app / "Contents" / "Resources" / "webui"
    js = script.read_text() + "\n" + (JOURNEYS / "OpenStudioProbe.js").read_text()
    cfg = {"folder": str(root), "phase": name, "id": str(uuid.uuid4()),
           "pluginPath": str(PLUGIN), "pluginName": "Polyhedra",
           "evidence": str(evidence)}
    (web / "assets" / "PolyhedraJourney.js").write_text(js + "\nrun(" + json.dumps(cfg) + ");")
    index = web / "index.html"
    index.write_text(index.read_text().replace(
        "</body>", '<script type="module" src="./assets/PolyhedraJourney.js"></script></body>'))

    env = dict(HOME=str(home), CFFIXED_USER_HOME=str(home))
    exe = app / "Contents" / "MacOS" / "OpenStudio"
    with (root / (name + ".log")).open("w") as log:
        started = time.monotonic()
        proc = subprocess.Popen([str(exe)], env=env, stdout=log, stderr=subprocess.STDOUT)
        report_path = root / f"{name}.json"
        try:
            while proc.poll() is None:
                if report_path.exists():
                    time.sleep(0.5)  # the script quits the app after reporting
                    break
                if time.monotonic() - started > TIMEOUT:
                    raise TimeoutError(f"journey {name}: host heartbeat stopped")
                time.sleep(1)
        finally:
            if proc.poll() is None:
                proc.kill()
    if not report_path.exists():
        print(f"journey {name}: FAIL (no report written)", file=sys.stderr)
        (evidence / "driver.log").write_text("missing report")
        return False
    report = json.loads(report_path.read_text())
    (evidence / "report.json").write_text(json.dumps(report, indent=2))
    ok = report.get("done") is True and report.get("ok") is True
    print(f"journey {name}: {'PASS' if ok else 'FAIL — ' + str(report.get('error'))}")
    return ok


def main() -> int:
    args = sys.argv[1:]
    scripts = sorted(p.stem for p in JOURNEYS.glob("*.js"))
    if "--list" in args:
        print("\n".join(scripts))
        return 0
    names = [a for a in args if not a.startswith("--")] or scripts
    if not PLUGIN.exists():
        print(f"install: {PLUGIN} missing — build first (cmake --build build/dev)", file=sys.stderr)
        return 1
    results = {name: run_journey(name) for name in names}
    failed = [n for n, ok in results.items() if not ok]
    print(json.dumps({"results": results}, indent=2))
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
