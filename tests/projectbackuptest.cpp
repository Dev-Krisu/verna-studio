/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"
#include "doc/projectbackup.h"
#include "project/dialogs/backupwidget.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>

TEST_CASE("Restore cannot open a hidden backup", "[Backup]")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    QDir dir(tmp.path());
    REQUIRE(dir.mkdir(QStringLiteral(".backup")));
    const QString fileName = dir.filePath(QStringLiteral(".backup/Sunset-424242-2026-03-16-18-32.verna"));
    QFile f(fileName);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.close();
    BackupWidget dialog(QUrl::fromLocalFile(dir.filePath(QStringLiteral("Sunset.verna"))), QUrl::fromLocalFile(dir.path()), QStringLiteral("424242"));
    auto *open = dialog.buttonBox->button(QDialogButtonBox::Open);
    REQUIRE(dialog.selectedFile() == fileName);
    REQUIRE(open->isEnabled());
    dialog.search_list->setText(QStringLiteral("nothing matches"));
    REQUIRE(dialog.selectedFile().isEmpty());
    REQUIRE_FALSE(open->isEnabled());
    dialog.search_list->clear();
    REQUIRE(dialog.selectedFile() == fileName);
    REQUIRE(open->isEnabled());
}

TEST_CASE("A failed backup does not remove a working copy", "[Backup]")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    const QString source = tmp.filePath(QStringLiteral("source"));
    const QString destination = tmp.filePath(QStringLiteral("destination"));
    QFile f(source);
    REQUIRE(f.open(QIODevice::WriteOnly));
    const QByteArray payload(102400, 'v');
    REQUIRE(f.write(payload) == payload.size());
    f.close();
    REQUIRE(ProjectBackup::copy(source, destination));
    REQUIRE(f.remove());
    REQUIRE_FALSE(ProjectBackup::copy(source, destination));
    QFile backup(destination);
    REQUIRE(backup.open(QIODevice::ReadOnly));
    REQUIRE(backup.readAll() == payload);
}

TEST_CASE("Backup retention separates old files and respects literal names", "[Backup]")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    QDir dir(tmp.path());
    const auto now = QDateTime::currentDateTime();
    for (int i = 0; i < 24; ++i) {
        const QString name = QStringLiteral("[AB]-123-2026-03-16-18-%1.verna").arg(i, 2, 10, QLatin1Char('0'));
        QFile file(dir.filePath(name));
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.setFileTime(now.addSecs(i < 21 ? -i * 60 : -10 * 86400 - i), QFileDevice::FileModificationTime));
        file.close();
        REQUIRE(file.copy(dir.filePath(QStringLiteral("A") + name.mid(4))));
    }
    ProjectBackup::prune(dir.path(), QStringLiteral("[AB]"), QStringLiteral("123"));
    REQUIRE(dir.entryList({QStringLiteral("A-*.verna")}, QDir::Files).size() == 24);
    REQUIRE(dir.entryList(QDir::Files).size() == 24 + 11 + 3);
    REQUIRE(dir.exists(QStringLiteral("[AB]-123-2026-03-16-18-00.verna")));
    REQUIRE(dir.exists(QStringLiteral("[AB]-123-2026-03-16-18-23.verna")));
}
