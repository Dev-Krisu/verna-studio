/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "cliptransitions.hpp"

#include "clipmodel.hpp"
#include "core.h"
#include "kdenlivesettings.h"
#include "kdenlive_debug.h"
#include "macros.hpp"
#include "magnetictrack.hpp"
#include "timelinemodel.hpp"
#include "trackmodel.hpp"
#include "transitions/transitionsrepository.hpp"

#include <KLocalizedString>
#include <algorithm>

namespace {
/** Enough for any transition */
constexpr int Endless = 1000000;
/** A shorter transition looks like a mistake */
constexpr int ShortestTransition = 5;
} // namespace

ClipTransitions::ClipTransitions(TimelineModel &timeline)
    : m_timeline(timeline)
{
}

int ClipTransitions::clipBefore(int clipId) const
{
    const int start = m_timeline.getItemLogicalPosition(clipId);
    const int before = start > 0 ? m_timeline.getTrackById(m_timeline.getClipTrackId(clipId))->getClipByPosition(start - 1) : -1;
    return before == clipId ? -1 : before;
}

int ClipTransitions::closestJoin(int trackId, int frame) const
{
    if (!m_timeline.isTrack(trackId)) {
        return -1;
    }
    const auto track = m_timeline.getTrackById_const(trackId);
    if (track->isAudioTrack() || track->isLocked()) {
        return -1;
    }
    int closest = -1;
    int shortestDistance = 0;
    for (const auto &clip : track->m_allClips) {
        const int distance = std::abs(m_timeline.getItemLogicalPosition(clip.first) - frame);
        if ((closest == -1 || distance < shortestDistance) && clipBefore(clip.first) > -1) {
            closest = clip.first;
            shortestDistance = distance;
        }
    }
    return closest;
}

std::vector<int> ClipTransitions::wantedJoins(const std::unordered_set<int> &selection, int activeTrack, int frame) const
{
    std::vector<int> clips;
    for (int id : selection) {
        if (m_timeline.isClip(id) && m_timeline.getClipTrackId(id) > -1 && !m_timeline.isAudioTrack(m_timeline.getClipTrackId(id))) {
            clips.push_back(id);
        }
    }
    std::vector<int> joins;
    for (int id : clips) {
        if (selection.count(clipBefore(id)) > 0) {
            joins.push_back(id);
        }
    }
    if (!joins.empty()) {
        std::sort(joins.begin(), joins.end(), [this](int a, int b) { return m_timeline.getItemLogicalPosition(a) < m_timeline.getItemLogicalPosition(b); });
        return joins;
    }
    if (clips.size() == 1) {
        const int start = m_timeline.getItemLogicalPosition(clips.front());
        const int end = start + m_timeline.getItemLogicalPlaytime(clips.front());
        const int track = m_timeline.getClipTrackId(clips.front());
        const int before = clipBefore(clips.front()) > -1 ? clips.front() : -1;
        int after = m_timeline.getTrackById(track)->getClipByPosition(end);
        if (after == clips.front() || (after > -1 && m_timeline.getItemLogicalPosition(after) != end)) {
            after = -1;
        }
        if (before > -1 && after > -1) {
            return {std::abs(frame - start) <= std::abs(frame - end) ? before : after};
        }
        return before > -1 || after > -1 ? std::vector<int>{std::max(before, after)} : std::vector<int>();
    }
    if (!clips.empty()) {
        // Clips that have nothing to do with each other
        return {};
    }
    std::vector<int> tracks{activeTrack};
    for (const auto &track : m_timeline.m_allTracks) {
        tracks.push_back(track->getId());
    }
    for (int track : tracks) {
        const int join = closestJoin(track, frame);
        if (join > -1) {
            return {join};
        }
    }
    return {};
}

