/*
    SPDX-FileCopyrightText: 2007 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "renderjob.h"
#include "kdenlive_renderer_debug.h"

#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

#include <algorithm>

RenderJob::RenderJob(const QString &render, const QString &scenelist, const QString &target, int pid, int in, int out, const QString &gifSource,
                     const QStringList &temporaryFiles, bool debugMode, QObject *parent)
    : QObject(parent)
    , m_scenelist(scenelist)
    , m_dest(target)
    , m_progress(0)
    , m_kdenlivesocket(new QLocalSocket(this))
    , m_erase(debugMode == false && (scenelist.startsWith(QDir::tempPath()) || scenelist.startsWith(QStringLiteral("xml:%1").arg(QDir::tempPath()))))
    , m_seconds(0)
    , m_frame(0)
    , m_framein(in)
    , m_frameout(out)
    , m_totalFrames(in >= 0 && out >= in ? out - in + 1 : 0)
    , m_pid(pid)
    , m_gifSource(gifSource)
    , m_temporaryFiles(temporaryFiles)
    , m_debugMode(debugMode)
    , m_renderProcess(&m_looper)
{
    m_logfile.setFileName(m_dest + QStringLiteral(".log"));
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    m_renderProcess.setProgram(render);
    m_renderProcess.setProcessEnvironment(env);
    m_renderProcess.setReadChannel(QProcess::StandardError);
    connect(&m_renderProcess, &QProcess::finished, this, &RenderJob::slotIsOver);

    // Disable VDPAU so that rendering will work even if there is a Kdenlive instance using VDPAU
    qputenv("MLT_NO_VDPAU", "1");
    if (debugMode) {
        m_args = {QStringLiteral("-loglevel"), QStringLiteral("debug"), QStringLiteral("-progress2"), QUrl::toPercentEncoding(scenelist)};
    } else {
        m_args = {QStringLiteral("-loglevel"), QStringLiteral("error"), QStringLiteral("-progress2"), QUrl::toPercentEncoding(scenelist)};
    }

    // Create a log of every render process.
    if (!m_logfile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCWarning(KDENLIVE_RENDERER_LOG) << "Unable to log to" << m_logfile.fileName();
    } else {
        m_logstream.setDevice(&m_logfile);
    }
    m_connectTimer.setSingleShot(true);
    m_connectTimer.setInterval(5000);
}

RenderJob::RenderJob(const QString &errorMessage, int pid, QObject *parent)
    : QObject(parent)
    , m_progress(0)
    , m_kdenlivesocket(new QLocalSocket(this))
    , m_pid(pid)
    , m_renderProcess(&m_looper)
{
    m_renderProcess.setReadChannel(QProcess::StandardError);
    connect(&m_renderProcess, &QProcess::finished, this, &RenderJob::slotIsOver);

    QString servername = QStringLiteral("org.verna.VernaStudio-%1").arg(m_pid);
    m_kdenlivesocket->connectToServer(servername);
    if (m_kdenlivesocket->waitForConnected(1000)) {
        QJsonObject method, args;
        args["status"] = -2;
        args["error"] = errorMessage;
        method["setRenderingFinished"] = args;
        m_kdenlivesocket->write(QJsonDocument(method).toJson());
        m_kdenlivesocket->flush();
        m_looper.quit();
    } else {
    }
    qApp->quit();
}

RenderJob::~RenderJob()
{
    if (m_kdenlivesocket->state() == QLocalSocket::ConnectedState) {
        m_kdenlivesocket->disconnectFromServer();
    }
    delete m_kdenlivesocket;
    m_logfile.close();
}

void RenderJob::slotAbort(const QString &url)
{
    if (m_dest == url) {
        slotAbort();
    }
}

void RenderJob::sendFinish(int status, const QString &error)
{
    if (m_kdenlivesocket->state() == QLocalSocket::ConnectedState) {
        QJsonObject method, args;
        args["url"] = m_dest;
        args["status"] = status;
        args["error"] = error;
        method["setRenderingFinished"] = args;
        m_kdenlivesocket->write(QJsonDocument(method).toJson());
        m_kdenlivesocket->flush();
    } else {
        if (!QFile::exists(m_dest)) {
            qCDebug(KDENLIVE_RENDERER_LOG) << "Rendering to" << m_dest << "finished. Status:" << status << "Errors: Result file does not exist!!!";
            qCDebug(KDENLIVE_RENDERER_LOG) << "JOB OUTPUT:" << m_renderProcess.readAllStandardOutput();
        } else {
            qCDebug(KDENLIVE_RENDERER_LOG) << "Rendering to" << m_dest << "finished. Status:" << status << "Errors:" << error;
        }
    }
}

void RenderJob::slotAbort()
{
    for (QProcess *process : {&m_renderProcess, &m_gifProcess}) {
        // This is not a failure, and the files can only be removed when nothing writes to them
        process->disconnect(this);
        process->kill();
        process->waitForFinished(1000);
    }
    sendFinish(-3, QString());
    if (m_erase) {
        QFile(m_scenelist).remove();
    }
    removeTemporaryFiles();
    QFile(m_dest).remove();
    m_logstream << "Job aborted by user"
                << "\n";
    m_logstream.flush();
    if (m_debugMode) {
        m_logfile.close();
    } else {
        m_logfile.remove();
    }
    qApp->quit();
}

void RenderJob::receivedStderr()
{
    QString result = QString::fromLocal8Bit(m_renderProcess.readAllStandardError());
    if (!result.contains(QLatin1Char('\n'))) {
        m_outputData.append(result);
        return;
    }
    result.prepend(m_outputData);
    m_outputData.clear();
    result = result.simplified();
    if (!result.startsWith(QLatin1String("Current Frame"))) {
        m_errorMessage.append(result + QStringLiteral("<br>"));
        m_logstream << result << "\n";
    } else {
        bool ok;
        int progress = result.section(QLatin1Char(' '), -1).toInt(&ok);
        if (!ok) {
            return;
        }
        int frame = result.section(QLatin1Char(','), 0, 0).section(QLatin1Char(' '), -1).toInt(&ok);
        if (!ok || progress <= m_progress || progress <= 0 || progress > 100 || frame < m_frame) {
            return;
        }
        m_progress = progress;
        qint64 elapsedTime = m_startTime.secsTo(QDateTime::currentDateTime());
        if (elapsedTime == m_seconds) {
            return;
        }
        m_seconds = elapsedTime;
        m_frame = frame;
        updateProgress();
    }
}

void RenderJob::updateProgress()
{
    if (m_kdenlivesocket->state() == QLocalSocket::ConnectedState) {
        QJsonObject method, args;
        args["url"] = m_dest;
        int progress = m_progress;
        if (!m_gifSource.isEmpty()) {
            // The GIF is created in the second half
            progress = (progress + (m_gifProcess.state() == QProcess::NotRunning ? 0 : 100)) / 2;
        }
        args["progress"] = progress;
        args["frame"] = m_frame;
        args["totalFrames"] = m_totalFrames;
        method["setRenderingProgress"] = args;
        m_kdenlivesocket->write(QJsonDocument(method).toJson());
        m_kdenlivesocket->flush();
#if defined(Q_OS_WIN) || defined(Q_OS_MAC)
    }
#else
    } else if (!m_connectTimer.isActive()) {
        // Linux, try to reconnect if we have a Kdenlive instance
        qCWarning(KDENLIVE_RENDERER_LOG) << "Connection to Verna Studio instance lost, trying to reconnect";
        QStringList files = QDir::temp().entryList({QStringLiteral("org.verna.VernaStudio*")}, QDir::System);
        qCDebug(KDENLIVE_RENDERER_LOG) << "Searching for possible instances, results:" << files;
        if (!files.isEmpty()) {
            qCDebug(KDENLIVE_RENDERER_LOG) << "Found possible running instance:" << files.first();
            bool ok;
            int pid = files.first().section(QLatin1Char('-'), -1).toInt(&ok);
            qCDebug(KDENLIVE_RENDERER_LOG) << "Found possible running instance PID:" << pid;
            if (ok && pid > -1) {
                m_pid = pid;
                QString servername = QStringLiteral("org.verna.VernaStudio-%1").arg(m_pid);
                m_kdenlivesocket->connectToServer(servername);
            }
        }
        m_connectTimer.start();
        qCDebug(KDENLIVE_RENDERER_LOG) << "Progress:" << m_progress << "%,"
                                       << "frame" << m_frame;
    }
#endif
    m_logstream << QStringLiteral("%1\t%2\t%3\n").arg(m_seconds).arg(m_frame).arg(m_progress);
}

void RenderJob::start()
{
    m_startTime = QDateTime::currentDateTime();
    if (m_pid > -1) {
        connect(m_kdenlivesocket, &QLocalSocket::connected, this, [this]() {
            QJsonObject obj;
            obj["url"] = m_dest;
            m_kdenlivesocket->write(QJsonDocument(obj).toJson());
            m_kdenlivesocket->flush();
            QJsonObject method, args;
            args["url"] = m_dest;
            args["progress"] = 0;
            args["frame"] = 0;
            args["totalFrames"] = m_totalFrames;
            method["setRenderingProgress"] = args;
            m_kdenlivesocket->write(QJsonDocument(method).toJson());
            m_kdenlivesocket->flush();
        });
        QString servername = QStringLiteral("org.verna.VernaStudio-%1").arg(m_pid);
        m_kdenlivesocket->connectToServer(servername);
        if (m_kdenlivesocket->waitForConnected(1000)) {
        } else {
            qCDebug(KDENLIVE_RENDERER_LOG) << "==== RENDER SOCKET NOT CONNECTED";
        }
        connect(m_kdenlivesocket, &QLocalSocket::readyRead, this, &RenderJob::gotMessage);
    }
    // Because of the logging, we connect to stderr in all cases.
    connect(&m_renderProcess, &QProcess::readyReadStandardError, this, &RenderJob::receivedStderr);
    m_logstream << "Started render process: " << m_renderProcess.program() << ' ' << m_args.join(QLatin1Char(' ')) << "\n";
    m_renderProcess.setArguments(m_args);
    m_renderProcess.start();
    if (m_debugMode) {
        m_logstream << "Using MLT REPOSITORY: " << qgetenv("MLT_REPOSITORY") << "\n";
        m_logstream << "Using MLT DATA: " << qgetenv("MLT_DATA") << "\n";
        m_logstream << "Using MLT APPDIR: " << qgetenv("MLT_APPDIR") << "\n";
    }
    m_logstream.flush();
    m_looper.exec();
}

void RenderJob::gotMessage()
{
    if (m_kdenlivesocket) {
        const QByteArray msg = m_kdenlivesocket->readAll();
        if (msg == "abort") {
            slotAbort();
        }
    }
}

void RenderJob::slotIsOver(int exitCode, QProcess::ExitStatus status)
{
    if (m_erase) {
        QFile(m_scenelist).remove();
    }
    if (status == QProcess::CrashExit || m_renderProcess.error() != QProcess::UnknownError || exitCode != 0) {
        // rendering crashed
        reportFailure();
    } else if (!m_gifSource.isEmpty()) {
        createGif();
        return;
    } else {
        reportSuccess();
    }
    finish();
}

void RenderJob::createGif()
{
    connect(&m_gifProcess, &QProcess::finished, this, &RenderJob::slotGifIsOver);
    connect(&m_gifProcess, &QProcess::readyReadStandardOutput, this, &RenderJob::receivedGifProgress);
    connect(&m_gifProcess, &QProcess::readyReadStandardError, this, [this]() { m_gifOutput.append(m_gifProcess.readAllStandardError()); });
    m_progress = 0;
    m_frame = 0;
    // A GIF only has 256 colors, so the best ones for this film have to be found first. The source is opened twice because this
    // needs far less memory than keeping all frames until the colors are known.
    const QStringList args{QStringLiteral("-y"),
                           QStringLiteral("-hide_banner"),
                           QStringLiteral("-nostats"),
                           QStringLiteral("-progress"),
                           QStringLiteral("pipe:1"),
                           QStringLiteral("-i"),
                           m_gifSource,
                           QStringLiteral("-i"),
                           m_gifSource,
                           QStringLiteral("-filter_complex"),
                           QStringLiteral("[0:v]palettegen=stats_mode=diff[p];[1:v][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle"),
                           QStringLiteral("-f"),
                           QStringLiteral("gif"),
                           m_dest};
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    m_logstream << "Started GIF process: " << ffmpeg << ' ' << args.join(QLatin1Char(' ')) << "\n";
    m_gifProcess.start(ffmpeg, args);
    if (!m_gifProcess.waitForStarted()) {
        m_errorMessage.append(tr("FFmpeg could not be started."));
        reportFailure();
        finish();
    }
}

void RenderJob::receivedGifProgress()
{
    qint64 microseconds = 0;
    const QList<QByteArray> lines = m_gifProcess.readAllStandardOutput().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("out_time_us=")) {
            microseconds = line.mid(12).trimmed().toLongLong();
        }
    }
    static const QRegularExpression durationExpression(QStringLiteral("Duration: (\\d+):(\\d+):(\\d+\\.\\d+)"));
    const QRegularExpressionMatch match = durationExpression.match(QString::fromLocal8Bit(m_gifOutput));
    const double duration = match.captured(1).toInt() * 3600 + match.captured(2).toInt() * 60 + match.captured(3).toDouble();
    if (duration <= 0) {
        return;
    }
    const int progress = qBound(0, qRound(microseconds / 10000. / duration), 100);
    if (progress > m_progress) {
        m_progress = progress;
        m_seconds = m_startTime.secsTo(QDateTime::currentDateTime());
        updateProgress();
    }
}

void RenderJob::slotGifIsOver(int exitCode, QProcess::ExitStatus status)
{
    if (status == QProcess::CrashExit || exitCode != 0) {
        m_logstream << m_gifOutput << "\n";
        // The reason is at the end
        m_errorMessage.append(QString::fromLocal8Bit(m_gifOutput.trimmed().split('\n').constLast()));
        // It would be incomplete
        QFile::remove(m_dest);
        reportFailure();
    } else {
        reportSuccess();
    }
    finish();
}

void RenderJob::reportFailure()
{
    sendFinish(-2, m_errorMessage);
    QStringList args;
    QString error = tr("Rendering of %1 aborted, resulting video will probably be corrupted.").arg(m_dest);
    if (m_frame > 0) {
        error += QLatin1Char('\n') + tr("Frame: %1").arg(m_frame);
    }
    args << QStringLiteral("--error") << error;
    m_logstream << error << "\n";
    QProcess::startDetached(QStringLiteral("kdialog"), args);
}

void RenderJob::reportSuccess()
{
    m_logstream << "Rendering of " << m_dest << " finished"
                << "\n";
    m_logstream.flush();
    QStringList possibleFiles{m_dest};
    if (m_dest.contains(QLatin1String("%05d"))) {
        // Special case, image sequences have the %05d replaced with a number
        possibleFiles << QString(m_dest).replace(QLatin1String("%05d"), QStringLiteral("00001"));
    }
    if (m_dest.contains(QLatin1Char('&'))) {
        // Special case, on Linux file names with an ampersand are saved using the html entity &#38;
        const QStringList withAmpersand = possibleFiles;
        for (QString file : withAmpersand) {
            possibleFiles << file.replace(QLatin1Char('&'), QStringLiteral("&#38;"));
        }
    }
    const bool fileFound = std::any_of(possibleFiles.cbegin(), possibleFiles.cend(), [](const QString &file) { return QFile::exists(file); });
    if (fileFound) {
        if (!m_debugMode) {
            m_logfile.remove();
        }
        sendFinish(-1, QString());
    } else {
        // Rendering finished but missing file
        sendFinish(-2, m_errorMessage + QLatin1Char('\n') + tr("Rendering of %1 aborted, resulting video will probably be corrupted.").arg(m_dest));
    }
}

void RenderJob::finish()
{
    removeTemporaryFiles();
    Q_EMIT renderingFinished();
    m_looper.quit();
}

void RenderJob::removeTemporaryFiles()
{
    for (const QString &file : std::as_const(m_temporaryFiles)) {
        QFile::remove(file);
    }
}
