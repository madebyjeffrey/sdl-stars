"""Keep production on named modules and account for every compiled interface."""
import json
from pathlib import Path
import re
import sys

root, manifest = map(lambda value: Path(value).resolve(), sys.argv[1:])
rows = json.loads(manifest.read_text())
interfaces = {re.search(r"^export module (stars\.\w+);", path.read_text(), re.M)[1]: path
              for path in (root / "src/modules").glob("*.cppm")}
owned_headers = {path.name for directory in ("src", "compat/win32/include", "compat/win32/src")
                 for path in (root / directory).rglob("*.h")}
textual = {"version.h", "help_contexts.h", "installed_data.h", "inspect_styles.h",
           "io.h", "direct.h"}
sdk_bridge = root / "compat/win32/src/filedialog_windows_sdk.cpp"
for name in ("sdk_type_isolation.cpp", "win32_platform_fixture.cpp",
             "win32_filedialog_windows.cpp", "win32_filedialog_windows_desktop.cpp"):
    sdk_probe = (root / "tests/compat" / name).read_text()
    assert "#include <windows.h>" in sdk_probe and "import stars." not in sdk_probe, f"SDK probe must use the real SDK: {name}"
for name in ("win32_include_order.cpp", "win32_type_isolation.cpp"):
    header_probe = (root / "tests/compat" / name).read_text()
    assert "#include <windows.h>" in header_probe and "import stars." not in header_probe, f"Header packing probe must retain textual includes: {name}"
sources = {path for directory in ("src", "compat/win32/src")
           for path in (root / directory).rglob("*.cpp")}
for path in sorted(sources - {sdk_bridge}):
    text = path.read_text()
    imports = set(re.findall(r"^import (stars\.\w+);", text, re.M))
    assert imports, f"Owned C++ source must import its library interface: {path}"
    assert imports <= interfaces.keys(), f"Unknown module import in {path}: {imports - interfaces.keys()}"
    for delimiter, header in re.findall(r'^#include ([<"])([^">]+)[">]', text, re.M):
        name = Path(header).name
        # Real SDK headers are platform implementation dependencies.
        if delimiter == "<" and (name in {"windows.h", "strings.h"} or header == "sys/file.h"):
            continue
        assert name not in owned_headers or name in textual, f"Textual owned interface in {path}: {header}"

compiled = {Path(row["file"]).resolve() for row in rows}
desktop = any(path.is_relative_to(root / "src/ui") for path in compiled)
expected = {path for name, path in interfaces.items()
            if desktop or name not in {"stars.ui", "stars.win32", "stars.controls"}}
assert {path for path in compiled if path.suffix == ".cppm"} == expected, "Compiled module inventory differs"
print(f"{len(sources) - 1} production import consumers; {len(expected)} compiled module interfaces; one isolated SDK bridge")
