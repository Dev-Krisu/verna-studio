/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "renderqueue.h"
#include "kdenlive_debug.h"
#include "kdenlivesettings.h"

#include <KLocalizedString>
#include <KNotification>
#include <KShell>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTime>
#include <QUrl>
#include <algorithm>

namespace {

bool isSameFile(const QString &first, const QString &second)
{
#ifdef Q_OS_WIN
    constexpr Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive;
#else
    constexpr Qt::CaseSensitivity sensitivity = Qt::CaseSensitive;
#endif
    const auto clean = [](const QString &path) { return QDir::cleanPath(QDir::fromNativeSeparators(path)); };
    return clean(first).compare(clean(second), sensitivity) == 0;
}

/** An export that was never started leaves its files behind */
void removeFiles(const RenderQueue::Job &job)
{
    for (const QString &file : job.temporaryFiles) {
        QFile::remove(file);
    }
}

} // namespace

qint64 RenderQueue::Job::remainingSeconds() const
{
    if (status != Status::Running || progress <= 0 || !start.isValid()) {
        return -1;
    }
    // Too little is known in the first seconds
    constexpr qint64 MinimumSeconds = 5;
    const qint64 elapsed = start.secsTo(QDateTime::currentDateTime());
    return elapsed < MinimumSeconds ? -1 : elapsed * (100 - progress) / progress;
}

RenderQueue::RenderQueue(QObject *parent)
    : QObject(parent)
{
}

RenderQueue::~RenderQueue()
{
    for (const Job &job : std::as_const(m_jobs)) {
        if (job.status == Status::Waiting && !m_blocked) {
            removeFiles(job);
        }
    }
}

const QList<RenderQueue::Job> &RenderQueue::jobs() const
{
    return m_jobs;
}

int RenderQueue::waitingCount() const
{
    return int(std::count_if(m_jobs.cbegin(), m_jobs.cend(), [](const Job &job) { return job.status == Status::Waiting; }));
}

bool RenderQueue::isRunning() const
{
    return std::any_of(m_jobs.cbegin(), m_jobs.cend(), [](const Job &job) { return job.isRunning(); });
}

bool RenderQueue::isPending(const QString &file) const
{
    return std::any_of(m_jobs.cbegin(), m_jobs.cend(), [&file](const Job &job) { return job.isPending() && isSameFile(job.file, file); });
}

RenderQueue::Job *RenderQueue::find(int id)
{
    const auto job = std::find_if(m_jobs.begin(), m_jobs.end(), [id](const Job &other) { return other.id == id; });
    return job == m_jobs.end() ? nullptr : &*job;
}

RenderQueue::Job *RenderQueue::find(const QString &file)
{
    const auto running = std::find_if(m_jobs.begin(), m_jobs.end(), [&file](const Job &job) { return job.isRunning() && (file.isEmpty() || isSameFile(job.file, file)); });
    return running == m_jobs.end() ? nullptr : &*running;
}

void RenderQueue::add(const QString &file, const QStringList &arguments, const QStringList &temporaryFiles)
{
    m_jobs.removeIf([&file](const Job &job) { return !job.isPending() && isSameFile(job.file, file); });
    Job job;
    job.id = m_nextId++;
    job.file = file;
    job.arguments = arguments;
    job.temporaryFiles = temporaryFiles;
    m_jobs << job;
    Q_EMIT changed();
}

void RenderQueue::start()
{
    while (!m_blocked && !isRunning()) {
        const auto next = std::find_if(m_jobs.begin(), m_jobs.end(), [](const Job &job) { return job.status == Status::Waiting; });
        if (next == m_jobs.end()) {
            break;
        }
        next->start = QDateTime::currentDateTime();
        if (launch(*next)) {
            next->status = Status::Starting;
            KNotification::event(QStringLiteral("RenderStarted"), i18n("The export of %1 has started", QFileInfo(next->file).fileName()), QPixmap());
        } else {
            removeFiles(*next);
            next->status = Status::Failed;
            next->error = i18n("Cannot start the program %1", KdenliveSettings::kdenliverendererpath());
        }
        Q_EMIT changed();
    }
    updateRunning();
}

bool RenderQueue::launch(const Job &job)
{
    QProcess process;
    process.setProgram(KdenliveSettings::kdenliverendererpath());
    process.setArguments(job.arguments);
    if (!KdenliveSettings::hwDecoding().isEmpty()) {
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("MLT_AVFORMAT_HWACCEL"), KdenliveSettings::hwDecoding());
        process.setProcessEnvironment(environment);
    }
    qCDebug(KDENLIVE_LOG) << "Starting export" << process.program() << job.arguments;
    return process.startDetached();
}

