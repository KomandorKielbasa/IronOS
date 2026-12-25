#!/usr/bin/env python3
"""Makes elements_data.h from elements.txt of the NokiX project Periodic Table, (c) 2005-2006 druidbartek, (c) 2010 NuukiaWorld (GPLv3).

Usage: gen_elements.py elements.txt elements_data.h        (needs: pip install periodictable)

Masses: standard ones, IUPAC 2021 (PyPI periodictable). Without a standard mass: mass number of the most stable nuclide in [] (en.wikipedia, compare CIAAW).
Polish names 112-118: pl.wikipedia. English names: PyPI periodictable, IUPAC spelling. The other corrections come from a comparison with
the PyPI mendeleev database; the script prints all of them.
"""
import re
import sys

import periodictable

MASS_NUMBERS = {43: 97, 61: 145, 84: 209, 85: 210, 86: 222, 87: 223, 88: 226, 89: 227, 93: 237, 94: 244, 95: 243, 96: 247, 97: 247, 98: 251, 99: 252, 100: 257, 101: 258, 102: 259, 103: 266, 104: 267, 105: 268, 106: 267, 107: 270, 108: 271, 109: 278, 110: 281, 111: 282, 112: 285, 113: 286, 114: 289, 115: 290, 116: 293, 117: 294, 118: 294}
NEW = {112: ("Cn", "Kopernik", "Copernicium"), 113: ("Nh", "Nihon", "Nihonium"), 114: ("Fl", "Flerow", "Flerovium"), 115: ("Mc", "Moskow", "Moscovium"), 116: ("Lv", "Liwermor", "Livermorium"), 117: ("Ts", "Tenes", "Tennessine"), 118: ("Og", "Oganeson", "Oganesson")}
POLISH = {98: "Kaliforn"}
LATIN = {42: "Molybdaenum", 53: "Iodum", 96: "Curium", 101: "Mendelevium", 110: "Darmstadtium"}
ENGLISH = {13: "Aluminium", 55: "Caesium"}
COLUMNS = {3: "melting", 4: "boiling", 5: "density", 6: "year", 7: "configuration", 8: "ionisation", 9: "valence"}
CORRECTIONS = {
    3: {8: 54.4, 24: 2180, 33: 1090, 57: 1193, 61: 1315, 67: 1745, 85: 575, 87: 294, 91: 1845, 95: 1449, 96: 1618, 97: 1259, 98: 1173, 99: 1133},
    4: {4: 2741, 5: 4273, 6: 4098, 14: 3538, 25: 2334, 26: 3134, 31: 2502, 33: 889, 40: 4679, 49: 2300, 56: 2118, 92: 4404},
    5: {19: "0.89", 37: "1.53", 38: "2.64", 43: "11", 88: "5", 95: "12", 99: "8.84"},
    6: {1: "1766", 67: "1878", 117: "2010"},
    7: {43: "4dG5sD"},
    8: {43: "7.1194", 89: "5.3802", 99: "6.3684", 102: "6.6262", 103: "4.96", 104: "6.02"},
    9: {73: "5", 77: "4,3(6)", 83: "3(5,-3)", 85: "-1(1)", 100: "3(2)"},
}
DIGITS = "BCDEFGIJLM"  # how the source file writes the electron counts
HEADER = """// From gen_elements.py and elements.txt: Periodic Table of NokiX, (c) 2005-2006 druidbartek, (c) 2010 NuukiaWorld, GPLv3. Data checked and corrected 2026-12-24.
// symbol, name, Latin name, mass, melting K, boiling K, density, year, configuration, ionisation eV, valence, electronegativity
static const char elements[] =
"""


def literal(text):
    return f'"{text}\\0"'


def tr(polish, english):
    return literal(polish) if polish == english else f"TR({literal(polish)}, {literal(english)})"


def main():
    with open(sys.argv[1], encoding="utf-8") as f:
        rows = [line.split() for line in f if re.match(r"\d+\s", line)]
    assert [int(r[0]) for r in rows] == list(range(1, 119)) and all(len(r) == 15 for r in rows)
    lines = []
    for r in rows:
        z = int(r[0])
        element = periodictable.elements[z]
        symbol, polish, latin = NEW.get(z, (r[1], r[14], r[11]))
        polish, latin = POLISH.get(z, polish), LATIN.get(z, latin)
        assert symbol == element.symbol
        for column, values in CORRECTIONS.items():
            if z in values:
                print(z, symbol, COLUMNS[column], r[column], "->", values[z])
                r[column] = str(values[z])
        mass = f"[{MASS_NUMBERS[z]}]" if z in MASS_NUMBERS else f"{element.mass:.4f}".rstrip("0").rstrip(".")
        shells = " ".join(a + "".join(str(DIGITS.index(x)) for x in b) for a, b in re.findall(r"(\d[spdf])([A-Z]+)(?=\d|$)", r[7]))
        temperatures = [f"{round(float(x)):g}" if re.match(r"[\d.]+$", x) else x for x in r[3:5]]
        # Decimal commas: the firmware turns them into dots unless it speaks Polish. The valence has commas between its values
        numbers = [x.replace(".", ",") for x in (mass, *temperatures, r[5])]
        year = tr("od dawna", "antiquity") if r[6] == "?" else literal(r[6])
        fields = [literal(symbol), tr(polish, ENGLISH.get(z, element.name.capitalize())), literal(latin), *map(literal, numbers), year, literal(shells)]
        fields += [literal(x.replace(".", ",")) for x in r[8:11]]
        lines.append("  " + " ".join(fields))
    with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as f:
        f.write(HEADER + "\n".join(lines) + ";\n")


main()
