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
    @brief The selected clips of the timeline, whose basic settings are changed together. It can also contain a track instead.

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

    ~ClipSelection() override;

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
    /** @brief All selected titles, beginning with the main clip. */
    QList<int> titles() const;
    /** @brief Change the text of a title. */
    void setText(int clip, const QString &text, bool finished);
    /** @brief Change the look of all titles that are only a text. */
    void changeTitles(const std::function<void(TitleText &title)> &change, bool finished);
    void setTone(ClipAdjustments::Tone tone, const ClipAdjustments::Rgb &values, bool finished);
    void setCurve(ClipAdjustments::Channel channel, const QString &points, bool finished);
    void setBand(int index, const ClipAdjustments::Band &band, bool finished);
    /** @brief Remove everything that changes the colors. */
    void resetColors();
    /** @brief Show the clips without their colors, until something else is selected or changed. */
    void setColorsHidden(bool hidden);
    bool areColorsHidden() const;
    /** @brief The same for the sound tools and the equalizer. */
    void setSoundToolsHidden(bool hidden);
    bool areSoundToolsHidden() const;
    /** @brief Add or remove a keyframe, depending on what the shown clip has at the playhead. */
    void toggleKeyframe(Section section);
    /** @brief Remove all changes of the section. */
    void reset(Section section);
    /** @brief Remove all changes of several sections in one step. */
    void reset(const QList<Section> &sections, const QString &text);
    /** @brief Whether the user is still changing a value. */
    bool isChanging() const;
    /** @brief The user released the mouse, so the changes made in the meantime are one undo step. */
    void finishChange();

    /** @brief What is only hidden to compare the picture or the sound is part of the saved project, as long as this object exists. */
    class CompleteProject
    {
    public:
        CompleteProject();
        ~CompleteProject();
        Q_DISABLE_COPY_MOVE(CompleteProject)

    private:
        const QList<ClipSelection *> m_selections;
    };

Q_SIGNALS:
    /** @brief The selection or a value changed. */
    void changed();

private:
    enum class Tools { None, Colors, Sound };
    enum class Scope { Playhead, WholeClip };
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
    /** @brief What is hidden at the moment, and the clips where that happened. */
    Tools m_hidden{Tools::None};
    QList<int> m_hiddenClips;
    /** @brief All selections that hide something. */
    static QList<ClipSelection *> s_comparing;

    /** @brief The clips together with linked clips, which have to keep the same speed. */
    QList<int> speedClips() const;
    void setHidden(Tools tools);
    void applyHidden(bool hidden);
    bool change(const QList<int> &clips, const QString &text, const Change &change, bool finished = true, Scope scope = Scope::Playhead);
};