void RenderQueue::updateRunning()
{
    const bool running = isRunning();
    if (running != m_wasRunning) {
        m_wasRunning = running;
        Q_EMIT runningChanged(running);
    }
}

void RenderQueue::abort(int id)
{
    const Job *job = find(id);
    if (!job) {
        return;
    }
    if (job->isRunning()) {
        // The answer is setStatus()
        Q_EMIT abortRequested(job->file);
    } else if (job->status == Status::Waiting) {
        remove(id);
    }
}

void RenderQueue::remove(int id)
{
    const Job *job = find(id);
    if (!job || job->isRunning()) {
        return;
    }
    if (job->status == Status::Waiting) {
        removeFiles(*job);
    }
    m_jobs.removeIf([id](const Job &other) { return other.id == id; });
    Q_EMIT changed();
}

bool RenderQueue::startInBackground()
{
#ifdef Q_OS_WIN
    const QString extension = QStringLiteral(".bat");
#else
    const QString extension = QStringLiteral(".sh");
#endif
    QString path;
    {
        // The temporary file stays open until it is destroyed, and an open file cannot be executed
        QTemporaryFile temporary(QDir::temp().absoluteFilePath(QStringLiteral("kdenlive-XXXXXX")) + extension);
        temporary.setAutoRemove(false);
        if (!temporary.open()) {
            return false;
        }
        path = temporary.fileName();
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QFile::remove(path);
        return false;
    }
    QTextStream script(&file);
#ifndef Q_OS_WIN
    script << "#!/bin/sh\n\n";
#endif
    for (const Job &job : std::as_const(m_jobs)) {
        if (job.status == Status::Waiting) {
            script << KShell::joinArgs(QStringList{KdenliveSettings::kdenliverendererpath()} + job.arguments) << '\n';
        }
    }
    // It is not needed any more after this
#ifdef Q_OS_WIN
    script << "del " << KShell::quoteArg(path) << '\n';
#else
    script << "rm " << KShell::quoteArg(path) << '\n';
#endif
    script.flush();
    const bool written = file.error() == QFile::NoError;
    file.close();
    if (!written || !file.setPermissions(file.permissions() | QFile::ExeUser) || !QProcess::startDetached(path, {})) {
        QFile::remove(path);
        return false;
    }
    m_blocked = true;
    return true;
}

void RenderQueue::setProgress(const QString &file, int progress)
{
    Job *job = find(file);
    if (!job) {
        if (file.isEmpty() || isPending(file)) {
            return;
        }
        // Started before the program was closed the last time
        add(file, {});
        job = &m_jobs.last();
        job->status = Status::Starting;
    }
    if (!job->start.isValid()) {
        job->start = QDateTime::currentDateTime().addSecs(-1);
    }
    job->progress = qBound(0, progress, 100);
    if (progress > 0 && job->status == Status::Starting) {
        job->status = Status::Running;
        updateRunning();
        Q_EMIT changed();
    } else {
        updateRunning();
        Q_EMIT progressChanged(job->id);
    }
}

void RenderQueue::setStatus(const QString &file, int status, const QString &error)
{
    Job *job = find(file);
    if (!job) {
        return;
    }
    job->seconds = job->start.isValid() ? job->start.secsTo(QDateTime::currentDateTime()) : 0;
    const QString finishedFile = job->file;
    if (status == -1) {
        job->status = Status::Finished;
        job->progress = 100;
        auto *notification = new KNotification(QStringLiteral("RenderFinished"));
        notification->setUrls({QUrl::fromLocalFile(finishedFile)});
        notification->setText(i18n("%1 was exported in %2", QFileInfo(finishedFile).fileName(), durationText(job->seconds)));
        notification->sendEvent();
    } else if (status == -3) {
        job->status = Status::Aborted;
    } else {
        job->status = Status::Failed;
        job->error = error;
    }
    Q_EMIT changed();
    if (status == -1) {
        Q_EMIT finished(finishedFile);
    }
    start();
    if (status != -3 && !isRunning() && waitingCount() == 0) {
        Q_EMIT allFinished();
    }
}

QString RenderQueue::durationText(qint64 seconds)
{
    const qint64 minutes = seconds / 60;
    const QString rest = QStringLiteral("%1").arg(seconds % 60, 2, 10, QLatin1Char('0'));
    if (minutes < 60) {
        return QStringLiteral("%1:%2").arg(minutes).arg(rest);
    }
    return QStringLiteral("%1:%2:%3").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0')).arg(rest);
}
