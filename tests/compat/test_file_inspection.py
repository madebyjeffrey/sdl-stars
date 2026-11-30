"""Independent wire fixtures exercise framing, not gameplay payload validation."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[2]


def inspect(path, kind, fields='tg'):
    result = subprocess.run([str(exe), path.name, kind, fields], cwd=path.parent,
                            capture_output=True, text=True, check=True, timeout=10)
    return [int(value) for value in result.stdout.split()]


def record(kind, data):
    return struct.pack('<H', (kind << 10) | len(data)) + data


def bof(kind, player, multi=False, turn=42, generation=3):
    return record(8, struct.pack('<4si4H', b'J3J3', 123456, (2 << 12) | (85 << 5),
                                 turn, player & 31, kind | (int(multi) << 10) | (generation << 13)))


with tempfile.TemporaryDirectory(prefix='stars-file-inspection-') as temporary:
    path = Path(temporary) / 'fixture'
    turn = bof(3, 0) + record(20, b'payload') + record(0, struct.pack('<H', 99))
    universe = bof(0, -1) + record(7, bytes(64)) + bytes(4 * 3) + record(0, b'\0\0')
    for kind, data in [('m1', turn), ('xy', universe),
                       ('hst', bof(2, -1) + record(20, b'payload') + record(0, b'\0\0')),
                       ('x1', bof(1, 0) + record(20, b'payload') + record(0, b'')),
                       ('h1', bof(4, 0) + record(20, b'payload') + record(0, b''))]:
        path.write_bytes(data)
        for fields, expected in [('', [1, 123456, -1, -1, 0]),
                                 ('t', [1, 123456, 42, -1, 0]),
                                 ('g', [1, 123456, -1, 3, 0]),
                                 ('tg', [1, 123456, 42, 3, 0])]:
            assert inspect(path, kind, fields) == expected
        assert path.read_bytes() == data
        assert inspect(path, 'm2') == [0]

    # Each appended segment carries its own roster, year and generation.
    def segment(year, generation):
        return (bof(3, 0, True, year, generation) + record(6, bytes(12)) +
                record(20, b'payload') + record(0, struct.pack('<H', year)))

    earlier = segment(42, 3)
    latest = segment(99, 4)
    path.write_bytes(earlier + latest)
    assert inspect(path, 'm1') == [1, 123456, 99, 4, 1]
    assert inspect(path, 'm1', 'g') == [1, 123456, -1, 4, 1]
    for damaged in (earlier + earlier, earlier + latest[:-1], earlier + latest + b'x',
                    earlier + latest[:-2] + struct.pack('<H', 42)):
        path.write_bytes(damaged)
        assert inspect(path, 'm1') == [0]

    invalid = [b'', turn[:17], turn[:-1], turn + b'extra',
               turn[:18] + record(0, b''), turn[:18] + record(0, b'x'),
               turn[:18] + struct.pack('<H', (20 << 10) | 1023) + b'x']
    for offset, replacement in [(0, struct.pack('<H', (8 << 10) | 15)),
                                 (2, b'WRNG'), (6, bytes(4)),
                                 (10, struct.pack('<H', (2 << 12) | (84 << 5))),
                                 (14, struct.pack('<H', 1)), (16, struct.pack('<H', 2))]:
        damaged = bytearray(turn)
        damaged[offset:offset + len(replacement)] = replacement
        invalid.append(damaged)
    for data in invalid:
        path.write_bytes(data)
        assert inspect(path, 'm1') == [0], bytes(data).hex()

    # Every truncation of a complete record sequence must fail, including an
    # otherwise valid sequence missing its EOF entirely or half of its header.
    for length in range(len(turn)):
        path.write_bytes(turn[:length])
        assert inspect(path, 'm1') == [0], length
    for offset, value in ((0, (7 << 10) | 16), (10, (3 << 12) | (85 << 5))):
        damaged = bytearray(turn)
        struct.pack_into('<H', damaged, offset, value)
        path.write_bytes(damaged)
        assert inspect(path, 'm1') == [0]

    # Payload interpretation belongs to the game loader. Inspection accepts
    # unknown, correctly framed records, including zero and maximum lengths.
    path.write_bytes(bof(3, 0) + record(63, b'') + record(63, bytes(1023)) + record(0, b'\0\0'))
    assert inspect(path, 'm1') == [1, 123456, 42, 3, 0]
    for count in (0, 999):
        path.write_bytes(bof(0, -1) + record(7, bytes(64)) + bytes(4 * count) + record(0, b'\0\0'))
        assert inspect(path, 'xy') == [1, 123456, 42, 3, 0]
    for offset, value in ((18, (7 << 10) | 63), (len(universe) - 4, (1 << 10) | 2),
                          (len(universe) - 4, 1)):
        damaged = bytearray(universe)
        struct.pack_into('<H', damaged, offset, value)
        path.write_bytes(damaged)
        assert inspect(path, 'xy') == [0]
    path.write_bytes(bof(0, -1) + record(0, b'\0\0'))
    assert inspect(path, 'xy') == [0]

    # Public stream readers must reject short input while leaving ownership
    # with the caller; the harness verifies position and closes each stream.
    for kind, payload in (('hdr', turn[:2]), ('bof', turn[2:18])):
        for length in range(len(payload) + 1):
            path.write_bytes(payload[:length])
            assert inspect(path, kind) == [int(length == len(payload)), length]

    for data in (universe[:-1], universe + b'x', universe[:18] + record(6, bytes(64)) + universe[84:],
                 bof(0, -1) + record(7, bytes(64)) + bytes(4 * 1000) + record(0, b'\0\0')):
        path.write_bytes(data)
        assert inspect(path, 'xy') == [0]
    assert inspect(Path(temporary) / 'missing', 'm1') == [0]

    # Real native-baseline files establish compatibility beyond synthetic records.
    fixture = root / 'tests/scaffold/fixtures/regression/native/oneai2/checkpoints/010'
    for kind in ('xy', 'hst', 'm1', 'm2'):
        source = fixture / ('game.' + kind)
        data = source.read_bytes()
        lid, version, turn_number, player, flags = struct.unpack_from('<i4H', data, 6)
        assert (version >> 5) & 127 == 85
        expected_turn = struct.unpack_from('<H', data, len(data) - 2)[0] if flags & 1024 else turn_number
        assert inspect(source, kind) == [1, lid, expected_turn, flags >> 13, (flags >> 10) & 1]
        assert source.read_bytes() == data

print('Standalone file inspection: native fixtures, optional fields and malformed framing passed')
