/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlive_debug.h"
#include "splash.hpp"
#include "core.h"
#include "kdenlivesettings.h"
#include "mltconnection.h"
#include "doc/kthumb.h"
#include "project/projectmanager.h"
#include <QCryptographicHash>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QRegularExpression>
#include <QStandardPaths>

#include <mlt++/Mlt.h>

#include <KColorSchemeManager>
#include <KColorSchemeModel>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <QDir>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

Splash::Splash(const QString version, const QStringList urls, const QStringList profileIds, const QStringList profileNames, bool showWelcome, bool firstRun,
               bool showCrashRecovery, bool wasUpgraded, QObject *parent)
    : QObject(parent)
    , m_showWelcome(showWelcome)
    , m_hasCrashRecovery(showCrashRecovery)
    , m_wasUpgraded(wasUpgraded)
{
    m_engine = new QQmlApplicationEngine(this);
    KLocalization::setupLocalizedContext(m_engine);
    qCDebug(KDENLIVE_LOG) << "CREATING SPLASH SCREEN";

    QStringList fileNames;
    for (auto &s : urls) {
        QFileInfo info(s);
        fileNames.append(QFileInfo(s).fileName());
    }
    if (firstRun) {
        // Default to dark palette on first run
        switchPalette(true);
    } else {
        // Initialize SchemeManager to ensure correct color scheme on start
        KColorSchemeManager::instance();
    }

    if (showWelcome) {
        bool isPalFps = ProjectManager::getDefaultProjectFormat().endsWith(QLatin1String("_25"));
        m_engine->setInitialProperties({{"version", version},
                                        {"fileNames", fileNames},
                                        {"urls", urls},
                                        {"profileIds", profileIds},
                                        {"profileNames", profileNames},
                                        {"palFps", isPalFps},
                                        {"firstRun", firstRun},
                                        {"crashRecovery", m_hasCrashRecovery},
                                        {"wasUpgraded", m_wasUpgraded}});
    } else {
        m_engine->setInitialProperties({{"version", version}, {"crashRecovery", m_hasCrashRecovery}, {"wasUpgraded", m_wasUpgraded}});
    }
    m_engine->load(showWelcome ? QUrl(QStringLiteral("qrc:/qt/qml/org/verna/verna/Splash.qml"))
                               : QUrl(QStringLiteral("qrc:/qt/qml/org/verna/verna/Simplesplash.qml")));
    m_rootObject = m_engine->rootObjects().at(0);
    if (showWelcome) {
        connect(m_rootObject, SIGNAL(openBlank()), this, SIGNAL(openBlank()));
        connect(m_rootObject, SIGNAL(openOtherFile()), this, SIGNAL(openOtherFile()));
        connect(m_rootObject, SIGNAL(closeApp()), this, SIGNAL(closeApp()));
        connect(m_rootObject, SIGNAL(openFile(QString)), this, SIGNAL(openFile(QString)));
        connect(m_rootObject, SIGNAL(openLink(QString)), this, SIGNAL(openLink(QString)));
        connect(m_rootObject, SIGNAL(openTemplate(QString)), this, SIGNAL(openTemplate(QString)));
        connect(m_rootObject, SIGNAL(showWelcome(bool)), this, SLOT(updateWelcomeDisplay(bool)));
        connect(m_rootObject, SIGNAL(switchPalette(bool)), this, SLOT(switchPalette(bool)));
        connect(m_rootObject, SIGNAL(clearHistory()), this, SLOT(clearHistory()));
        connect(m_rootObject, SIGNAL(clearProfiles()), this, SLOT(clearProfiles()));
        connect(m_rootObject, SIGNAL(forgetFile(QString)), this, SLOT(forgetFile(QString)));
        connect(m_rootObject, SIGNAL(forgetProfile(QString)), this, SLOT(forgetProfile(QString)));

        // All signals should also trigger a release lock
        connect(m_rootObject, SIGNAL(resetConfig()), this, SIGNAL(resetConfig()));
        connect(m_rootObject, SIGNAL(openBlank()), this, SIGNAL(releaseLock()));
        connect(m_rootObject, SIGNAL(openOtherFile()), this, SIGNAL(releaseLock()));
        connect(m_rootObject, SIGNAL(openFile(QString)), this, SIGNAL(releaseLock()));
        connect(m_rootObject, SIGNAL(openTemplate(QString)), this, SIGNAL(releaseLock()));
        connect(m_rootObject, SIGNAL(firstStart(QString, QString, bool, int, int)), this, SIGNAL(releaseLock()));
        connect(m_rootObject, SIGNAL(firstStart(QString, QString, bool, int, int)), this, SIGNAL(firstStart(QString, QString, bool, int, int)));
    } else {
        if (m_hasCrashRecovery || m_wasUpgraded) {
            connect(m_rootObject, SIGNAL(resetConfig()), this, SIGNAL(resetConfig()));
            connect(m_rootObject, SIGNAL(openLink(QString)), this, SIGNAL(openLink(QString)));
            connect(m_rootObject, SIGNAL(openBlank()), this, SIGNAL(openBlank()));
            connect(m_rootObject, SIGNAL(openBlank()), this, SIGNAL(releaseLock()));
        }
    }
    if (m_wasUpgraded) {
        const QStringList currentVersion = version.split(QLatin1Char('.'));
        if (currentVersion.length() == 3) {
            // Store latest version
            KdenliveSettings::setLastSeenVersionMajor(currentVersion.at(0).toInt());
            KdenliveSettings::setLastSeenVersionMinor(currentVersion.at(1).toInt());
            KdenliveSettings::setLastSeenVersionMicro(currentVersion.at(2).toInt());
        }
    }
    qApp->processEvents(QEventLoop::AllEvents);
    if (!urls.isEmpty()) {
        // Initialize MLT on the GUI thread before any worker creates a producer.
        MltConnection::getMltRepository();
        m_datesCheck = QtConcurrent::run(&Splash::calculateDates, this, urls);
    }
}

