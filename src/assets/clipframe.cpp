/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clipframe.h"
#include "clipselection.h"
#include "definitions.h"
#include "monitor/monitor.h"

using Section = ClipSelection::Section;
using Setting = ClipSelection::Setting;

ClipFrame::ClipFrame(ClipSelection *selection, QObject *parent)
    : QObject(parent)
    , m_selection(selection)
{
    connect(m_selection, &ClipSelection::changed, this, &ClipFrame::refresh);
}

void ClipFrame::setMonitor(Monitor *monitor)
{
    m_monitor = monitor;
    connect(m_monitor, &Monitor::seekPosition, this, [this]() {
        if (!isShown()) {
            return;
        }
        if (m_selection->shownClip(Section::Picture) != m_clip) {
            hide();
            return;
        }
        const auto settings = m_selection->settings(m_clip);
        if (settings.isAnimated(Section::Picture)) {
            refresh();
        } else {
            // Avoid parsing title XML, measuring fonts and rewriting QML
            // geometry when only the playhead has moved.
            m_monitor->setEffectKeyframe(true, m_monitor->isPlaying() || !settings.isUnderPlayhead());
        }
    });
    connect(m_monitor, &Monitor::playbackChanged, this, &ClipFrame::refresh);
    // Queued because the monitor doesn't accept all properties before the change of the scene is complete
    connect(m_monitor, &Monitor::sceneChanged, this, &ClipFrame::refresh, Qt::QueuedConnection);
    connect(m_monitor, &Monitor::pictureDoubleClicked, this, [this]() {
        hide();
        m_monitor->slotSwitchFullScreen();
    });
    connect(m_monitor, &Monitor::effectChanged, this, [this](const QRectF &rect) {
        if (isShown()) {
            // Around a title, only its text is shown
            m_selection->setRect(m_selection->settings(m_clip).rectFromVisible(rect));
        }
    });
    connect(m_monitor, &Monitor::effectRotationChanged, this, [this](double rotation) {
        if (isShown()) {
            m_selection->setValue(Setting::Rotation, rotation, 1, false);
        }
    });
    connect(m_monitor, &Monitor::effectChangeFinished, this, [this]() {
        if (isShown()) {
            m_selection->finishChange();
        }
    });
}

bool ClipFrame::isShown() const
{
    return m_clip != -1 && m_monitor && m_monitor->effectSceneDisplayed(SceneType::MonitorSceneRotatedGeometry);
}

int ClipFrame::clip() const
{
    return m_clip;
}

void ClipFrame::show(int clip)
{
    m_clip = clip;
    m_monitor->slotShowEffectScene(SceneType::MonitorSceneRotatedGeometry);
    refresh();
}

void ClipFrame::hide()
{
    const bool wasShown = isShown();
    m_clip = -1;
    if (wasShown) {
        // An effect might use the same scene next
        m_monitor->setEffectSceneProperty(QStringLiteral("frameOnly"), false);
        m_monitor->setEffectKeyframe(false, true);
        m_monitor->slotShowEffectScene(SceneType::MonitorSceneNone);
    }
}

void ClipFrame::refresh()
{
    if (!isShown()) {
        // The monitor might show something else for a while
        return;
    }
    if (m_selection->shownClip(Section::Picture) != m_clip) {
        hide();
        return;
    }
    const ClipAdjustments settings = m_selection->settings(m_clip);
    const QRect rect = settings.visibleRect().toRect();
    m_monitor->setEffectSceneProperty(QStringLiteral("frameOnly"), true);
    if (!m_selection->isChanging()) {
        // The rounded size would change the proportions a bit with every move of the mouse
        m_monitor->setEffectSceneProperty(QStringLiteral("lockratio"), rect.isEmpty() ? -1. : double(rect.width()) / rect.height());
    }
    m_monitor->setUpEffectGeometry(rect);
    m_monitor->setEffectSceneProperty(QStringLiteral("rect_rotation"), settings.value(Setting::Rotation));
    m_monitor->setEffectKeyframe(true, m_monitor->isPlaying() || !settings.isUnderPlayhead());
}
