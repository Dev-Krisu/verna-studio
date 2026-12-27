/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#pragma once

#include <QString>

namespace ProjectBackup {
// The worker owns these values. The user can close or rename the project immediately after saving.
void prune(const QString &directory, const QString &project, const QString &documentId);
bool copy(const QString &source, const QString &destination);
}