Splash::~Splash()
{
    m_datesCheck.cancel();
    m_datesCheck.waitForFinished();
}

bool Splash::welcomeDisplayed() const
{
    return m_showWelcome;
}

namespace {
/** Cache file for the start window thumbnail of a recent project. */
QString recentThumbPath(const QString &file)
{
    const QFileInfo info(file);
    const QString key = file + QLatin1Char('|') + QString::number(info.size()) + QLatin1Char('|') +
                        QString::number(info.lastModified().toMSecsSinceEpoch());
    const QString name = QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex()) + QStringLiteral(".png");
    return QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).filePath(QStringLiteral("recent-thumbs/") + name);
}

/** Frame size ratio of a project file, read from its profile tag. Defaults to 16:9. */
QSize projectThumbSize(const QString &file)
{
    QFile f(file);
    if (f.open(QIODevice::ReadOnly)) {
        const QString head = QString::fromUtf8(f.read(4096));
        const QRegularExpression re(QStringLiteral("width=.(\\d+).{0,40}height=.(\\d+)."));
        const auto match = re.match(head);
        if (match.hasMatch()) {
            const int w = match.captured(1).toInt();
            const int h = match.captured(2).toInt();
            if (w > 0 && h > 0) {
                return QSize(320, qBound(80, 320 * h / w, 320));
            }
        }
    }
    return QSize(320, 180);
}

/** First frame of a project, rendered by MLT. An empty image when it cannot be read. */
QImage projectThumb(const QString &file)
{
    const QFileInfo info(file);
    if (!info.exists() || info.size() == 0 || info.size() > 200 * 1024 * 1024) {
        return {};
    }
    Mlt::Profile profile;
    Mlt::Producer producer(profile, file.toUtf8().constData());
    if (!producer.is_valid()) {
        return {};
    }
    const QSize size = projectThumbSize(file);
    const QImage image = KThumb::getFrame(producer, 0, size.width(), size.height());
    if (image.isNull() || image.width() <= 0) {
        return {};
    }
    return image.scaled(size, Qt::KeepAspectRatioByExpanding);
}
} // namespace

/** Drop cached start-window thumbnails beyond the newest 150 files. */
void pruneRecentThumbCache()
{
    const QDir dir(QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).filePath(QStringLiteral("recent-thumbs")));
    const auto infos = dir.entryInfoList(QDir::Files, QDir::Time);
    for (int i = 150; i < infos.size(); ++i) {
        QFile::remove(infos.at(i).absoluteFilePath());
    }
}

