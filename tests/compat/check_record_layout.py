"""Compare frozen widths/prefixes and explicitly migrated runtime alignments."""
import difflib
import subprocess
import sys

before = subprocess.check_output([sys.argv[1]], text=True).splitlines(keepends=True)
after = subprocess.check_output([sys.argv[2]], text=True).splitlines(keepends=True)
# These families no longer use native layout for file bytes. Their widths and
# offsets still match the independent C fixture, while real task-word references
# require runtime alignment two. Every other alignment comparison stays exact.
migrated = {"ITEMACTION": 2, "TASKXPORT": 10, "ORDER": 18, "PLORD": 4, "RTWAYPT": 22, "ZIPORDER": 24}
runtime_variants = {"OBJ", "PART", "POPUPDATA"}
pointer_width = int(next(line.split()[1] for line in before if line.startswith("OBJ ")))
# Runtime value storage grows independently of the frozen wire records. These
# deltas follow the explicit bool/byte/word declarations, including containers.
expanded = {"AIPART": 2, "BTLPLAN": 6, "COLDROP": 1, "FLEETID": 2,
            "GAME": 9, "GDATA": 42, "HB": pointer_width, "HULDEF": 2, "MDPLR": 3,
            "PLANET": 16, "PLANETMINIMAL": 4, "PLANETSOME": 5, "FLEET": 7,
            "FLEETSOME": 4, "PROD": 2, "BTN": 3, "BTNT": 5, "SCOREX": 3,
            "SHDEF": 3, "SEL": 23, "TOK": 10, "VERS": 1, "WN": 3,
            "INI": 14, "XFER": 7, "XFERFULL": 1, "PLAYER": 10, "TUTOR": 12}
expected = []
seen = set()
for line in before:
    fields = line.split()
    if fields[0] in runtime_variants:
        if fields[0] == "POPUPDATA":
            assert tuple(map(int, fields[1:])) == (22, 1), "Frozen popup measurement changed"
        elif fields[0] == "PART":
            assert tuple(map(int, fields[1:])) == (4 + pointer_width, 1), "Frozen PART measurement changed"
        else:
            assert tuple(map(int, fields[1:])) == (pointer_width, 1), "Frozen OBJ measurement changed"
        expected.append(None)
    elif fields[0] in expanded:
        expected.append(f"{fields[0]} {int(fields[1]) + expanded[fields[0]]} {fields[2]}\n")
    elif fields[0] == "TILE":
        alignment = int(fields[2])
        size = ((8 + pointer_width + 12 + alignment - 1) // alignment) * alignment
        expected.append(f"TILE {size} {alignment}\n")
    elif fields[0] in migrated:
        name = fields[0]
        assert tuple(map(int, fields[1:])) == (migrated[name], 1), f"Frozen contract changed: {line}"
        expected.append(f"{name} {migrated[name]} 2\n")
        seen.add(name)
    else:
        expected.append(line)
assert seen == set(migrated), "Missing migrated type in the independent reference"
assert len(expected) == len(after), "C++ runtime layout output changed its type inventory"
for index, line in enumerate(expected):
    if line is None:
        name, size, alignment = after[index].split()
        assert name in runtime_variants and int(size) > 0 and int(alignment) == 1, f"Invalid tagged runtime layout: {after[index]}"
        expected[index] = after[index]
if expected != after:
    sys.stderr.writelines(difflib.unified_diff(expected, after, fromfile="frozen widths/prefixes + declared runtime alignment", tofile="C++20 runtime"))
    sys.exit(1)
print(f"{len(before)} historical measurements checked; tagged OBJ/PART runtime variants and their POPUPDATA container may grow while retaining byte alignment; {len(migrated)} migrated runtime alignments verified at two; explicit runtime field expansions checked; all other widths/alignments unchanged")
