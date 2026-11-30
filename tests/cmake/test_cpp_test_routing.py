"""Exercise strict-language, independent-reference and test-routing rejections."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile

root, manifest = map(Path, sys.argv[1:])
root = root.resolve()
rows = json.loads(manifest.read_text())
index = next(i for i, row in enumerate(rows) if row['file'].endswith('/src/core/planet.cpp'))


def check_rejected_manifest(changed, reason):
    # The auditor derives the generated-header directory from the manifest path.
    with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8', dir=manifest.parent,
                                     prefix='routing-policy-', suffix='.json', delete=False) as output:
        candidate = Path(output.name)
        json.dump(changed, output)
    try:
        result = subprocess.run([sys.executable, str(root / 'tests/cmake/check_cpp_manifest.py'),
                                 str(root), str(candidate)], capture_output=True, text=True)
        assert result.returncode and reason in result.stderr, result.stdout + result.stderr
    finally:
        candidate.unlink()


for addition, reason in [
    (' -std=gnu++20', 'Owned production source lacks ISO C++20'),
    (' -x c++', 'Owned production source has a language override'),
    (' -Wno-error=pedantic', 'Owned production source disables strict diagnostics'),
    (' -Wno-old-style-cast', 'Owned production source disables strict diagnostics'),
    (' -Wno-zero-as-null-pointer-constant', 'Owned production source disables strict diagnostics'),
    (' -DRandom=StarsTest_Random', 'Test symbol substitution'),
    (' -DSTARS_TEST_STATE_DOUBLE=1', 'Test symbol substitution'),
    (' -o stars_core-test-0123456789abcdef.dir/planet.cpp.o', 'Private production test clone'),
    (' -o stars_ui-test-0123456789abcdef.dir/planet.cpp.o', 'Private production test clone'),
    (' -o stars_archive-test-0123456789abcdef.dir/planet.cpp.o', 'Private production test clone'),
    (' -o stars_library_storage-test-0123456789abcdef.dir/planet.cpp.o', 'Private production test clone'),
    (' -o stars_file_inspection-test-0123456789abcdef.dir/planet.cpp.o', 'Private production test clone'),
    (f' -iquote "{root / "src/ui"}"', 'Headless compilation exposes desktop headers'),
    (f' -I"{root / "compat/win32/include"}"', 'Headless compilation exposes desktop headers'),
    (f' -I"{root / "res"}"', 'Headless compilation exposes desktop headers'),
    (' -DSTARS_UI_SDL=1', 'Headless compilation enables SDL UI'),
]:
    changed = [dict(row) for row in rows]
    changed[index]['command'] = changed[index]['command'] + addition
    check_rejected_manifest(changed, reason)
command_with_core_headers = f'{rows[index]["command"]} -iquote "{root / "src/core"}"'
for file, command, reason in [
    ('src/platform/libraryzip.cpp', command_with_core_headers, 'Independent module compilation exposes game headers'),
    ('src/platform/library_storage.cpp', command_with_core_headers, 'Independent module compilation exposes game headers'),
    ('src/core/planet.c', rows[index]['command'], 'Owned production source has a migration extension'),
    ('tests/reference/sdk/win32_abi.c', 'c++ -x c++ -std=c++20', 'Independent frozen-declaration reference must remain C'),
    ('sdk-reference/win32_abi.c', 'cc -std=c11', 'Generated SDK language adapter remains'),
]:
    changed = [dict(row) for row in rows]
    path = manifest.parent / file if file.startswith('sdk-reference/') else (root / file).resolve()
    changed.insert(0, {'file': str(path), 'command': command})
    check_rejected_manifest(changed, reason)
print('Rejected GNU mode, language overrides, weakened diagnostics, symbol substitution, state doubles, private production clones, owned C and generated/converted SDK entries')

subprocess.run([sys.executable, str(root / 'tests/cmake/test_sdk_probe_policy.py')], check=True)

# SDK-only configurations intentionally omit the ordinary standalone-header target.
with tempfile.TemporaryDirectory(prefix='stars-cpp-sdk-only-') as work:
    build = Path(work)
    (build / 'CMakeCache.txt').write_text('STARS_BUILD_TESTS:BOOL=OFF\n')
    candidate = build / 'compile_commands.json'
    sdk_entries = sorted((root / 'tests/reference/sdk').glob('*.c'))
    sdk_rows = [{'file': str(path), 'command': f'cc -std=c11 -c {path}'} for path in sdk_entries]
    candidate.write_text(json.dumps([row for row in rows if '/header-checks/' not in row['file']] + sdk_rows))
    result = subprocess.run([sys.executable, str(root / 'tests/cmake/check_cpp_manifest.py'),
                             str(root), str(candidate)], capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    (build / 'CMakeCache.txt').write_text('STARS_BUILD_TESTS:BOOL=ON\n')
    result = subprocess.run([sys.executable, str(root / 'tests/cmake/check_cpp_manifest.py'),
                             str(root), str(candidate)], capture_output=True, text=True)
    assert result.returncode and 'Standalone header compile inventory differs' in result.stderr
print('Accepted SDK-only header omission and rejected the same omission in an ordinary build')
