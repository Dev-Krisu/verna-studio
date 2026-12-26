/*
    SPDX-FileCopyrightText: 2021 Vincent Pinon <vpinon@kde.org>
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlive_debug.h"
#include "renderserver.h"
#include "core.h"
#include "mainwindow.h"
#include <KLocalizedString>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>

RenderServer::RenderServer(QObject *parent)
    : QObject(parent)
{
    qCWarning(KDENLIVE_LOG) << "Starting render server";
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    QString servername = QStringLiteral("org.verna.VernaStudio-%1").arg(QCoreApplication::applicationPid());
    if (m_server.listen(servername)) {
        connect(&m_server, &QLocalServer::newConnection, this, &RenderServer::jobConnected);
    } else {
        pCore->displayMessage(i18n("Can't open communication with render job %1", servername), ErrorMessage);
        qCWarning(KDENLIVE_LOG) << "Render server failed to listen on " << servername;
    }
    connect(pCore->window(), &MainWindow::abortRenderJob, this, &RenderServer::abortJob, Qt::QueuedConnection);
    connect(pCore->window(), &MainWindow::abortAllRenderJobs, this, &RenderServer::abortAllJobs, Qt::DirectConnection);
    connect(this, &RenderServer::setRenderingProgress, pCore->window(), &MainWindow::setRenderingProgress);
    connect(this, &RenderServer::setRenderingFinished, pCore->window(), &MainWindow::setRenderingFinished);
}

RenderServer::~RenderServer() {}

void RenderServer::jobConnected()
{
    QLocalSocket *socket = m_server.nextPendingConnection();
    connect(socket, &QLocalSocket::readyRead, this, &RenderServer::jobSent);
    connect(socket, &QLocalSocket::disconnected, this, [this, socket]() {
        // Handle what the job sent before it exited
        readMessages(socket);
        m_buffers.remove(socket);
        // A job that says how it ended is not in this list any more
        const QStringList stopped = m_jobSocket.keys(socket);
        for (const QString &url : stopped) {
            m_jobSocket.remove(url);
        }
        socket->deleteLater();
        for (const QString &url : stopped) {
            Q_EMIT setRenderingFinished(url, -2, i18n("The export stopped unexpectedly"));
        }
    });
}

QList<QByteArray> RenderServer::takeMessages(QByteArray &buffer)
{
    // The jobs send indented JSON objects (QJsonDocument::toJson()), so a message ends with a line containing only "}"
    QList<QByteArray> messages;
    const QByteArray end("\n}\n");
    int ix = buffer.indexOf(end);
    while (ix >= 0) {
        messages << buffer.left(ix + end.size());
        buffer.remove(0, ix + end.size());
        ix = buffer.indexOf(end);
    }
    return messages;
}

void RenderServer::jobSent()
{
    readMessages(qobject_cast<QLocalSocket *>(sender()));
}

void RenderServer::readMessages(QLocalSocket *socket)
{
    if (!socket || socket->bytesAvailable() <= 0) {
        return;
    }
    // A message can be split over several readyRead() signals, e.g. the job's log sent when it is finished
    QByteArray &buffer = m_buffers[socket];
    buffer.append(socket->readAll());
    const QList<QByteArray> messages = takeMessages(buffer);
    for (const QByteArray &message : messages) {
        QJsonParseError error;
        const QJsonObject json = QJsonDocument::fromJson(message, &error).object();
        if (error.error != QJsonParseError::NoError) {
            pCore->displayMessage(i18n("Communication error with render job"), ErrorMessage);
            qCWarning(KDENLIVE_LOG) << "RenderServer received error: " << error.errorString() << message;
            continue;
        }
        handleJson(json, socket);
    }
}

void RenderServer::handleJson(const QJsonObject &json, QLocalSocket *socket)
{
    if (json.contains("url")) {
        m_jobSocket[json.value("url").toString()] = socket;
    }
    if (json.contains("setRenderingProgress")) {
        const QJsonObject obj = json.value("setRenderingProgress").toObject();
        const auto url = obj.value("url").toString();
        const auto progress = obj.value("progress").toInt();
        const auto frame = obj.value("frame").toInt();
        const auto totalFrames = obj.value("totalFrames").toInt();
        Q_EMIT setRenderingProgress(url, progress, frame, totalFrames);
    }
    if (json.contains("setRenderingFinished")) {
        const QJsonObject obj = json.value("setRenderingFinished").toObject();
        const auto url = obj.value("url").toString();
        const auto status = obj.value("status").toInt();
        const auto error = obj.value("error").toString();
        Q_EMIT setRenderingFinished(url, status, error);
        m_jobSocket.remove(url);
    }
}

void RenderServer::abortJob(const QString &job)
{
    if (m_jobSocket.contains(job)) {
        m_jobSocket[job]->write("abort");
        m_jobSocket[job]->flush();
    } else {
        // It never reported or does not exist any more
        Q_EMIT setRenderingFinished(job, -3, QString());
    }
}

void RenderServer::abortAllJobs()
{
    for (auto i = m_jobSocket.cbegin(), end = m_jobSocket.cend(); i != end; ++i) {
        i.value()->write("abort");
        i.value()->flush();
    }
}
