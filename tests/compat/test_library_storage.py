"""Standalone metadata fixtures and the existing production copy fault witness."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

exe, copy_exe = (Path(arg).resolve() for arg in sys.argv[1:])

with tempfile.TemporaryDirectory(prefix='stars-library-storage-') as temporary:
    work = Path(temporary)
    def run(action, path=work):
        result = subprocess.run([str(exe), action, str(path)], cwd=work,
                                capture_output=True, text=True, encoding='utf-8', timeout=15)
        assert result.returncode == 0, result.stdout + result.stderr
        return result.stdout

    metadata = work / '.library'
    assert run('read') == '0\n'
    assert run('write') == '1\n'
    assert metadata.read_bytes() == '2\nCaf\u00e9\n15\n1234567890\nOriginal\n'.encode()
    assert run('read') == '1\nCaf\u00e9\n15\n1234567890\nOriginal\n'
    run('small')
    run('exact')  # Five UTF-8 bytes plus terminator, not five characters.
    metadata.write_bytes(b'1\r\nLegacy\r\n-1\r\n0\r\n')
    assert run('read') == '1\nLegacy\n-1\n0\nLegacy\n'
    run('small')
    metadata.write_bytes(b'2\nName\n0\n0\nExchange')
    assert run('read') == '1\nName\n0\n0\nExchange\n'
    metadata.write_bytes(b'2\n' + b'n' * 254 + b'\n0\n0\nExchange\n')
    assert run('read') == '1\n' + 'n' * 254 + '\n0\n0\nExchange\n'
    for data in (b'', b'3\nName\n0\n1\nExchange\n', b'2\nName\n16\n1\nExchange\n',
                 b'2\nName\n-2\n1\nExchange\n', b'2\nName\n0\n-1\nExchange\n',
                 b'2\nName\n0\n1\n', b'2\nName\ninvalid\n1\nExchange\n',
                 b'2\n\0\n0\n0\nExchange\n', b'2\nName\n0\n0\n\0\n',
                 b'2\n' + b'n' * 256 + b'\n0\n0\nExchange\n', b'2\n'):
        metadata.write_bytes(data)
        assert run('read') == '0\n', data

    # A blocked temporary path leaves the previous metadata intact.
    metadata.write_bytes(b'previous metadata')
    stage = work / '.library.tmp'
    stage.mkdir()
    assert run('write') == '0\n'
    assert metadata.read_bytes() == b'previous metadata'
    stage.rmdir()
    # Failed replacement preserves an occupied destination directory.
    metadata.unlink()
    metadata.mkdir()
    (metadata / 'keep').write_bytes(b'keep')
    assert run('write') == '0\n'
    assert (metadata / 'keep').read_bytes() == b'keep'

    (work / 'source').write_bytes(b'new\x00bytes')
    (work / 'target').write_bytes(b'old longer contents')
    run('copy')
    assert (work / 'target').read_bytes() == b'new\x00bytes'
    run('copy-faults')
    assert (work / 'source').read_bytes() == (work / 'target').read_bytes() == b'new\x00bytes'
    (work / 'target').unlink()
    (work / 'target').mkdir()
    (work / 'target' / 'keep').write_bytes(b'keep')
    run('copy-blocked')
    assert (work / 'target' / 'keep').read_bytes() == b'keep'
    (work / 'target' / 'keep').unlink()
    (work / 'target').rmdir()
    subprocess.run([str(copy_exe)], cwd=work, check=True, timeout=15)

    # Managed deletion removes arbitrary nested content but never link targets.
    outside = work / 'outside'
    outside.mkdir()
    (outside / 'keep').write_bytes(b'outside')
    tree = work / 'tree'
    (tree / 'backup' / '\u661f').mkdir(parents=True)
    (tree / 'empty').mkdir()
    (tree / 'backup' / '\u661f' / 'turn').write_bytes(b'turn')
    (tree / '.library').write_bytes(b'metadata')
    if os.name != 'nt':
        (tree / 'linked-directory').symlink_to(outside, target_is_directory=True)
        (tree / 'linked-file').symlink_to(outside / 'keep')
        (tree / 'dangling').symlink_to(work / 'missing')
        (tree / 'cycle').symlink_to(tree, target_is_directory=True)
    assert run('remove-tree', tree) == '1\n'
    assert not tree.exists() and (outside / 'keep').read_bytes() == b'outside'
    assert run('remove-tree', tree) == '0\n'
    tree.write_bytes(b'single file')
    assert run('remove-tree', tree) == '1\n' and not tree.exists()

    # A nested failure propagates through every parent; root removal can fail
    # independently after successful enumeration of an empty directory.
    (tree / 'nested').mkdir(parents=True)
    (tree / 'nested' / 'blocked').write_bytes(b'keep')
    assert run('remove-tree', tree) == '0\n'
    assert (tree / 'nested' / 'blocked').read_bytes() == b'keep'
    (tree / 'nested' / 'blocked').unlink()
    assert run('remove-tree', tree) == '1\n'
    blocked_root = work / 'blocked'
    blocked_root.mkdir()
    assert run('remove-tree', blocked_root) == '0\n' and blocked_root.is_dir()
    if os.name != 'nt':
        tree.symlink_to(outside, target_is_directory=True)
        assert run('remove-tree', tree) == '1\n'
        assert not tree.is_symlink() and (outside / 'keep').read_bytes() == b'outside'

    # Deterministic removal failure avoids platform/permission-dependent tests.
    tree.mkdir()
    (tree / 'blocked').write_bytes(b'preserve on failure')
    (tree / 'other').write_bytes(b'may already be removed')
    assert run('remove-tree', tree) == '0\n'
    assert (tree / 'blocked').read_bytes() == b'preserve on failure'
    (tree / 'blocked').rename(tree / 'unblocked-file')
    assert run('remove-tree', tree) == '1\n' and not tree.exists()

    stage = work / 'stage'
    stage.mkdir()
    assert run('cleanup-shallow', stage) == '1\n'  # Missing entries are best effort.
    assert run('cleanup-recursive', stage) == '0\n'
    (stage / 'entry' / 'nested').mkdir(parents=True)
    (stage / 'entry' / 'nested' / 'keep').write_bytes(b'deep')
    assert run('cleanup-shallow', stage) == '1\n'
    assert (stage / 'entry' / 'nested' / 'keep').read_bytes() == b'deep'
    assert run('cleanup-recursive', stage) == '1\n'
    assert stage.is_dir() and not (stage / 'entry').exists()
    (stage / 'entry').mkdir()
    (stage / 'entry' / 'blocked').write_bytes(b'blocked')
    assert run('cleanup-shallow', stage) == '1\n'
    assert run('cleanup-recursive', stage) == '0\n'
    assert (stage / 'entry' / 'blocked').read_bytes() == b'blocked'
    (stage / 'entry' / 'blocked').unlink()
    (stage / 'entry').rmdir()
    if os.name != 'nt':
        (stage / 'entry').symlink_to(outside, target_is_directory=True)
        assert run('cleanup-recursive', stage) == '1\n'
        assert not (stage / 'entry').is_symlink()
        assert (outside / 'keep').read_bytes() == b'outside'
    for action in ('cleanup-shallow', 'cleanup-recursive'):
        assert run(action, 'x' * 512) == '0\n'
    assert run('write', 'x' * 256) == '0\n'
    assert run('read', 'x' * 512) == '0\n'

print('Standalone metadata, copy, deletion and staging-cleanup contracts passed')