bool ClipTransitions::add(const std::vector<int> &joins, const QString &assetId)
{
    if (!TransitionsRepository::get()->exists(assetId) || TransitionsRepository::get()->isAudio(assetId)) {
        return false;
    }
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    QString error = i18n("A transition needs two clips next to each other");
    int last = -1;
    for (int clipId : joins) {
        if (!m_timeline.isClip(clipId) || !m_timeline.isTrack(m_timeline.getClipTrackId(clipId))) {
            continue;
        }
        const auto track = m_timeline.getTrackById_const(m_timeline.getClipTrackId(clipId));
        if (track->isAudioTrack()) {
            continue;
        }
        const bool done = track->hasStartMix(clipId) ? replace(clipId, assetId, undo, redo) : create(clipId, assetId, undo, redo, error);
        if (done) {
            last = clipId;
        }
    }
    if (last == -1) {
        pCore->displayMessage(error, ErrorMessage, 5000);
        return false;
    }
    pCore->pushUndo(undo, redo, i18n("Add transition"));
    m_timeline.requestMixSelection(last);
    return true;
}

bool ClipTransitions::replace(int clipId, const QString &assetId, Fun &undo, Fun &redo)
{
    const auto track = m_timeline.getTrackById(m_timeline.getClipTrackId(clipId));
    if (track->isLocked()) {
        return false;
    }
    const MixInfo mix = track->getMixInfo(clipId).first;
    Fun local_undo = []() { return true; };
    Fun local_redo = []() { return true; };
    track->switchMix(clipId, assetId, local_undo, local_redo);
    TimelineModel *timeline = &m_timeline;
    Fun update = [timeline, clipId, start = mix.secondClipInOut.first, end = mix.firstClipInOut.second]() {
        timeline->requestMixSelection(clipId);
        Q_EMIT timeline->invalidateZone(start, end);
        timeline->checkRefresh(start, end);
        return true;
    };
    PUSH_LAMBDA(update, local_redo);
    PUSH_LAMBDA(update, local_undo);
    if (!local_redo()) {
        return false;
    }
    UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    return true;
}

std::pair<int, int> ClipTransitions::spareFrames(const Join &join) const
{
    const auto firstIt = m_timeline.m_allClips.find(join.first);
    const auto secondIt = m_timeline.m_allClips.find(join.second);
    if (firstIt == m_timeline.m_allClips.end() || secondIt == m_timeline.m_allClips.end()) {
        return {Endless, Endless};
    }
    const auto &first = firstIt->second;
    const auto &second = secondIt->second;
    return {first->m_endlessResize ? Endless : std::max(0, first->getMaxDuration() - first->getOut() - 1),
            second->m_endlessResize ? Endless : std::max(0, second->getIn())};
}

