/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "projectbackup.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>

bool ProjectBackup::copy(const QString &source, const QString &destination)
{
    // Do not remove the last good backup first, even if the new save falls in the same minute.
    QFile input(source);
    QSaveFile output(destination);
    if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly)) {
        return false;
    }
    QByteArray buffer(65536, Qt::Uninitialized);
    while (true) {
        const auto size = input.read(buffer.data(), buffer.size());
        if (size < 0 || output.write(buffer.constData(), size) != size) {
            return false;
        }
        if (size == 0) {
            return output.commit();
        }
    }
}

void ProjectBackup::prune(const QString &directory, const QString &project, const QString &documentId)
{
    if (directory.isEmpty() || project.isEmpty() || documentId.isEmpty()) {
        return;
    }
    const QString prefix = project + QLatin1Char('-') + documentId + QLatin1Char('-');
    const QRegularExpression stamp(QStringLiteral(R"(^\d{4}-\d{2}-\d{2}-\d{2}-\d{2}\.verna$)"));
    const auto files = QDir(directory).entryInfoList({QStringLiteral("*.verna")}, QDir::Files | QDir::NoSymLinks, QDir::Time);
    const QDateTime now = QDateTime::currentDateTime();
    QStringList buckets[4];
    for (const auto &file : files) {
        // Treat brackets and other wildcard characters in user filenames literally.
        if (!file.fileName().startsWith(prefix) || !stamp.match(file.fileName().mid(prefix.size())).hasMatch()) {
            continue;
        }
        const auto age = file.lastModified().secsTo(now);
        const int bucket = age < 3600 ? 0 : age < 86400 ? 1 : age < 8 * 86400 ? 2 : 3;
        buckets[bucket].append(file.absoluteFilePath());
    }
    for (const auto &paths : buckets) {
        if (paths.size() <= 20) {
            continue;
        }
        const auto step = paths.size() / 10;
        // Keep the newest, oldest and periodic snapshots in each age group.
        for (qsizetype i = 1; i + 1 < paths.size(); ++i) {
            const QString &path = paths.at(i);
            if (i % step == 0 || !QFile::remove(path)) {
                continue;
            }
            for (const auto &suffix : {QStringLiteral(".png"), QStringLiteral(".jpg"), QStringLiteral(".srt"), QStringLiteral(".ass")}) {
                QFile::remove(path + suffix);
            }
        }
    }
}
