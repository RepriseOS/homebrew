"""Generate checksums of the bytes phoneME reads from the packaged JAR."""

import sys
import zlib
from pathlib import Path

page_size = 4096
data = Path(sys.argv[1]).read_bytes()
checks = [zlib.adler32(data[i : i + page_size]) for i in range(0, len(data), page_size)]
lines = [
    f"enum {{ ARCHIVE_BYTES = {len(data)}, PAGE_BYTES = {page_size} }};",
    "static const uint32_t archive_checks[] = {",
]
for i in range(0, len(checks), 8):
    lines.append("    " + ", ".join(f"0x{x:08x}u" for x in checks[i : i + 8]) + ",")
Path(sys.argv[2]).write_text("\n".join([*lines, "};", ""]))
