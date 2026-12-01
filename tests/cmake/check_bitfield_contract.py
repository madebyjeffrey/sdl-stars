"""Reject uncharacterized bitfields while allowing their later replacement.

The frozen contract is not regenerated from production. This inventory check
only requires every remaining declaration to have an entry; the C++ test checks
its observed behaviour against that entry's original width and signedness.
"""
from pathlib import Path
import re
import sys


def check(root):
    source = (root / "src/core/structs.h").read_text()
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.S)
    contract = (root / "tests/unit/bitfield_contract.inc").read_text()
    frozen = set()
    name = None
    for line in contract.splitlines():
        if match := re.fullmatch(r"BF_BEGIN\((\w+)\)", line):
            name = match[1]
        elif match := re.fullmatch(r"BF_FIELD\((\w+), (\d+), (true|false), std::(u?int\d+_t)\)", line):
            key = (name, match[1])
            if name is None or key in frozen:
                raise ValueError(f"Invalid or duplicate contract entry: {line}")
            frozen.add(key)
        elif line == "BF_END()":
            name = None
        elif line.strip() and not line.startswith("//"):
            raise ValueError(f"Unrecognized contract line: {line}")
    migrated = set(re.findall(r"RUNTIME_FIELDS\((\w+)\)",
                               (root / "tests/unit/runtime_field_types.inc").read_text()))
    if not migrated <= {name for name, field in frozen}:
        raise ValueError("Unknown migrated runtime type")
    seen = set()
    count = 0
    for match in re.finditer(r"\bstruct\s+(?:alignas\([^)]*\)\s+)?(\w+)\s*\{", source):
        start = end = match.end()
        depth = 1
        while depth:
            depth += (source[end] == "{") - (source[end] == "}")
            end += 1
        # Ignore method bodies (including ternaries). Include symbolic widths
        # so a new field cannot escape coverage by using a named constant.
        members = []
        depth = 0
        for char in source[start:end - 1]:
            if char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
                members.append(" ")
            elif depth == 0:
                members.append(char)
        declarations = re.sub(r"\b(?:public|private|protected)\s*:", "", "".join(members))
        for field in re.finditer(r"\b(\w+)\s*:(?!:)", declarations):
            seen.add((match[1], field[1]))
            count += 1
    # Fail closed if declarations move into an unrecognized aggregate form.
    groups = re.finditer(r"\b(?:std::)?(?:u?int\d+_t|bool|unsigned|signed|int)\s+"
                         r"((?:\w+\s*:(?!:)\s*[^,;{}]+[,;]\s*)+)", source)
    declared = sum(len(re.findall(r"\b\w+\s*:(?!:)", group[1])) for group in groups)
    if count != declared:
        raise ValueError("Unrecognized bitfield declaration in structs.h")
    if any(name in migrated for name, field in seen):
        raise ValueError("A bitfield was reintroduced into a migrated runtime type")
    if seen - frozen:
        raise ValueError(f"Bitfields missing behavioural coverage: {sorted(seen - frozen)}")
    print(f"{len(seen)} remaining bitfields covered by {len(frozen)} frozen field contracts")


if __name__ == "__main__":
    try:
        check(Path(sys.argv[1]))
    except (ValueError, IndexError) as error:
        sys.exit(str(error))
