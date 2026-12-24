/*
    SPDX-FileCopyrightText: 2007 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QDateTime>
#include <QEventLoop>
#include <QFile>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>
// Testing
#include <QTextStream>

class RenderJob : public QObject
{
    Q_OBJECT

public:
    RenderJob(const QString &render, const QString &scenelist, const QString &target, int pid = -1, int in = -1, int out = -1,
              const QString &gifSource = QString(), const QStringList &temporaryFiles = {}, bool debugMode = false, QObject *parent = nullptr);
    RenderJob(const QString &errorMessage, int pid, QObject *parent = nullptr);
    ~RenderJob() override;

public Q_SLOTS:
    void start();

private Q_SLOTS:
    void slotIsOver(int exitCode, QProcess::ExitStatus status);
    void receivedStderr();
    void slotAbort();
    void slotAbort(const QString &url);
    void slotGifIsOver(int exitCode, QProcess::ExitStatus status);
    void receivedGifProgress();
    void gotMessage();

private:
    QString m_scenelist;
    QString m_dest;
    int m_progress;
    QEventLoop m_looper;

    QLocalSocket* m_kdenlivesocket;
    QTimer m_connectTimer;
    /** @brief Used to create a temporary file for logging. */
    QFile m_logfile;
    bool m_erase;
    int m_seconds;
    int m_frame;
    int m_framein;
    int m_frameout;
    int m_totalFrames{0};
    /** @brief The process id of the Kdenlive instance, used to create the local socket instance. */
    int m_pid;
    /** @brief The film is rendered to this file, and then the destination is created from it. Only used for GIF. */
    QString m_gifSource;
    /** @brief Files to remove when the job is over. */
    QStringList m_temporaryFiles;
    bool m_debugMode;
    QProcess m_renderProcess;
    QProcess m_gifProcess;
    QByteArray m_gifOutput;
    QString m_errorMessage;
    QDateTime m_startTime;
    QStringList m_args;
    /** @brief Used to write to the log file. */
    QTextStream m_logstream;
    QString m_outputData;
    void fromServer();
    void sendFinish(int status, const QString &error);
    void createGif();
    void reportFailure();
    void reportSuccess();
    void finish();
    void removeTemporaryFiles();
    void updateProgress();
    void sendProgress();

Q_SIGNALS:
    void renderingFinished();
};
