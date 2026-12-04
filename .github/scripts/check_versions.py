#!/usr/bin/env python3
"""Compare the fixed versions in .github/workflows/release.yml with the newest releases.

Reads ESP32_CORE and LIBRARIES from release.yml, the newest ESP32 core from the
Espressif board index and the newest library versions from the Arduino library index.
Writes a Markdown report to the file given as first argument (nothing if all is current)
and prints one line per entry.

Usage: check_versions.py <report.md> [release.yml] [esp32 index json] [library index json(.gz)]
The index arguments are file paths for tests, without them the indexes are downloaded.
"""
import gzip
import json
import re
import sys
import urllib.request

ESP32_INDEX = "https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json"
LIB_INDEX = "https://downloads.arduino.cc/libraries/library_index.json.gz"


def version_key(v):
    """1.10.0 > 1.9.2; pre-releases (1.0.0-rc1) sort before the release."""
    main, _, pre = v.lstrip("vV").partition("-")
    nums = [int(x) if x.isdigit() else 0 for x in re.split(r"[.+]", main)]
    return nums + [0] * (4 - len(nums)), (pre == "", pre)


def load(src):
    if src.startswith("http"):
        req = urllib.request.Request(src, headers={"User-Agent": "lacrosse2mqtt-version-check"})
        with urllib.request.urlopen(req, timeout=60) as r:
            data = r.read()
    else:
        with open(src, "rb") as f:
            data = f.read()
    if data[:2] == b"\x1f\x8b":
        data = gzip.decompress(data)
    return json.loads(data)


def pinned(release_yml):
    text = open(release_yml, encoding="utf-8").read()
    core = re.search(r'^\s*ESP32_CORE:\s*"?([^"\s]+)"?', text, re.M).group(1)
    block = re.search(r"^\s*LIBRARIES:\s*>-?\n((?:\s+\".*\"\n)+)", text, re.M).group(1)
    libs = re.findall(r'"([^"@]+)@([^"]+)"', block)
    return core, libs


def main():
    report = sys.argv[1]
    release_yml = sys.argv[2] if len(sys.argv) > 2 else ".github/workflows/release.yml"
    esp32_src = sys.argv[3] if len(sys.argv) > 3 else ESP32_INDEX
    lib_src = sys.argv[4] if len(sys.argv) > 4 else LIB_INDEX

    core, libs = pinned(release_yml)
    rows = []

    platforms = load(esp32_src)["packages"][0]["platforms"]
    core_new = max((p["version"] for p in platforms
                    if p.get("architecture") == "esp32" and "-" not in p["version"]), key=version_key)
    rows.append(("ESP32 core (`ESP32_CORE`)", core, core_new))

    newest = {}
    for lib in load(lib_src)["libraries"]:
        name = lib["name"]
        if "-" in lib["version"]:       # pre-releases (8.0.0-beta1) are not offered
            continue
        if name in newest and version_key(newest[name]) >= version_key(lib["version"]):
            continue
        newest[name] = lib["version"]
    for name, ver in libs:
        rows.append((name, ver, newest.get(name, "?")))

    outdated = []
    for name, cur, new in rows:
        state = "up to date"
        if new == "?":
            state = "not found in the index"
        elif version_key(new) > version_key(cur):
            state = "NEW"
            outdated.append((name, cur, new))
        print(f"{name}: {cur} -> {new} ({state})")

    with open(report, "w", encoding="utf-8") as f:
        if outdated:
            f.write("Newer versions are available for the release build (`.github/workflows/release.yml`):\n\n")
            f.write("| | used | newest |\n|---|---|---|\n")
            for name, cur, new in outdated:
                major = version_key(new)[0][0] != version_key(cur)[0][0]
                f.write(f"| {name} | {cur} | **{new}**{' (new major version)' if major else ''} |\n")
            f.write("\nUpdate `ESP32_CORE` / `LIBRARIES` in `release.yml` and test with a beta tag "
                    "(e.g. `vYYYY.MM.DD-b1`) before the next release.\n"
                    "This issue is updated by the weekly workflow *Check build versions* and can be closed after the update.\n")


if __name__ == "__main__":
    main()
