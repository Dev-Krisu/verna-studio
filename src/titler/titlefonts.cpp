/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "titlefonts.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace
{
QString findBundledFontsDir()
{
    // Installed data lives in <prefix>/share/verna/fonts on Linux and in
    // <app>/data/verna/fonts in the Windows portable package. QStandardPaths
    // searches both the application directory and its data subdirectory on
    // Windows, which keeps this working before the application object exists.
    QString fonts = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("verna/fonts"), QStandardPaths::LocateDirectory);
    if (!fonts.isEmpty()) {
        return fonts;
    }
    fonts = QDir(QCoreApplication::applicationDirPath() + QStringLiteral("/data/verna/fonts")).absolutePath();
    if (QFileInfo::exists(fonts)) {
        return fonts;
    }
    return {};
}

QStringList bundledFontFiles(const QString &fontsDir)
{
    return QDir(fontsDir).entryList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files);
}

#ifdef Q_OS_WIN
// Registers a font for the current user. Windows 10 1809 and newer load
// per-user fonts from %LOCALAPPDATA%\Microsoft\Windows\Fonts, but the file has
// to be listed in HKCU as well. Child processes such as melt.exe and
// verna_render.exe pick the fonts up after WM_FONTCHANGE is broadcast.
void registerWindowsFonts(const QString &fontsDir)
{
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    if (localAppData.isEmpty()) {
        return;
    }
    const QString userFontsDir = QDir::toNativeSeparators(localAppData + QStringLiteral("/Microsoft/Windows/Fonts"));
    if (!QDir().mkpath(userFontsDir)) {
        return;
    }

    HKEY key = nullptr;
    const QString registryPath = QStringLiteral("Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts");
    if (RegCreateKeyExW(HKEY_CURRENT_USER, reinterpret_cast<LPCWSTR>(registryPath.utf16()), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return;
    }

    bool registered = false;
    const QStringList files = bundledFontFiles(fontsDir);
    for (const QString &file : files) {
        const QString source = QDir(fontsDir).filePath(file);
        const QString target = QDir(userFontsDir).filePath(file);
        const QFileInfo sourceInfo(source);
        const QFileInfo targetInfo(target);
        bool copied = targetInfo.exists() && targetInfo.size() == sourceInfo.size();
        if (!copied) {
            QFile::remove(target);
            copied = QFile::copy(source, target);
        }
        if (!copied) {
            continue;
        }

        // The value name is what the Windows font installer would use. Windows
        // reads the actual family name from the font file itself.
        const QString valueName = sourceInfo.completeBaseName() + QStringLiteral(" (TrueType)");
        // REG_SZ via RegSetValueExW expects a UTF-16 string.
        const std::wstring valueData = QDir::toNativeSeparators(target).toStdWString();
        if (RegSetValueExW(key, reinterpret_cast<LPCWSTR>(valueName.utf16()), 0, REG_SZ,
                           reinterpret_cast<const BYTE *>(valueData.c_str()),
                           static_cast<DWORD>((valueData.size() + 1) * sizeof(wchar_t)))
            == ERROR_SUCCESS) {
            registered = true;
        }
        AddFontResourceExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(target).utf16()), FR_PRIVATE, nullptr);
    }
    RegCloseKey(key);

    if (registered) {
        // Ask running applications (and our own child processes) to reload
        // their font lists.
        DWORD recipients = BSM_ALLCOMPONENTS;
        BroadcastSystemMessageW(BSF_POSTMESSAGE, &recipients, WM_FONTCHANGE, 0, 0);
    }
}
#endif
} // namespace

void TitleFonts::provide()
{
#ifdef Q_OS_WIN
    const QString fonts = findBundledFontsDir();
    if (!fonts.isEmpty()) {
        registerWindowsFonts(fonts);
    }
#elif defined(Q_OS_LINUX)
    const char *variable = "FONTCONFIG_FILE";
    const QString fonts = findBundledFontsDir();
    const QDir cache(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/verna"));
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
