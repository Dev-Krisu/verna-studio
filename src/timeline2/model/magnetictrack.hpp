/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "magneticlayout.hpp"
#include "undohelper.hpp"

#include <QMetaObject>
#include <memory>
#include <unordered_set>

class DocUndoStack;
class TimelineModel;

/** @brief Keeps the main track of a timeline (V1) without gaps, as long as this object exists.
 *
 *  Every action is completed when it is recorded in the undo stack: if it changed the main track, the gaps are closed and the items lying over the clips move
 *  with them. This is part of the same undo step.
 *  The actions that need some room on the main track have to ask for it before, see makeRoom.
 */
class MagneticTrack
{
public:
    MagneticTrack(TimelineModel &timeline, std::weak_ptr<DocUndoStack> undoStack);
    ~MagneticTrack();
    MagneticTrack(const MagneticTrack &) = delete;
    MagneticTrack &operator=(const MagneticTrack &) = delete;

    /** @brief The lowest video track, or -1 if there is none or if it is locked */
    int trackId() const;
    /** @brief True if this is a clip of the main track */
    bool contains(int itemId) const;

    /** @brief Close the gaps that are already there. This is one undoable action */
    bool closeGaps();

    /** @brief The cut that is the closest to a frame
     *  @param ignored clips that are being moved
     */
    int cutAt(int frame, const std::unordered_set<int> &ignored = {}) const;

    /** @brief Part the clips at the closest cut
     *  @return the first frame of the free space, or -1 in case of failure
     */
    int makeRoom(int frame, int duration, Fun &undo, Fun &redo);
    /** @brief Push the neighbours of a clip that is going to be longer
     *  @param right the edge of the clip that moves. If it is the left one, the clip itself is pushed, so that its start is the same in the end
     */
    bool makeRoomForClip(int clipId, int extra, bool right, Fun &undo, Fun &redo);

    /** @brief Put clips of the main track at another place on this track */
    bool reorder(const std::unordered_set<int> &clips, int frame, Fun &undo, Fun &redo);

private:
    friend class ClipTransitions;
    TimelineModel &m_timeline;
    std::weak_ptr<DocUndoStack> m_undoStack;
    QMetaObject::Connection m_connection;
    /** The timeline after the last recorded action */
    MagneticLayout::State m_known;
    int m_knownTrack{-1};
    bool m_busy{false};

    MagneticLayout::State read() const;
    void remember();
    /** @brief Close the gaps left by an action that is about to be recorded
     *  @return true if there is something to add to this action
     */
    bool complete(Fun &undo, Fun &redo);
    /** @brief Make the change. If it fails, nothing is modified */
    bool apply(const MagneticLayout::State &before, const MagneticLayout::Change &change, Fun &undo, Fun &redo);
    bool move(const MagneticLayout::State &now, const MagneticLayout::Plan &plan, Fun &undo, Fun &redo);
    bool moveSubtitles(const std::vector<MagneticLayout::Target> &targets, Fun &undo, Fun &redo);
};
