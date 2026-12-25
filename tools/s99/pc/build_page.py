#!/usr/bin/env python3
"""Builds the PC page of one firmware: template.html, the scripts and the addresses of the variables from the ELF file.

Usage: build_page.py firmware.elf firmware.bin page.html add-on,add-on LANGUAGE        (LANGUAGE: EN or PL, the one the page starts with)
"""
import json
import os
import re
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
SETTINGS_H = os.path.join(HERE, "../../../source/Core/Inc/Settings.h")
# name, Polish name, symbol, type. Some of them exist only with a certain add-on
VARIABLES = [
    ("averagePower x0.1W", "mocUśredniona x0.1W", "x10WattHistory", "int"),
    ("targetTemperature °C", "temperaturaZadana °C", "currentTempTargetDegC", "u32"),
    ("systemTicks ms", "tykiSystemu ms", "xTickCount", "u32"),
    ("lastButton ms", "ostatniKlawisz ms", "lastButtonTime", "u32"),
    ("lastMovement ms", "ostatniRuch ms", "lastMovementTime", "u32"),
    ("cpuClock Hz", "zegarProcesora Hz", "SystemCoreClock", "u32"),
    ("supplyPowerMax x0.1W", "mocZasilaczaMax x0.1W", "powerSupplyWattageLimit", "u32"),
    ("timeFromPC s", "czasPC s", "timeBase", "u32"),
    ("heaterDuty", "wypełnienieGrzałki", "pendingPWM", "u8"),
    ("operatingMode", "trybPracy", "currentOperatingMode", "u8"),
    ("musicOn", "muzyka wł", "musicOn", "u8"),
]


def text(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def symbols(elf):
    result = {}
    for line in subprocess.run(["arm-none-eabi-nm", "-C", elf], capture_output=True, text=True, check=True).stdout.splitlines():
        parts = line.split(" ", 2)
        if len(parts) == 3:
            result.setdefault(re.sub(r"^_ZL\d+|\.lto_priv\.0$", "", parts[2]), int(parts[0], 16))
    return result


def main():
    elf, binary, page, addons, language = sys.argv[1:]
    addons = addons.split(",")
    address = symbols(elf)
    variables = [[en, pl, address[symbol], kind] for en, pl, symbol, kind in VARIABLES if symbol in address]
    variables += [[f"ADC[{i}]", f"ADC[{i}]", address["ADCReadings"] + 4 * i, "u32"] for i in range(8)]
    settings = []
    for name, number in re.findall(r"^  (\w+)\s*=\s*(\d+),", re.search(r"enum SettingsOptions \{(.*?)\};", text(SETTINGS_H), re.S)[1], re.M):
        if name.startswith("Settings") or (name == "TipProfile" and "profiles" not in addons):
            continue
        settings.append(name)
        if not name.startswith("Profile"):
            variables.append(["settings." + name, "ustawienia." + name, address["systemSettings"] + 4 + 2 * int(number), "u16"])
    with open(binary, "rb") as f:
        fingerprint = zlib.crc32(f.read(1024))  # the page recognises its firmware by this
    constants = {"DEFAULT_LANGUAGE": language.lower(), "VARIABLES": variables, "SETTINGS": settings, "FINGERPRINT": fingerprint, "BUFFER": address["scratch"], "HAS_TIMETABLE": "timetable" in addons}
    scripts = ["memory.js"]
    if {"backup", "owntunes", "timetable"} & set(addons):
        scripts.append("data.js")
    scripts += [file for addon, file in (("timetable", "timetable.js"), ("backup", "backup.js"), ("owntunes", "tunes.js")) if addon in addons]
    html = re.sub(r"<!-- if (\w+) -->\n(.*?)<!-- end -->\n", lambda m: m[2] if m[1] in addons else "", text(os.path.join(HERE, "template.html")), flags=re.S)
    for mark, content in (
        ("/*CONSTANTS*/", "\n".join(f"const {k} = {json.dumps(v, ensure_ascii=False, separators=(',', ':'))};" for k, v in constants.items())),
        ("/*SCRIPTS*/", "\n".join(text(os.path.join(HERE, file)).rstrip() for file in scripts)),
    ):
        assert html.count(mark) == 1, mark
        html = html.replace(mark, content)
    with open(page, "w", encoding="utf-8", newline="\n") as f:
        f.write(html)


main()
