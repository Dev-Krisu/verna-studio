/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QObject>

class ClipSelection;
class Monitor;

/** @class ClipFrame
    @brief The frame around the picture of a clip in the project monitor, used to move, scale and rotate it with the mouse.
 */
class ClipFrame : public QObject
{
    Q_OBJECT

public:
    explicit ClipFrame(ClipSelection *selection, QObject *parent = nullptr);

    void setMonitor(Monitor *monitor);
    /** @brief Show the frame around a clip of the selection. */
    void show(int clip);
    void hide();
    bool isShown() const;
    /** @brief The clip whose frame is shown, or -1. */
    int clip() const;

private:
    ClipSelection *m_selection;
    Monitor *m_monitor{nullptr};
    int m_clip{-1};

    void refresh();
};
