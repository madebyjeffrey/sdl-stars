"""Exercise the standalone archive library against Python's independent ZIP codec."""
from pathlib import Path
import os
import stat
import struct
import subprocess
import sys
import tempfile
import zipfile


exe = Path(sys.argv[1]).resolve()


def run(action, source, destination, expected):
    result = subprocess.run([str(exe), action, str(source), str(destination)],
                            capture_output=True, text=True, timeout=15)
    assert result.returncode == 0, result.stdout + result.stderr
    assert result.stdout.strip() == str(expected), (action, source, result.stdout, result.stderr)


def files(directory):
    return {p.relative_to(directory).as_posix(): p.read_bytes()
            for p in directory.rglob('*') if p.is_file()}


with tempfile.TemporaryDirectory(prefix='stars-archive-') as temporary:
    work = Path(temporary)
    source = work / 'source'
    source.mkdir()
    (source / 'backup').mkdir()
    (source / 'empty-directory').mkdir()
    expected = {'game.hst': bytes(range(256)), 'empty.txt': b'',
                'backup/caf\u00e9.m1': b'binary\x00\xff\r\n'}
    for name, data in expected.items():
        (source / name).write_bytes(data)
    archive = work / 'export.zip'
    archive.write_bytes(b'previous archive')
    run('zip', source, archive, 1)
    with zipfile.ZipFile(archive) as z:
        assert {name: z.read(name) for name in z.namelist()} == expected
        assert all(info.compress_type == zipfile.ZIP_STORED and info.flag_bits & 0x800
                   for info in z.infolist())
    destination = work / 'roundtrip'
    destination.mkdir()
    run('unzip', archive, destination, 1)
    assert files(destination) == expected
    run('unzip', archive, destination, 0)
    assert files(destination) == expected  # Existing files must not be overwritten.

    empty = work / 'empty'
    empty.mkdir()
    empty_archive = work / 'empty.zip'
    run('zip', empty, empty_archive, 1)
    with zipfile.ZipFile(empty_archive) as z:
        assert not z.namelist()
    run('unzip', empty_archive, empty, 1)

    # The writer stores entries; the reader also accepts independently deflated entries.
    for compression in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
        incoming = work / f'incoming-{compression}.zip'
        with zipfile.ZipFile(incoming, 'w', compression=compression) as z:
            z.writestr('nested/', b'')
            z.writestr('nested/\u661f.txt', b'payload' * 400)
        output = work / f'incoming-{compression}'
        output.mkdir()
        run('unzip', incoming, output, 1)
        assert files(output) == {'nested/\u661f.txt': b'payload' * 400}

    # Failure to publish must preserve the destination and remove the temporary file.
    blocked = work / 'blocked.zip'
    blocked.mkdir()
    (blocked / 'keep').write_bytes(b'keep')
    run('zip', source, blocked, 0)
    assert files(blocked) == {'keep': b'keep'}
    assert not list(work.glob('blocked.zip.tmp.*'))
    before = archive.read_bytes()
    run('zip', work / 'missing', archive, 0)
    assert archive.read_bytes() == before

    # Every rejected archive gets its own empty staging directory.
    for i, name in enumerate(('../escape', '/absolute', 'a/../b', 'a/./b',
                              'a//b', 'a\\b', 'C:escape', 'bad\x01name')):
        incoming = work / f'unsafe-{i}.zip'
        with zipfile.ZipFile(incoming, 'w') as z:
            z.writestr(name, b'blocked')
        output = work / f'unsafe-{i}'
        output.mkdir()
        run('unzip', incoming, output, 0)
        assert not files(output)
    assert not (work / 'escape').exists()

    incoming = work / 'link.zip'
    with zipfile.ZipFile(incoming, 'w') as z:
        info = zipfile.ZipInfo('link')
        info.create_system = 3
        info.external_attr = (stat.S_IFLNK | 0o777) << 16
        z.writestr(info, '../outside')
    output = work / 'link-output'
    output.mkdir()
    run('unzip', incoming, output, 0)
    assert not files(output)

    valid = work / 'valid.zip'
    with zipfile.ZipFile(valid, 'w') as z:
        z.writestr('ab', b'payload')
    original = valid.read_bytes()
    central = original.index(b'PK\x01\x02')
    for case in ('crc', 'local-name', 'truncated', 'encrypted', 'oversize',
                 'invalid-utf8', 'unflagged-utf8'):
        damaged = bytearray(original)
        expected_result = 0
        if case == 'crc':
            damaged[32] ^= 1
        elif case == 'local-name':
            damaged[30] = ord('x')
        elif case == 'truncated':
            del damaged[-17:]
        elif case == 'encrypted':
            struct.pack_into('<H', damaged, 6, 1)
            struct.pack_into('<H', damaged, central + 8, 1)
        elif case == 'oversize':
            struct.pack_into('<I', damaged, central + 24, 64 * 1024 * 1024 + 1)
        else:
            name = b'\xffb' if case == 'invalid-utf8' else '\u00e9'.encode()
            damaged[30:32] = name
            damaged[central + 46:central + 48] = name
            expected_result = 2
        incoming = work / f'{case}.zip'
        incoming.write_bytes(damaged)
        output = work / case
        output.mkdir()
        run('unzip', incoming, output, expected_result)
        assert not files(output)

    # POSIX permits link creation without Windows developer/admin privileges.
    if os.name != 'nt':
        (source / 'link').symlink_to(source / 'game.hst')
        run('zip', source, archive, 0)
        assert archive.read_bytes() == before

print('Standalone archive interoperability, validation and publication checks passed')
