/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "undohelper.hpp"

#include <QString>
#include <unordered_set>
#include <vector>

class TimelineModel;

/** @brief Transitions between two clips that follow each other on a track.
 *
 *  Such a place is called a join here and is identified by the clip after it. During a transition both clips are visible, so each of them needs
 *  some spare frames beyond the join. If there are none, the clips are shortened: this is only possible on the magnetic main track, where the clips
 *  close up again.
 */
class ClipTransitions
{
public:
    explicit ClipTransitions(TimelineModel &timeline);

    /** @brief The join of a video track that is the closest to a frame, or -1 */
    int closestJoin(int trackId, int frame) const;

    /** @brief The joins that are meant if the user only chooses a transition: those between selected clips, else the closest one to the playhead
     *  @param selection the selected items. If there is only one clip, its start or its end is used
     *  @param activeTrack where to look first if nothing is selected
     */
    std::vector<int> wantedJoins(const std::unordered_set<int> &selection, int activeTrack, int frame) const;

    /** @brief Put a transition on these joins and select it. A transition that is already there is replaced. This is one undoable action
     *  @param assetId a transition, or the path of a luma file
     *  @return false if nothing could be done. A message was displayed then
     */
    bool add(const std::vector<int> &joins, const QString &assetId);

private:
    /** The two clips and their sounds, which get a transition too */
    struct Join
    {
        int first;
        int second;
    };

    TimelineModel &m_timeline;

    /** @brief The clip that ends where this one starts, or -1 */
    int clipBefore(int clipId) const;
    bool replace(int clipId, const QString &assetId, Fun &undo, Fun &redo);
    bool create(int clipId, const QString &assetId, Fun &undo, Fun &redo, QString &error);
    /** @brief Frames of the first clip after the join, and of the second one before it */
    std::pair<int, int> spareFrames(const Join &join) const;
};
