#!/usr/bin/env python3
# SPDX-FileCopyrightText: none
# SPDX-License-Identifier: CC0-1.0
"""Report the errors found in the build logs as GitHub annotations."""

import re
import sys
from pathlib import Path

START = r"PROBLEM|^#\d+ |received signal|ASSERT|Error:|TypeError|KXMLGUI|SDL|audio driver"

PATTERNS = {
    "configure.log": r"CMake Error|Could NOT find|not found",
    "build.log": r"error:|undefined reference|FAILED:|ld returned|Error:",
    "start-desktop.log": START,
    "start-laptop.log": START,
    "test.log": r"FAILED|\*\*\*|tests passed|SIGSEGV|SIGABRT|ASSERT|Assertion|terminate called|Failed\b",
}
CONTEXT = {"configure.log": 6, "build.log": 3, "start-desktop.log": 1, "start-laptop.log": 1, "test.log": 5}
CHUNK = 3500
MAX_CHUNKS = 9  # GitHub shows at most 10 annotations of a type per step


def escape(text):
    return text.replace("%", "%25").replace("\r", "").replace("\n", "%0A")


chunks = []
for name in sys.argv[1:]:
    path = Path(name)
    if not path.exists():
        continue
    # Compiler command lines are huge and not useful here
    lines = [line for line in path.read_text(errors="replace").splitlines() if not re.match(r"(ccache |: && )", line)]
    pattern = re.compile(PATTERNS[path.name])
    context = CONTEXT[path.name]
    wanted = set()
    seen = set()
    for number, line in enumerate(lines):
        if pattern.search(line) and line not in seen:
            seen.add(line)
            wanted.update(range(number, min(number + context, len(lines))))
    text = "\n".join(lines[i][:300] for i in sorted(wanted))
    chunks += [(path.name, text[i : i + CHUNK]) for i in range(0, len(text), CHUNK)]

for name, chunk in chunks[:MAX_CHUNKS]:
    print(f"::error title={name}::{escape(chunk)}")
if len(chunks) > MAX_CHUNKS:
    print(f"{len(chunks) - MAX_CHUNKS} more parts omitted, see the uploaded logs")