bool ClipTransitions::create(int clipId, const QString &assetId, Fun &undo, Fun &redo, QString &error)
{
    const auto trackOf = [this](int id) { return m_timeline.getTrackById_const(m_timeline.getClipTrackId(id)); };
    const auto isLocked = [&trackOf](int id) {
        const auto track = trackOf(id);
        return !track || track->isLocked();
    };
    const int firstClip = clipBefore(clipId);
    if (firstClip == -1 || isLocked(firstClip) || trackOf(firstClip)->hasEndMix(firstClip)) {
        return false;
    }
    if (isLocked(clipId)) {
        error = i18n("This track is locked");
        return false;
    }
    std::vector<Join> joins{{firstClip, clipId}};
    const Join sounds{m_timeline.getClipSplitPartner(firstClip), m_timeline.getClipSplitPartner(clipId)};
    const auto hasTrack = [this](int id) { return m_timeline.isClip(id) && m_timeline.getClipTrackId(id) > -1; };
    if (hasTrack(sounds.first) && hasTrack(sounds.second) && clipBefore(sounds.second) == sounds.first && !isLocked(sounds.second)) {
        const auto track = m_timeline.getTrackById_const(m_timeline.getClipTrackId(sounds.second));
        if (!track->hasStartMix(sounds.second) && !track->hasEndMix(sounds.first)) {
            joins.push_back(sounds);
        }
    }

    // Reserve room for the other end when trimming is required. Frames
    // outside the cut can be used without shortening the visible clip.
    const auto limit = [](int visible, int available) {
        return visible - (std::max(0, visible - available) + 1) / 2;
    };
    int length = pCore->getDurationFromString(KdenliveSettings::mix_duration());
    std::pair<int, int> spare{Endless, Endless};
    for (const Join &join : joins) {
        const auto frames = spareFrames(join);
        const auto track = trackOf(join.first);
        const int cut = m_timeline.getItemPosition(join.second);
        int before = m_timeline.getItemLogicalPlaytime(join.first);
        int after = m_timeline.getItemLogicalPlaytime(join.second);
        if (track->hasStartMix(join.first)) {
            before = cut - track->getMixInfo(join.first).first.firstClipInOut.second;
        }
        if (track->hasEndMix(join.second)) {
            after = track->getMixInfo(join.second).second.secondClipInOut.first - cut;
        }
        length = std::min({length, limit(before, frames.first), limit(after, frames.second)});
        spare = {std::min(spare.first, frames.first), std::min(spare.second, frames.second)};
    }
    if (length < 2) {
        error = i18n("These clips are too short for a transition");
        return false;
    }

    // In the middle if possible, else where there are more frames
    std::pair<int, int> durations;
    durations.first = std::min(length / 2, spare.first);
    durations.second = std::min(length - durations.first, spare.second);
    durations.first = std::min(length - durations.second, spare.first);

    Fun local_undo = []() { return true; };
    Fun local_redo = []() { return true; };
    MagneticTrack *magnet = m_timeline.m_magneticTrack.get();
    const auto fail = [&]() {
        const bool undone = local_undo();
        if (!undone) {
            qCWarning(KDENLIVE_LOG) << "ClipTransitions: rollback of a failed change did not succeed";
        }
        if (magnet) {
            magnet->remember();
        }
        return false;
    };
    if (durations.first + durations.second < length) {
        const bool soundFollows = (!hasTrack(sounds.first) || !isLocked(sounds.first)) && (!hasTrack(sounds.second) || !isLocked(sounds.second));
        if (magnet && magnet->contains(clipId) && soundFollows) {
            durations = {length / 2, length - length / 2};
            const int cutFirst = std::max(0, durations.first - spare.first);
            const int cutSecond = std::max(0, durations.second - spare.second);
            for (int id : {firstClip, sounds.first}) {
                if (cutFirst > 0 && hasTrack(id) &&
                    !m_timeline.requestItemResize(id, m_timeline.getItemLogicalPlaytime(id) - cutFirst, true, true, local_undo, local_redo)) {
                    return fail();
                }
            }
            for (int id : {clipId, sounds.second}) {
                if (cutSecond > 0 && hasTrack(id) &&
                    !m_timeline.requestItemResize(id, m_timeline.getItemLogicalPlaytime(id) - cutSecond, false, true, local_undo, local_redo)) {
                    return fail();
                }
            }
            // Close the gap now, the transition needs both clips together
            magnet->complete(local_undo, local_redo);
            magnet->remember();
        } else if (durations.first + durations.second < std::min(length, ShortestTransition)) {
            error = i18n("There are no spare frames for a transition. Shorten the end of the first clip or the beginning of the second one");
            return false;
        }
    }
    for (const Join &join : joins) {
        const int track = m_timeline.getClipTrackId(join.second);
        const bool isSound = m_timeline.isAudioTrack(track);
        const bool done =
            clipBefore(join.second) == join.first && m_timeline.requestClipMix(isSound ? QString() : assetId, {join.first, join.second}, durations, track,
                                                                              m_timeline.getItemPosition(join.second), true, true, true, local_undo, local_redo, false);
        if (!done) {
            return fail();
        }
    }
    UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    return true;
}
