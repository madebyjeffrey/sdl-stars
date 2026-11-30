"""Compare C++ catalogs with bytes captured from develop's C generators."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

expected = json.loads((Path(__file__).with_name("catalog_golden.json")).read_text())
arrays = {}
for line in subprocess.check_output([sys.argv[1]], text=True).splitlines():
    name, size, data = line.split()
    arrays[name] = bytes.fromhex(data)
    assert len(arrays[name]) == int(size)

frozen_messages = expected["acMSG"]["bytes"]
if len(arrays["acMSG"]) > frozen_messages:
    # Appended messages can use the padding nibble of the final old byte.
    # Restore that padding before comparing the frozen message prefix.
    lengths = arrays["acMSG"][:frozen_messages]
    last_chunk = (frozen_messages - 1) // 64 * 64
    compressed = bytearray(arrays["aMSGCmpr"][:expected["aMSGCmpr"]["bytes"]])
    if sum(lengths[last_chunk:]) % 2:
        compressed[-1] &= 0xf0
    arrays["aMSGCmpr"] = compressed
    arrays["acMSG"] = lengths
    arrays["rgcMsgArgs"] = arrays["rgcMsgArgs"][:frozen_messages]

actual = {name: {"bytes": len(data), "sha256": hashlib.sha256(data).hexdigest()} for name, data in arrays.items()}
assert actual == expected, "Catalog bytes differ: " + repr([name for name in actual if actual[name] != expected.get(name)])
print(f"Catalog bytes unchanged: {len(actual)} arrays, {sum(v['bytes'] for v in actual.values())} bytes")
