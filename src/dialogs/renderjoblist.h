/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "render/renderqueue.h"

#include <QScrollArea>
#include <QTimer>

class QVBoxLayout;
class RenderJobRow;

/** @class RenderJobList
    @brief The exports of this session with their progress, and what can be done with the finished files.

    It is only as high as needed, and hidden without exports.
 */
class RenderJobList : public QScrollArea
{
    Q_OBJECT

public:
    explicit RenderJobList(RenderQueue *queue, QWidget *parent = nullptr);

Q_SIGNALS:
    void playRequested(const QString &file);
    void showFolderRequested(const QString &file);
    void addToProjectRequested(const QString &file);

private:
    RenderQueue *m_queue;
    QVBoxLayout *m_layout;
    QHash<int, RenderJobRow *> m_rows;
    /** The remaining time also changes between two messages */
    QTimer m_timer;

    void refresh();
    void updateHeight();
    void showError(int id);
};
