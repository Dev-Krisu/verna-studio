# SPDX-FileCopyrightText: 2026 Verna Studio contributors
# SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
"""Check Verna's own view of the effects in a portable installation."""

import json
from pathlib import Path
import sys


def check_setup(report, package_type):
    setup = json.loads(report.read_text(encoding="utf-8"))
    if setup["packageType"] != package_type:
        raise RuntimeError(f"Unexpected package type: {setup['packageType']!r}")
    for group, required in (
        ("enabledEffects", {"verna.blur", "verna.circle", "verna.pixels"}),
        ("enabledTransitions", {"dissolve", "verna.circle", "verna.spin"}),
    ):
        print(group, len(setup[group]))
        missing = required.difference(setup[group])
        if missing:
            raise RuntimeError(f"Missing {group} in portable build: {sorted(missing)}")


if __name__ == "__main__":
    check_setup(Path(sys.argv[1]), sys.argv[2])
