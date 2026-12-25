#!/usr/bin/env python3
"""Choosing the add-ons of IronOS for the Sequre S99 and building the .hex file.

  python3 tools/s99/choose.py            menu: a number switches yes/no, b builds
  python3 tools/s99/choose.py --build    builds at once what tools/s99/choice.txt says

The choice is kept in tools/s99/choice.txt, any text editor can change it as well. The files are written to source/Hexfile/.
"""
import datetime
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.normpath(os.path.join(HERE, "..", "..", "source"))
CHOICE = os.path.join(HERE, "choice.txt")
START, LIMIT = 0x08004C00, 0x0801D800 - 0x08004C00  # room for the program; tunes, counters, tips, timetable and settings follow
BASE = 52300  # IronOS with the menu of the add-ons, in bytes
LANGUAGES = ("EN", "PL")
# group, name of the option, description, bytes: measured as the difference between everything and everything without this one
ADDONS = [
    ("Soldering", "truetemp", "True temperature of the 5.5 ohm tip (heating in portions)", 1500),
    ("Soldering", "calibration", "Temperature calibration at 4 points", 1780),
    ("Soldering", "profiles", "Profiles of 4 tips", 1040),
    ("Soldering", "graph", "Graph of temperature and power while heating", 808),
    ("Soldering", "counters", "Counters of heating time and energy", 1488),
    ("Soldering", "holdentry", "Add-ons also by holding both buttons", 16),
    ("Games", "tetris", "Tetris", 1560),
    ("Games", "racing", "Racing", 1192),
    ("Games", "wolf", "Wolf and eggs", 1308),
    ("Games", "arkanoid", "Arkanoid", 1132),
    ("Games", "pong", "Pong", 732),
    ("Games", "snake", "Snake", 1288),
    ("Games", "doom", "Mini Doom", 5260),
    ("Tools", "calculator", "BIN/HEX/DEC calculator", 1800),
    ("Tools", "dice", "Dice", 440),
    ("Tools", "cheatsheet", "Electronics cheat sheet", 7056),
    ("Tools", "elements", "Periodic table", 9708),
    ("Tools", "tunes", "Tunes", 1648),
    ("Tools", "owntunes", "Own RTTTL tunes from the page, also turns on Tunes and USB", 564),
    ("Tools", "presets", "Presets 280/320/380 °C", 168),
    ("Computer", "memview", "Memory viewer on the screen", 1004),
    ("Computer", "usb", "USB mode (live memory)", 3076),
    ("Computer", "backup", "Save/restore the settings on the page, also turns on USB", 360),
    ("Computer", "timetable", "Timetable from CSV and time, also turns on USB", 1676),
    ("Computer", "rtc", "DS3231 clock, also turns on the timetable and USB", 1204),
]
NAMES = [a[1] for a in ADDONS]
NEEDS = {"rtc": ["timetable"], "timetable": ["usb"], "backup": ["usb"], "owntunes": ["tunes", "usb"]}
NO_MENU = ("presets", "holdentry", "truetemp")  # these alone do not turn on the menu of the add-ons


def fail(text):
    print("\nERROR: " + text, file=sys.stderr)
    if os.environ.get("GITHUB_ACTIONS"):
        print("::error::" + text.replace("\n", " "))
    sys.exit(1)


def yes(value, where):
    value = str(value).strip().lower()
    if value in ("yes", "y", "x", "1", "true"):
        return True
    if value in ("no", "n", "", "0", "false"):
        return False
    fail(f'{where}: write yes or no instead of "{value}".')


def language_of(value, where):
    value = str(value).strip().upper()
    if value not in LANGUAGES:
        fail(f'{where}: the language is {" or ".join(LANGUAGES)}, not "{value}".')
    return value


def complete(choice):
    for name, needed in NEEDS.items():
        for other in needed:
            if choice[name] and not choice[other]:
                choice[other] = True
                print(f"Also turning on {other}, because {name} needs it.")
    return choice


def load():
    choice, language = dict.fromkeys(NAMES, False), "EN"
    if not os.path.exists(CHOICE):
        return dict.fromkeys(NAMES, True), language
    with open(CHOICE, encoding="utf-8-sig") as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].strip()
            if not line:
                continue
            where = f"choice.txt, line {number}"
            name, sign, value = (x.strip() for x in line.partition("="))
            if sign and name == "language":
                language = language_of(value, where)
            elif sign and name in choice:
                choice[name] = yes(value, where)
            else:
                fail(f'{where}: unknown name "{name}". Available: language, {", ".join(NAMES)}.')
    return choice, language


