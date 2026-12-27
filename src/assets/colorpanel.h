/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "clipselection.h"

#include <QElapsedTimer>
#include <QWidget>
#include <map>

class ColorWheel;
class DragValue;
class KisCurveWidget;
class QHBoxLayout;
class QLabel;
class QScrollArea;
class QTabBar;
class QToolButton;

/** @class ColorPanel
    @brief The tools for the colors of the selected clips: basic settings, color wheels and curves next to each other.

    The panel is as wide as the window. The wheels and curves use the height that is available.
 */
class ColorPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ColorPanel(ClipSelection *selection, QWidget *parent = nullptr);

    /** @brief Whether the button to show the timeline is pressed. */
    bool isTimelineRequested() const;
    /** @brief Whether the user is working with this widget or something in it. */
    bool contains(const QWidget *widget) const;
    /** @brief Delete the selected point of the curve. */
    void deletePoint();

Q_SIGNALS:
    /** @brief The user wants to see the timeline instead of the clips. */
    void timelineRequested(bool show);
    void largePreviewRequested();
    /** @brief The user starts to change the colors, so the changed clip has to be visible. This can also select another clip. */
    void aboutToChange();

protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    using Setting = ClipSelection::Setting;
    using Section = ClipSelection::Section;
    using Tone = ClipAdjustments::Tone;
    using Channel = ClipAdjustments::Channel;

    ClipSelection *m_selection;
    QToolButton *m_timelineButton;
    QToolButton *m_resetButton;
    QToolButton *m_compareButton;
    QLabel *m_hint;
    QScrollArea *m_scroll;
    QWidget *m_basic;
    std::map<Setting, DragValue *> m_sliders;
    std::map<Section, QToolButton *> m_resetButtons;
    std::map<Tone, ColorWheel *> m_wheels;
    QTabBar *m_channels;
    KisCurveWidget *m_curve;
    /** @brief The slider that the user is dragging, it must not be updated in the meantime. */
    DragValue *m_draggedSlider{nullptr};
    QList<int> m_shownClips;
    /** @brief The controls show a new value that is not applied yet, they must not be updated in the meantime. */
    bool m_preparing{false};

    /** @brief A part of the panel with a title, a button to reset it and the content below. */
    QWidget *addPart(QHBoxLayout *layout, const QString &title, Section section, QWidget *content, QWidget *headerWidget = nullptr);
    QWidget *createSliders();
    QWidget *createWheels();
    void createCurve();
    Channel channel() const;
    /** @brief Call this before a new value is applied. */
    QElapsedTimer m_previewClock;
    bool prepareChange(bool finished);
    void refresh();
    /** @brief Fit the wheels and the curve into the available space. */
    void updateSizes();
};
