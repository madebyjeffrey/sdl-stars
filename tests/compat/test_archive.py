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
                              'a//b', 'a\\b', 'C:escape', 'bad\x01name',
                              '\\absolute', '.', '..', 'a/.', 'a/..', '/', './', '../',
                              'a//', 'a' * 510 + '/', 'a/' * 249 + 'b')):
        incoming = work / f'unsafe-{i}.zip'
        with zipfile.ZipFile(incoming, 'w') as z:
            info = zipfile.ZipInfo(name)
            # The constructor converts backslashes on Windows. Keep the test
            # entry's actual spelling in both ZIP headers.
            info.filename = name
            z.writestr(info, b'blocked')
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
    eocd = original.index(b'PK\x05\x06')
    # Mutate independently encoded ZIP fields; each case isolates a format rule.
    mutations = {
        'disk-number': (eocd + 4, 'H', 1),
        'central-disk': (eocd + 6, 'H', 1),
        'disk-entry-count': (eocd + 8, 'H', 0),
        'central-range': (eocd + 12, 'I', len(original)),
        'comment-length': (eocd + 20, 'H', 1),
        'central-signature': (central, 'I', 0),
        'empty-name': (central + 28, 'H', 0),
        'long-name': (central + 28, 'H', 512),
        'unsupported-method': (central + 10, 'H', 99),
        'entry-disk': (central + 34, 'H', 1),
        'reparse-point': (central + 38, 'I', 0x400),
        'local-offset': (central + 42, 'I', central),
        'local-signature': (0, 'I', 0),
        'local-flags': (6, 'H', 0x800),
        'local-method': (8, 'H', 8),
        'local-name-length': (26, 'H', 1),
        'local-extra-range': (28, 'H', 65535),
        'compressed-range': (central + 20, 'I', len(original)),
        'stored-size-mismatch': (central + 24, 'I', 8),
        'embedded-nul': (central + 46, 'B', 0),
        'short-central-name': (central + 28, 'H', 511),
    }
    for case, (offset, encoding, value) in mutations.items():
        damaged = bytearray(original)
        struct.pack_into('<' + encoding, damaged, offset, value)
        incoming = work / f'{case}.zip'
        incoming.write_bytes(damaged)
        output = work / case
        output.mkdir()
        run('unzip', incoming, output, 0)
        assert not files(output), case

    # A central header must physically fit, even if its declared range is empty.
    damaged = bytearray(original)
    struct.pack_into('<II', damaged, eocd + 12, 0, eocd)
    incoming = work / 'short-central-header.zip'
    incoming.write_bytes(damaged)
    output = work / 'short-central-header'
    output.mkdir()
    run('unzip', incoming, output, 0)
    assert not files(output)

    # Exercise both ends of the entry-count limit without large payloads.
    for count in (4096, 4097):
        incoming = work / f'count-{count}.zip'
        with zipfile.ZipFile(incoming, 'w') as z:
            for i in range(count):
                z.writestr(f'd{i}/', b'')
        output = work / f'count-{count}'
        output.mkdir()
        run('unzip', incoming, output, int(count == 4096))
        assert len(list(output.iterdir())) == (4096 if count == 4096 else 0)

    # Directory declarations exercise the total limit without allocating 512 MiB.
    incoming = work / 'total-size.zip'
    with zipfile.ZipFile(incoming, 'w') as z:
        for i in range(9):
            z.writestr(f'd{i}/', b'')
    damaged = bytearray(incoming.read_bytes())
    offset = 0
    for i in range(9):
        offset = damaged.index(b'PK\x01\x02', offset)
        struct.pack_into('<I', damaged, offset + 24, 64 * 1024 * 1024)
        offset += 46
    incoming.write_bytes(damaged)
    output = work / 'total-size'
    output.mkdir()
    run('unzip', incoming, output, 0)
    assert len(list(output.iterdir())) == 8  # Failure leaves staging cleanup to the caller.

    # The maximum ZIP comment moves EOCD search away from offset zero.
    incoming = work / 'comment.zip'
    with zipfile.ZipFile(incoming, 'w') as z:
        info = zipfile.ZipInfo('ab')
        info.extra = struct.pack('<HH4s', 0xcafe, 4, b'test')
        z.writestr(info, b'payload')
        z.comment = b'c' * 65535
    output = work / 'comment'
    output.mkdir()
    run('unzip', incoming, output, 1)
    assert files(output) == {'ab': b'payload'}

    for case in ('corrupt-deflate', 'deflate-output-size', 'deflate-input-size', 'deflate-unused-input'):
        incoming = work / f'{case}.zip'
        with zipfile.ZipFile(incoming, 'w', compression=zipfile.ZIP_DEFLATED) as z:
            z.writestr('ab', b'payload' * 400)
        damaged = bytearray(incoming.read_bytes())
        offset = damaged.index(b'PK\x01\x02')
        if case == 'corrupt-deflate':
            damaged[32] = 0xff  # Reserved DEFLATE block type.
        elif case == 'deflate-output-size':
            struct.pack_into('<I', damaged, offset + 24, 2801)
        elif case == 'deflate-input-size':
            size = struct.unpack_from('<I', damaged, offset + 20)[0]
            struct.pack_into('<I', damaged, offset + 20, size - 1)
        else:
            # A valid stream plus padding must not count as fully consumed input.
            size = struct.unpack_from('<I', damaged, offset + 20)[0]
            damaged[offset:offset] = b'\0'
            offset += 1
            struct.pack_into('<I', damaged, offset + 20, size + 1)
            end = damaged.index(b'PK\x05\x06', offset)
            struct.pack_into('<I', damaged, end + 16, offset)
        incoming.write_bytes(damaged)
        output = work / case
        output.mkdir()
        run('unzip', incoming, output, 0)
        assert not files(output)

    output = work / 'blocked-parent'
    output.mkdir()
    (output / 'nested').write_bytes(b'keep')
    run('unzip', work / 'incoming-0.zip', output, 0)
    assert files(output) == {'nested': b'keep'}
    run('unzip', work / 'missing.zip', output, 0)
    missing_output = work / 'missing-output'
    run('unzip', valid, missing_output, 0)
    assert not missing_output.exists()
    occupied_output = work / 'occupied-output'
    (occupied_output / 'ab').mkdir(parents=True)
    run('unzip', valid, occupied_output, 0)
    assert (occupied_output / 'ab').is_dir()
    short = work / 'short.zip'
    for data in (b'', b'not an archive' * 10, original + b'trailing'):
        short.write_bytes(data)
        run('unzip', short, output, 0)

    # A colliding temporary file must survive a successful retry.
    collision = work / 'collision.zip'
    occupied = work / 'collision.zip.tmp.0'
    occupied.write_bytes(b'owned by another writer')
    run('zip', source, collision, 1)
    assert occupied.read_bytes() == b'owned by another writer'
    with zipfile.ZipFile(collision) as z:
        assert {name: z.read(name) for name in z.namelist()} == expected

    # Exhausting all candidates must not transfer ownership of the last one.
    exhausted = work / 'exhausted.zip'
    exhausted.write_bytes(b'previous export')
    candidates = [work / f'exhausted.zip.tmp.{i}' for i in range(1000)]
    for i, candidate in enumerate(candidates):
        candidate.write_bytes(f'other writer {i}'.encode())
    run('zip', source, exhausted, 0)
    assert exhausted.read_bytes() == b'previous export'
    for i, candidate in enumerate(candidates):
        assert candidate.exists(), f'Export deleted unowned temporary file {candidate.name}'
        assert candidate.read_bytes() == f'other writer {i}'.encode()

    # A failed exclusive open may also encounter an empty directory, not a file.
    occupied_directory = work / 'directory.zip.tmp.0'
    occupied_directory.mkdir()
    run('zip', source, work / 'directory.zip', 0)
    assert occupied_directory.is_dir()
    assert not (work / 'directory.zip').exists()

    if os.name != 'nt':
        # A truncated candidate can equal the existing archive itself. Long
        # native paths are exercised on POSIX without Windows MAX_PATH policy.
        long_parent = work
        while len(os.fsencode(long_parent)) < 300:
            long_parent /= 'd' * 100
            long_parent.mkdir()
        long_archive = long_parent / ('a' * (511 - len(os.fsencode(long_parent)) - 1))
        long_archive.write_bytes(b'previous long-path export')
        run('zip', source, long_archive, 0)
        assert long_archive.read_bytes() == b'previous long-path export'

        # Failure after creating our temporary must still clean up our file.
        special_source = work / 'special-source'
        special_source.mkdir()
        os.mkfifo(special_source / 'pipe')
        failed_archive = work / 'special.zip'
        failed_archive.write_bytes(b'previous special export')
        run('zip', special_source, failed_archive, 0)
        assert failed_archive.read_bytes() == b'previous special export'
        assert not list(work.glob('special.zip.tmp.*'))
        assert stat.S_ISFIFO((special_source / 'pipe').stat().st_mode)

        # Recursive collection must propagate a child's path-format failure.
        long_source = work / 'long-source'
        long_child = long_source
        long_source.mkdir()
        while len(os.fsencode(long_child)) < 512:
            long_child /= 'd' * 100
            long_child.mkdir()
        (long_child / 'keep').write_bytes(b'long source')
        run('zip', long_source, failed_archive, 0)
        assert failed_archive.read_bytes() == b'previous special export'
        assert (long_child / 'keep').read_bytes() == b'long source'
        assert not list(work.glob('special.zip.tmp.*'))

        (occupied_output / 'ab').rmdir()
        (occupied_output / 'ab').symlink_to(work / 'absent-link-target')
        run('unzip', valid, occupied_output, 0)
        assert (occupied_output / 'ab').is_symlink()
        assert not (work / 'absent-link-target').exists()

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
