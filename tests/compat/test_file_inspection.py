"""Independent wire fixtures exercise framing, not gameplay payload validation."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
root = Path(__file__).resolve().parents[2]


def inspect(path, kind, fields='tg'):
    result = subprocess.run([str(exe), str(path), kind, fields], capture_output=True,
                            text=True, check=True, timeout=10)
    return [int(value) for value in result.stdout.split()]


def record(kind, data):
    return struct.pack('<H', (kind << 10) | len(data)) + data


def bof(kind, player, multi=False, turn=42, generation=3, game=123456):
    return record(8, struct.pack('<4si4H', b'J3J3', game, (2 << 12) | (85 << 5),
                                 turn, player & 31, kind | (int(multi) << 10) | (generation << 13)))


def segment(turn, *, multi=False, generation=3, game=123456, player=0, kind=3, trailer=None,
            body=record(6, bytes(12))):
    return (bof(kind, player, multi, turn, generation, game) + body +
            record(0, struct.pack('<H', turn if trailer is None else trailer)))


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

    # Combined turns report the final segment's requested fields. Generation
    # can change from one year to the next, and an older save can skip a year.
    first = segment(42, multi=True)
    player = record(6, bytes(12))
    second = segment(43, generation=5, body=record(31, bytes(14)) + record(39, b'') + player)
    last = segment(45, generation=6)
    path.write_bytes(first)
    assert inspect(path, 'm1') == [1, 123456, 42, 3, 1]
    path.write_bytes(first + second + last)
    for fields, expected in [('', [1, 123456, -1, -1, 1]),
                             ('t', [1, 123456, 45, -1, 1]),
                             ('g', [1, 123456, -1, 6, 1]),
                             ('tg', [1, 123456, 45, 6, 1])]:
        assert inspect(path, 'm1', fields) == expected
    assert path.read_bytes() == first + second + last

    for damaged in (segment(42) + second, first + second[:-1], first + second + b'extra',
                    first[:-4] + second, first + segment(43, game=123457),
                    first + segment(43, player=1), first + segment(43, kind=2),
                    first + segment(42), first + segment(41), first + segment(43, trailer=44),
                    segment(42, multi=True, trailer=41) + second,
                    first + segment(43, body=b''), first + segment(43, body=record(6, b'')),
                    first + segment(43, body=record(6, bytes(8))),
                    first + segment(43, body=player + record(20, b'payload') + player),
                    first + segment(43, body=record(20, b'payload')),
                    first + segment(43, body=record(39, b'x') + player),
                    first + second + segment(44, body=record(39, b'x') + player),
                    first + segment(43, body=player + record(39, b'x')),
                    first + segment(43, body=player + record(31, bytes(14))),
                    first + segment(43, body=player + record(6, b'')),
                    first + segment(43, body=record(31, b'x') + player)):
        path.write_bytes(damaged)
        assert inspect(path, 'm1', '') == [0]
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
