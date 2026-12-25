/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "titlefonts.h"

#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>

void TitleFonts::provide()
{
#if defined(Q_OS_LINUX)
    const char *variable = "FONTCONFIG_FILE";
    const QString fonts = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("kdenlive/fonts"), QStandardPaths::LocateDirectory);
    const QDir cache(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/kdenlive"));
    if (fonts.isEmpty() || qEnvironmentVariableIsSet(variable) || !cache.mkpath(QStringLiteral("."))) {
        return;
    }
    // The name must not be fonts.conf, otherwise the file would include itself
    QSaveFile file(cache.filePath(QStringLiteral("title-fonts.conf")));
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    file.write(QStringLiteral("<?xml version=\"1.0\"?>\n<!DOCTYPE fontconfig SYSTEM \"fonts.dtd\">\n<fontconfig>\n"
                              "  <include ignore_missing=\"yes\">fonts.conf</include>\n  <dir>%1</dir>\n</fontconfig>\n")
                   .arg(fonts.toHtmlEscaped())
                   .toUtf8());
    if (file.commit()) {
        qputenv(variable, file.fileName().toUtf8());
    }
#endif
}
