/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QStringList>

/** @class RenderQueue
    @brief The exports of this session: the ones that wait, the one that runs, and the ones that are done.

    Every export is a kdenlive_render process, which reports to RenderServer. They run one after another.
 */
class RenderQueue : public QObject
{
    Q_OBJECT

public:
    enum class Status { Waiting, Starting, Running, Finished, Failed, Aborted };
    struct Job
    {
        int id{0};
        /** The exported file */
        QString file;
        /** Arguments of kdenlive_render */
        QStringList arguments;
        /** Files that kdenlive_render removes, only needed until then */
        QStringList temporaryFiles;
        Status status{Status::Waiting};
        int progress{0};
        QDateTime start;
        /** How long it took */
        qint64 seconds{0};
        QString error;

        bool isPending() const { return status == Status::Waiting || isRunning(); }
        bool isRunning() const { return status == Status::Starting || status == Status::Running; }
        /** @brief Seconds until it is finished, or -1. */
        qint64 remainingSeconds() const;
    };

    explicit RenderQueue(QObject *parent = nullptr);
    ~RenderQueue() override;

    const QList<Job> &jobs() const;
    int waitingCount() const;
    bool isRunning() const;
    /** @brief True if an export that writes this file is not finished yet. */
    bool isPending(const QString &file) const;

    /** @brief Add an export. Another one with the same file that is already finished is removed. */
    void add(const QString &file, const QStringList &arguments, const QStringList &temporaryFiles = {});
    /** @brief Start the next export, unless one is running. */
    void start();
    /** @brief Stop an export, or remove it if it was not started yet. */
    void abort(int id);
    void remove(int id);
    /** @brief Start everything that waits so that it continues without this program. No other export starts here afterwards.
        @return false if that is not possible */
    bool startInBackground();

    // Called for the messages of kdenlive_render
    void setProgress(const QString &file, int progress);
    /** @param status -1 finished, -2 failed, -3 aborted
        @param file empty if the export could not even start */
    void setStatus(const QString &file, int status, const QString &error);

    /** @brief Hours, minutes and seconds, without hours for a short time. */
    static QString durationText(qint64 seconds);

Q_SIGNALS:
    /** @brief An export was added or removed, or its status changed. */
    void changed();
    void progressChanged(int id);
    void runningChanged(bool running);
    void abortRequested(const QString &file);
    void finished(const QString &file);
    /** @brief Nothing is left to do. This is not sent after an export was aborted. */
    void allFinished();

protected:
    /** @brief Start kdenlive_render. */
    virtual bool launch(const Job &job);

private:
    QList<Job> m_jobs;
    int m_nextId{1};
    bool m_wasRunning{false};
    bool m_blocked{false};

    Job *find(int id);
    Job *find(const QString &file);
    void updateRunning();
};
