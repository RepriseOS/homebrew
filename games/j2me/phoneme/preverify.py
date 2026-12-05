#!/usr/bin/env python3
"""Pass class names explicitly to the 32-bit Sun preverifier."""

import os
import sys
from pathlib import Path

args = sys.argv[1:]
if Path(args[-1]).is_dir():
    directory = Path(args.pop()).resolve()
    index = args.index("-classpath") + 1
    args[index] = os.pathsep.join((str(directory), args[index]))
    args.extend(
        str(p.relative_to(directory).with_suffix("")).replace("/", ".")
        for p in sorted(directory.rglob("*.class"))
    )
binary = os.environ["JVMWorkSpace"] + "/build/share/bin/linux_i386/preverify"
os.execv(binary, [binary, *args])
