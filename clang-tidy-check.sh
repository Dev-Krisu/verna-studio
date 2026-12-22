#!/bin/bash
# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: Kdenlive contributors
#
# Non-destructive clang-tidy check over the whole project.
# Unlike tidy.sh, this does NOT rewrite any file: it only reports findings and
# exits non-zero if there are any, so it can gate CI (see .gitlab-ci.yml).
#
# Usage: ./clang-tidy-check.sh [path/to/compile_commands.json]
# Requires a configured build with CMAKE_EXPORT_COMPILE_COMMANDS=ON (enabled
# by default since the CMakeLists.txt change that introduced this script).
set -o pipefail

if ! command -v clang-tidy >/dev/null 2>&1; then
    echo "clang-tidy not found; install it (e.g. 'zypper install clang-tools' or 'apt install clang-tidy') and re-run" >&2
    exit 1
fi

if [ -n "$1" ]; then
    DB="$1"
else
    DB=$(find . -maxdepth 4 -name compile_commands.json 2>/dev/null | head -n1)
fi
if [ -z "$DB" ] || [ ! -f "$DB" ]; then
    echo "compile_commands.json not found. Configure the project first, e.g.:" >&2
    echo "  cmake -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DBUILD_TESTING=OFF" >&2
    exit 1
fi

# Restrict to first-party sources: skip vendored code, tests, fuzzing harnesses
FILES=$(python3 - "$DB" <<'EOF'
import json, os, sys
db = json.load(open(sys.argv[1]))
skip = ('/lib/external/', '/tests/', '/fuzzer/', '/testingArea/', '/appiumtests/')
files = sorted({os.path.abspath(e['file']) for e in db if not any(s in e['file'] for s in skip)})
print('\n'.join(files))
EOF
)

COUNT=$(printf '%s' "$FILES" | grep -c . || true)
echo "Running $(clang-tidy --version 2>/dev/null | sed -n 's/.*version /clang-tidy /p') on $COUNT files (checks from .clang-tidy)..."
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 4)}

printf '%s\n' "$FILES" | xargs -P "$JOBS" -n 1 clang-tidy -p "$(dirname "$DB")" --quiet > clang-tidy.log 2>&1
STATUS=$?

FINDINGS=$(grep -c "warning:" clang-tidy.log || true)
echo "clang-tidy finished (exit $STATUS): $FINDINGS findings, full log in clang-tidy.log"
if [ "$FINDINGS" -gt 0 ]; then
    head -n 50 clang-tidy.log
    echo "... (see clang-tidy.log for the complete report)"
    exit 1
fi
exit 0
