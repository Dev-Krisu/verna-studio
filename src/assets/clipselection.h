/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "timeline2/model/clipadjustments.hpp"

#include <QList>
#include <QObject>
#include <functional>
#include <memory>
#include <optional>

class TimelineItemModel;

/** @class ClipSelection
    @brief The selected clips of the timeline, whose basic settings are changed together.

    A change applies to all selected clips and can be undone in one step. While the user is still dragging a value, the
    intermediate changes are visible right away and end up in the same step.
 */
class ClipSelection : public QObject
{
    Q_OBJECT

public:
    using Setting = ClipAdjustments::Setting;
    using Section = ClipAdjustments::Section;
    /** @brief Changes one clip. Returns false if that is not possible, then no clip is changed. */
    using Change = std::function<bool(ClipAdjustments &clip, Fun &undo, Fun &redo)>;

    explicit ClipSelection(QObject *parent = nullptr);

    /** @brief Returns whether that is a different selection. */
    bool setClips(const std::shared_ptr<TimelineItemModel> &timeline, const QList<int> &clips);
    /** @brief The clip whose values are shown, usually the one that was clicked. */
    void setMainClip(int clip);

    /** @brief All selected clips, beginning with the main clip. */
    QList<int> clips() const;
    QList<int> clips(Section section) const;
    /** @brief The clip whose values are shown for a section, or -1. */
    int shownClip(Section section) const;
    /** @brief The settings of a clip at the playhead. */
    ClipAdjustments settings(int clip) const;

    /** @brief Whether changing the speed is possible for one of the clips. */
    bool canChangeSpeed() const;

    /** @brief Change a setting of all clips that have it. Nothing happens if they already have that value.
     *  @param decimals the precision of the value
     *  @param finished false while the user is still changing the value */
    void setValue(Setting setting, double value, int decimals, bool finished = true);
    void setFlipped(Qt::Orientation orientation, bool flipped);
    /** @brief Move and scale the picture of all clips. */
    void setRect(const QRectF &rect);
    void setTone(ClipAdjustments::Tone tone, const ClipAdjustments::Rgb &values, bool finished);
    void setCurve(ClipAdjustments::Channel channel, const QString &points, bool finished);
    /** @brief Remove everything that changes the colors. */
    void resetColors();
    /** @brief Show the clips without their colors, until something else is selected or changed. */
    void setColorsHidden(bool hidden);
    bool areColorsHidden() const;
    /** @brief Add or remove a keyframe, depending on what the shown clip has at the playhead. */
    void toggleKeyframe(Section section);
    /** @brief Remove all changes of the section. */
    void reset(Section section);
    /** @brief Whether the user is still changing a value. */
    bool isChanging() const;
    /** @brief The user released the mouse, so the changes made in the meantime are one undo step. */
    void finishChange();

    /** @brief Colors that are only hidden to compare the picture are part of the saved project, as long as this object exists. */
    class SavedColors
    {
    public:
        explicit SavedColors(ClipSelection *selection);
        ~SavedColors();
        Q_DISABLE_COPY_MOVE(SavedColors)

    private:
        ClipSelection *m_selection;
    };

Q_SIGNALS:
    /** @brief The selection or a value changed. */
    void changed();

private:
    struct Pending
    {
        QString text;
        int playhead;
        Fun undo;
        Fun firstRedo;
        Fun lastRedo;
    };

    std::weak_ptr<TimelineItemModel> m_timeline;
    /** @brief Can contain clips that were deleted in the meantime. */
    QList<int> m_clips;
    int m_mainClip{-1};
    std::optional<Pending> m_pending;
    QList<int> m_clipsWithoutColors;

    /** @brief The clips together with linked clips, which have to keep the same speed. */
    QList<int> speedClips() const;
    void applyColorsHidden(bool hidden);
    bool change(const QList<int> &clips, const QString &text, const Change &change, bool finished = true);
};