def save(choice, language):
    lines = ["# What goes into the .hex file: change yes to no or the other way round, and save.", "# The sizes are approximate.", "", f"language    = {language}    # EN or PL"]
    group = None
    for g, name, description, size in ADDONS:
        if g != group:
            lines += ["", "# " + g]
            group = g
        lines.append(f"{name:<11} = {'yes' if choice[name] else 'no':<3}   # {description}, {kb(size)}")
    with open(CHOICE, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def kb(size):
    return f"{size / 1024:.1f} KB"


def show(choice, language):
    group = None
    for i, (g, name, description, size) in enumerate(ADDONS, 1):
        if g != group:
            print("\n " + g)
            group = g
        print(f"  {i:2} [{'x' if choice[name] else ' '}] {description:<60}{kb(size):>8}")
    print(f"\n Language: {language}")
    if any(v for name, v in choice.items() if name not in NO_MENU):
        used = BASE + sum(size for _, name, _, size in ADDONS if choice[name])
        print(f" Used about {kb(used)} of {kb(LIMIT)}, free about {kb(LIMIT - used)}")
    else:
        print(" No menu of add-ons: plain IronOS")


def check_programs():
    for p in ("make", "arm-none-eabi-gcc", "arm-none-eabi-nm"):
        if not shutil.which(p):
            fail(
                f"{p} is missing. In Ubuntu or WSL install:\n"
                "  sudo apt install make git gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib python3-bdflib\n"
                "GitHub can build it without installing anything, see tools/s99/README.md."
            )


def bootloader_hex(data):
    """The Sequre bootloader wants CRLF, a type 04 record at the start and full lines of 16 bytes."""
    data += b"\xff" * (-len(data) % 16)

    def record(address, kind, content):
        r = bytes([len(content), address >> 8 & 255, address & 255, kind]) + content
        return ":" + (r + bytes([-sum(r) & 255])).hex().upper() + "\r\n"

    result, upper = "", None
    for i in range(0, len(data), 16):
        address = START + i
        if address >> 16 != upper:
            upper = address >> 16
            result += record(0, 4, upper.to_bytes(2, "big"))
        result += record(address & 0xFFFF, 0, data[i : i + 16])
    return result + record(0, 1, b"")


def build(choice, language):
    check_programs()
    date = datetime.date.today().strftime("%Y%m%d")
    names = [n for n in NAMES if choice[n]]
    print("Language:", language)
    print("Add-ons:", ", ".join(names) or "none, plain IronOS")
    out = os.path.join(SOURCE, "Hexfile")
    hex_file = os.path.join(out, f"S99_IronOS_{language}_{'addons_' if names else ''}{date}.hex")
    page = os.path.join(out, f"S99_memory_{language}_{date}.html")
    subprocess.run(["make", "clean"], cwd=SOURCE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for p in (hex_file, page):  # a failed build must not leave an old file behind
        if os.path.exists(p):
            os.remove(p)
    print("Building, this takes about a minute...", flush=True)
    arguments = ["model=S99", f"lang={language}", f"addons={','.join(names)}", f"addons_date={date}", f"firmware-{language}"]
    r = subprocess.run(["make", f"-j{os.cpu_count() or 2}", *arguments], cwd=SOURCE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    if r.returncode:
        m = re.search(r"overflowed by (\d+) bytes", r.stdout)
        if m:
            fail(f"these add-ons do not fit, {kb(int(m[1]))} too much. Turn something off and try again. There is no .hex file.")
        print("\n".join(r.stdout.splitlines()[-40:]))
        fail("the compilation failed, the reason is above. There is no .hex file.")
    binary = os.path.join(out, f"S99_{language}")
    with open(binary + ".bin", "rb") as f:
        data = f.read()
    stack, entry = int.from_bytes(data[:4], "little"), int.from_bytes(data[4:8], "little")
    if len(data) > LIMIT:
        fail(f"the program is {kb(len(data) - LIMIT)} too large. There is no .hex file.")
    if not 0x20000000 < stack <= 0x20005000 or not START < entry < START + len(data):
        fail("the result does not look like a program for the S99. There is no .hex file.")
    if choice["usb"]:
        subprocess.run([sys.executable, os.path.join(HERE, "pc", "build_page.py"), binary + ".elf", binary + ".bin", page, ",".join(names), language], check=True)
    with open(hex_file, "w", newline="") as f:
        f.write(bootloader_hex(data))
    print(f"\nDone: {hex_file}")
    if choice["usb"]:
        print(f"PC page, fits only this file: {page}")
    if any(n not in NO_MENU for n in names):
        print(f"Used {kb(len(data))}, free {kb(LIMIT - len(data))}")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write(f"**{os.path.basename(hex_file)}**, {kb(len(data))}\n\n" + "\n".join(f"- [{'x' if choice[name] else ' '}] {description}" for _, name, description, _ in ADDONS) + "\n")


def menu():
    choice, language = load()
    while True:
        show(choice, language)
        try:
            answer = input("\n Number: switch yes/no, l: language, a: all, n: none, b: save and build, s: save and quit\n > ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            print("\nNothing saved.")
            return
        if answer in ("a", "n"):
            choice = dict.fromkeys(NAMES, answer == "a")
        elif answer == "l":
            language = LANGUAGES[(LANGUAGES.index(language) + 1) % len(LANGUAGES)]
        elif answer in ("b", "s"):
            save(complete(choice), language)
            if answer == "b":
                build(choice, language)
            return
        else:
            for x in re.split(r"[\s,]+", answer):
                if x.isdigit() and 1 <= int(x) <= len(ADDONS):
                    name = NAMES[int(x) - 1]
                    choice[name] = not choice[name]
                    if not choice[name]:  # no timetable without usb, no clock without the timetable
                        for other in ("owntunes", "backup", "timetable", "rtc"):
                            if choice[other] and not all(choice[n] for n in NEEDS[other]):
                                choice[other] = False
                                print(f"Also turning off {other}.")
                elif x:
                    print(f"Not understood: {x}")
            complete(choice)


def main():
    if len(sys.argv) == 1:
        return menu()
    if sys.argv[1:] != ["--build"]:
        print(__doc__)
        sys.exit(0 if sys.argv[1] in ("-h", "--help") else 2)
    form = json.loads(os.environ.get("FORM") or "null")  # the fields of the GitHub Actions form
    if form:
        # GitHub allows 25 fields. Holding both buttons takes 16 bytes, so it has no field of its own
        choice, language = {n: yes(form.get(n, n == "holdentry"), n) for n in NAMES}, language_of(form.get("language", "EN"), "language")
    else:
        choice, language = load()
    build(complete(choice), language)


main()
