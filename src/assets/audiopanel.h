/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "clipselection.h"

#include <QWidget>
#include <map>

class DragValue;
class EqualizerGraph;
class KSqueezedTextLabel;
class QBoxLayout;
class QScrollArea;
class QTabBar;
class QToolButton;
class SharedFrame;

/** @class AudioPanel
    @brief The tools for the sound of the selected clips or of a whole track: a few sliders and an equalizer next to each other.

    Both targets have the same tools. The volume and balance of a track are the ones of the audio mixer, so there is only one of each.
 */
class AudioPanel : public QWidget
{
    Q_OBJECT

public:
    explicit AudioPanel(ClipSelection *clips, QWidget *parent = nullptr);

    /** @brief Choose the sound track that is changed when the user works on a track, -1 for none. */
    void setTrack(const std::shared_ptr<TimelineItemModel> &timeline, int track);
    /** @brief Whether the user is working with this widget or something in it. */
    bool contains(const QWidget *widget) const;
    /** @brief Play the changed sound again. */
    void stopComparing();

public Q_SLOTS:
    /** @brief Update the values, for example after an undo. */
    void refresh();
    void refreshVolume();
    /** @brief The sound that is being played, for the background of the equalizer. */
    void showSound(const SharedFrame &frame);
    void clearSound();

Q_SIGNALS:
    /** @brief The sound changes at once, so frames that wait to be played are outdated. */
    void soundSwitched();

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    using Setting = ClipSelection::Setting;
    using Section = ClipSelection::Section;

    /** @brief Put the sliders and the equalizer side by side, or below each other in a narrow panel. */
    void arrangeParts();

    QScrollArea *m_scroll;
    QBoxLayout *m_parts;
    ClipSelection *m_clips;
    /** @brief Contains the track. */
    ClipSelection *m_track;
    QTabBar *m_target;
    KSqueezedTextLabel *m_hint;
    QToolButton *m_resetButton;
    QToolButton *m_compareButton;
    QWidget *m_tools;
    QToolButton *m_resetSliders;
    QToolButton *m_resetEqualizer;
    std::map<Setting, DragValue *> m_sliders;
    EqualizerGraph *m_equalizer;
    QString m_trackName;
    /** @brief The slider that the user is dragging, it must not be updated in the meantime. */
    DragValue *m_draggedSlider{nullptr};
    /** @brief The values in the panel belong to these clips, or to the track. */
    QList<int> m_shown;

    bool isTrackMode() const;
    /** @brief The selection that is changed at the moment. */
    ClipSelection *selection() const;
    QWidget *addPart(const QString &title, QToolButton *&reset, QWidget *content);
    QWidget *createSliders();
    void setValue(Setting setting, double value, bool finished);
    void resetSliders();
    void resetAll();
    void compare(bool hidden);
    /** @brief Whether the volume or balance of the track is changed in the mixer. */
    bool isMixerChanged() const;
    void resetMixer();
};