void Splash::calculateDates(QPromise<int> &promise, const QStringList filesList) const
{
    pruneRecentThumbCache();
    QLocale locale;
    int ix = 0;
    for (auto &s : filesList) {
        if (promise.isCanceled()) {
            return; // Exit cleanly
        }
        QMetaObject::invokeMethod(m_rootObject, "updateDate", Q_ARG(QVariant, ix),
                                  Q_ARG(QVariant, locale.toString(QFileInfo(s).lastModified(), "dd/MM/yy HH:mm")));
        const QString thumb = recentThumbPath(s);
        if (QFileInfo::exists(thumb)) {
            QMetaObject::invokeMethod(m_rootObject, "updateThumb", Q_ARG(QVariant, ix),
                                      Q_ARG(QVariant, QUrl::fromLocalFile(thumb).toString()));
        } else if (!promise.isCanceled()) {
            const QImage image = projectThumb(s);
            if (!image.isNull()) {
                QDir().mkpath(QFileInfo(thumb).absolutePath());
                if (image.save(thumb, "PNG")) {
                    QMetaObject::invokeMethod(m_rootObject, "updateThumb", Q_ARG(QVariant, ix),
                                              Q_ARG(QVariant, QUrl::fromLocalFile(thumb).toString()));
                }
            }
        }
        ix++;
    }
}

bool Splash::hasCrashRecovery() const
{
    return m_hasCrashRecovery;
}

bool Splash::hasEventLoop() const
{
    return m_hasCrashRecovery || m_showWelcome || (!m_showWelcome && m_wasUpgraded);
}

bool Splash::wasUpgraded() const
{
    return m_wasUpgraded;
}

void Splash::updateWelcomeDisplay(bool show)
{
    KdenliveSettings::setShowWelcome(show);
}

void Splash::hideSplash()
{
    QMetaObject::invokeMethod(m_rootObject, "hideWindow");
    m_datesCheck.cancel();
}

void Splash::fadeOutAndDelete()
{
    QMetaObject::invokeMethod(m_rootObject, "close");
    // Plan deletion
    QTimer::singleShot(100, this, &Splash::deleteLater);
}

void Splash::fadeOut()
{
    QMetaObject::invokeMethod(m_rootObject, "fade");
}

void Splash::setReady()
{
    QMetaObject::invokeMethod(m_rootObject, "enableActions");
}

void Splash::switchPalette(bool dark)
{
    KColorSchemeManager::instance()->activateSchemeId(dark ? QStringLiteral("VernaDark") : QString());
}

void Splash::showProgressMessage(const QString &message, int)
{
    QMetaObject::invokeMethod(m_rootObject, "displayProgress", Qt::DirectConnection, Q_ARG(QVariant, message));
    qApp->processEvents();
}

void Splash::clearHistory()
{
    KConfigGroup history(KSharedConfig::openConfig(), "Recent Files");
    history.deleteGroup();
}

void Splash::forgetFile(const QString &path)
{
    KConfigGroup history(KSharedConfig::openConfig(), "Recent Files");
    auto entries = history.entryMap();
    QString entryName;
    for (auto i = entries.cbegin(), end = entries.cend(); i != end; ++i) {
        if (i.value() == path) {
            entryName = i.key();
            break;
        }
    }
    if (!entryName.isEmpty()) {
        history.deleteEntry(entryName);
        entryName.replace(QStringLiteral("File"), QStringLiteral("Name"));
        history.deleteEntry(entryName);
    }
}

void Splash::forgetProfile(const QString &path)
{
    KConfigGroup history(KSharedConfig::openConfig(), "Recent Profiles");
    QStringList profileIds = history.readEntry("recentProfiles").split(QLatin1Char(','));
    QStringList profileNames = history.readEntry("recentProfileNames").split(QLatin1Char(','));
    int ix = profileIds.indexOf(path);
    if (ix > -1) {
        profileIds.removeAt(ix);
        if (profileNames.size() > ix) {
            profileNames.removeAt(ix);
        }
        history.writeEntry("recentProfiles", profileIds);
        history.writeEntry("recentProfileNames", profileNames);
    }
}

void Splash::clearProfiles()
{
    KConfigGroup history(KSharedConfig::openConfig(), "Recent Profiles");
    history.deleteGroup();
}
