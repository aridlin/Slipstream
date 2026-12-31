"""Put the original 256px PNG directly into a Windows icon container."""
from pathlib import Path
from struct import pack, unpack
import sys
png = Path(sys.argv[1]).read_bytes()
assert png[:8] == b'\x89PNG\r\n\x1a\n' and unpack('>II', png[16:24]) == (256, 256)
header = pack('<HHHBBBBHHII', 0, 1, 1, 0, 0, 0, 0, 1, 32, len(png), 22)
Path(sys.argv[2]).write_bytes(header + png)
