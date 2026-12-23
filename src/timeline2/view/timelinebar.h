/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "timeline2/view/timelinecontroller.h"

#include <QToolButton>
#include <QWidget>

class KActionCollection;
class KSelectAction;
class QHBoxLayout;
class QLabel;
class QMenu;
class QSlider;

/** @class TimecodeButton
    @brief Shows the position of the mouse and the duration of the timeline, a click changes the time format.
 */
class TimecodeButton : public QToolButton
{
    Q_OBJECT

public:
    explicit TimecodeButton(KSelectAction *action, QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void updateText();

    KSelectAction *m_action;
};

/** @class TimelineBar
    @brief The bar above the timeline.

    The tools are on the left, followed by the most useful commands for the selected items. The time is in the middle,
    snapping, zoom and the options of the timeline are on the right.
 */
class TimelineBar : public QWidget
{
    Q_OBJECT

public:
    explicit TimelineBar(QWidget *parent = nullptr);

    /** @brief Create the buttons, once all actions exist. */
    void setup(KActionCollection *actions, KSelectAction *timeFormat);
    void addRight(QWidget *widget);
    void addRight(QAction *action);
    /** @brief Show the commands which make sense for these items. The enabled state of the actions must be up to date. */
    void setSelection(const TimelineController::SelectionState &state);

Q_SIGNALS:
    /** @brief The volume popup opens, answer with setVolume(). */
    void volumeRequested();
    void volumeChanged(double decibels);

public Q_SLOTS:
    void setVolume(double decibels);

private:
    QToolButton *createButton(QAction *action = nullptr);
    /** @brief Add a button for the selected items, with the text and icon of @p action if no other ones are given. */
    QToolButton *addCommand(QAction *action, const QString &icon = {}, const QString &toolTip = {});
    QToolButton *createVolumeButton();

    QHBoxLayout *m_left;
    QHBoxLayout *m_center;
    QHBoxLayout *m_right;
    QWidget *m_separator{nullptr};
    QToolButton *m_split{nullptr};
    QToolButton *m_delete{nullptr};
    QToolButton *m_editText{nullptr};
    QToolButton *m_speed{nullptr};
    QToolButton *m_duration{nullptr};
    QToolButton *m_volume{nullptr};
    QToolButton *m_copy{nullptr};
    QToolButton *m_detachAudio{nullptr};
    QToolButton *m_more{nullptr};
    QSlider *m_volumeSlider{nullptr};
    QLabel *m_volumeLabel{nullptr};
};
