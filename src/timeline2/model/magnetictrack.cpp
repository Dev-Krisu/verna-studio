/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "magnetictrack.hpp"

#include "bin/model/subtitlemodel.hpp"
#include "core.h"
#include "doc/docundostack.hpp"
#include "groupsmodel.hpp"
#include "kdenlive_debug.h"
#include "macros.hpp"
#include "timelinemodel.hpp"
#include "trackmodel.hpp"

#include <KLocalizedString>
#include <QScopedValueRollback>
#include <algorithm>

using Kind = MagneticLayout::Kind;
using Item = MagneticLayout::Item;
using State = MagneticLayout::State;
using Target = MagneticLayout::Target;

namespace {
/** No change at all: the clips keep their order, the gaps are closed */
MagneticLayout::Change sameOrder(const State &state)
{
    MagneticLayout::Change change;
    for (const MagneticLayout::MainClip &clip : state.main) {
        change.order.push_back(clip.id);
    }
    return change;
}

int indexOf(const MagneticLayout::Change &change, int clipId)
{
    return int(std::find(change.order.begin(), change.order.end(), clipId) - change.order.begin());
}
} // namespace

MagneticTrack::MagneticTrack(TimelineModel &timeline, std::weak_ptr<DocUndoStack> undoStack)
    : m_timeline(timeline)
    , m_undoStack(std::move(undoStack))
{
    if (const auto stack = m_undoStack.lock()) {
        stack->setCompletion(this, [this](Fun &undo, Fun &redo) { return complete(undo, redo); });
        // Also when something is undone
        m_connection = QObject::connect(stack.get(), &QUndoStack::indexChanged, &m_timeline, [this]() { remember(); });
    }
    remember();
}

MagneticTrack::~MagneticTrack()
{
    QObject::disconnect(m_connection);
    if (const auto stack = m_undoStack.lock()) {
        stack->setCompletion(this, {});
    }
}

int MagneticTrack::trackId() const
{
    for (const auto &track : m_timeline.m_allTracks) {
        if (!track->isAudioTrack()) {
            return track->isLocked() ? -1 : track->getId();
        }
    }
    return -1;
}

bool MagneticTrack::contains(int itemId) const
{
    const int main = trackId();
    return main > -1 && m_timeline.isClip(itemId) && m_timeline.getClipTrackId(itemId) == main;
}

State MagneticTrack::read() const
{
    State state;
    const int main = trackId();
    const GroupsModel &groups = *m_timeline.m_groups;

    // Items of a group stay together. The selection is not one
    const auto unitOf = [&](int id) {
        int unit = id;
        for (int parent = groups.getDirectAncestor(id); parent > -1 && groups.getType(parent) != GroupType::Selection; parent = groups.getDirectAncestor(parent)) {
            unit = parent;
        }
        return unit;
    };
    std::vector<std::pair<int, int>> otherMixes;
    for (const auto &track : m_timeline.m_allTracks) {
        const int tid = track->getId();
        const bool isAudio = track->isAudioTrack();
        state.lanes.push_back({tid, isAudio, track->isLocked() || tid == main});
        for (const auto &it : track->m_allClips) {
            const int id = it.first;
            const int start = m_timeline.getItemLogicalPosition(id);
            const int duration = m_timeline.getItemLogicalPlaytime(id);
            if (tid == main) {
                state.main.push_back({id, start, duration});
                continue;
            }
            int unit = unitOf(id);
            int soundOf = -1;
            if (isAudio && main > -1) {
                const int parent = groups.getDirectAncestor(id);
                if (parent > -1 && groups.getType(parent) == GroupType::AVSplit) {
                    for (int sibling : groups.getDirectChildren(parent)) {
                        if (m_timeline.isClip(sibling) && m_timeline.getClipTrackId(sibling) == main) {
                            soundOf = sibling;
                            unit = id;
                        }
                    }
                }
            }
            state.items[id] = {id, Kind::Clip, tid, start, duration, unit, soundOf, isAudio, track->isLocked()};
        }
        for (const auto &it : track->m_allCompositions) {
            const int id = it.first;
            state.items[id] = {id,  Kind::Composition, tid, m_timeline.getCompositionPosition(id), m_timeline.getCompositionPlaytime(id), unitOf(id), -1, isAudio,
                               track->isLocked()};
        }
        for (auto it = track->m_mixList.constBegin(); it != track->m_mixList.constEnd(); ++it) {
            state.mixes.emplace_back(it.key(), it.value());
            if (tid != main) {
                otherMixes.emplace_back(it.key(), it.value());
            }
        }
    }
    if (m_timeline.m_subtitleModel) {
        const double fps = pCore->getCurrentFps();
        const bool locked = m_timeline.m_subtitleModel->isLocked();
        for (int id : m_timeline.m_subtitleModel->getAllSubIds()) {
            state.items[id] = {id,
                               Kind::Subtitle,
                               MagneticLayout::SubtitleLane - m_timeline.m_subtitleModel->getLayerForId(id),
                               m_timeline.m_subtitleModel->getStartPosForId(id).frames(fps),
                               m_timeline.m_subtitleModel->getSubtitlePlaytime(id),
                               unitOf(id),
                               -1,
                               false,
                               locked};
        }
    }
    // A mix also ties its clips together, except the sound of the main track that follows its video
    for (const auto &mix : otherMixes) {
        const auto first = state.items.find(mix.first);
        const auto second = state.items.find(mix.second);
        if (first == state.items.end() || second == state.items.end() || first->second.soundOf > -1 || second->second.soundOf > -1) {
            continue;
        }
        const int joined = second->second.unit;
        for (auto &it : state.items) {
            if (it.second.unit == joined) {
                it.second.unit = first->second.unit;
            }
        }
    }
    std::sort(state.main.begin(), state.main.end(), [](const auto &a, const auto &b) { return a.start < b.start; });
    return state;
}

void MagneticTrack::remember()
{
    if (m_busy || m_timeline.m_closing) {
        return;
    }
    m_known = read();
    m_knownTrack = trackId();
}

bool MagneticTrack::complete(Fun &undo, Fun &redo)
{
    const int main = trackId();
    if (m_busy || m_timeline.m_closing || main == -1) {
        return false;
    }
    const State now = read();
    if (main == m_knownTrack && now.sameMain(m_known)) {
        return false;
    }
    // If another track became the main one, what was known of the previous one is useless
    const State before = main == m_knownTrack ? m_known : now;
    MagneticLayout::Change change = sameOrder(now);
    change.moved = MagneticLayout::displaced(before, now);
    if (!apply(before, change, undo, redo)) {
        qCWarning(KDENLIVE_LOG) << "The gaps of the main track could not be closed";
        return false;
    }
    return true;
}

bool MagneticTrack::closeGaps()
{
    if (trackId() == -1) {
        return false;
    }
    const State now = read();
    if (now.isCompact()) {
        return true;
    }
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    if (!apply(now, sameOrder(now), undo, redo)) {
        return false;
    }
    remember();
    pCore->pushUndo(undo, redo, i18n("Close gaps"));
    return true;
}

int MagneticTrack::cutAt(int frame, const std::unordered_set<int> &ignored) const
{
    if (trackId() == -1) {
        return -1;
    }
    const State state = read();
    int index = MagneticLayout::slotAt(state, frame, ignored);
    int cut = 0;
    for (const MagneticLayout::MainClip &clip : state.main) {
        if (index == 0) {
            break;
        }
        if (ignored.count(clip.id) == 0) {
            cut = clip.end();
            --index;
        }
    }
    return cut;
}

int MagneticTrack::makeRoom(int frame, int duration, Fun &undo, Fun &redo)
{
    if (trackId() == -1) {
        return -1;
    }
    const State now = read();
    MagneticLayout::Change change = sameOrder(now);
    change.gapIndex = MagneticLayout::slotAt(now, frame);
    change.gapLength = duration;
    int position = 0;
    for (int i = 0; i < change.gapIndex; ++i) {
        position += now.main[size_t(i)].duration;
    }
    return apply(now, change, undo, redo) ? position : -1;
}

bool MagneticTrack::makeRoomForClip(int clipId, int extra, bool right, Fun &undo, Fun &redo)
{
    if (!contains(clipId)) {
        return false;
    }
    if (extra <= 0) {
        return true;
    }
    const State now = read();
    MagneticLayout::Change change = sameOrder(now);
    change.gapIndex = indexOf(change, clipId) + (right ? 1 : 0);
    change.gapLength = extra;
    return apply(now, change, undo, redo);
}

bool MagneticTrack::reorder(const std::unordered_set<int> &clips, int frame, Fun &undo, Fun &redo)
{
    const State now = read();
    MagneticLayout::Change change;
    std::vector<int> taken;
    for (const MagneticLayout::MainClip &clip : now.main) {
        (clips.count(clip.id) > 0 ? taken : change.order).push_back(clip.id);
    }
    if (trackId() == -1 || taken.empty()) {
        return false;
    }
    change.order.insert(change.order.begin() + MagneticLayout::slotAt(now, frame, clips), taken.begin(), taken.end());
    if (change.order == sameOrder(now).order) {
        return false;
    }
    change.moved = clips;
    if (!apply(now, change, undo, redo)) {
        return false;
    }
    // There is nothing left to complete
    remember();
    return true;
}

bool MagneticTrack::apply(const State &before, const MagneticLayout::Change &change, Fun &undo, Fun &redo)
{
    QWriteLocker locker(&m_timeline.m_lock);
    const QScopedValueRollback<bool> busy(m_busy, true);
    Fun local_undo = []() { return true; };
    Fun local_redo = []() { return true; };
    const auto fail = [&local_undo]() {
        const bool undone = local_undo();
        if (!undone) {
            qCWarning(KDENLIVE_LOG) << "MagneticTrack: rollback of a failed change did not succeed";
        }
        return false;
    };
    State now = read();
    MagneticLayout::Plan plan = MagneticLayout::plan(before, now, change);
    // Every round removes at least one mix or shortens one sound; the round cap guarantees termination even if a plan stops converging
    int roundsLeft = static_cast<int>(now.items.size() + now.mixes.size()) + 16;
    while (!plan.brokenMixes.empty() || !plan.tooEarly.empty()) {
        if (--roundsLeft < 0) {
            qCWarning(KDENLIVE_LOG) << "MagneticTrack: planning did not converge, rolling back";
            return fail();
        }
        for (const auto &mix : plan.brokenMixes) {
            if (!m_timeline.removeMixWithUndo(mix.second, local_undo, local_redo)) {
                return fail();
            }
        }
        for (const auto &sound : plan.tooEarly) {
            const int duration = m_timeline.getItemLogicalPlaytime(sound.first) - sound.second;
            if (!m_timeline.requestItemResize(sound.first, duration, false, true, local_undo, local_redo)) {
                return fail();
            }
        }
        const State next = read();
        const MagneticLayout::Plan nextPlan = MagneticLayout::plan(before, next, change);
        if (nextPlan.brokenMixes.size() + nextPlan.tooEarly.size() > 0 && next.mixes.size() >= now.mixes.size() && plan.tooEarly.empty()) {
            return fail();
        }
        now = next;
        plan = nextPlan;
    }
    if (!move(now, plan, local_undo, local_redo)) {
        return fail();
    }
    UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    return true;
}

bool MagneticTrack::move(const State &now, const MagneticLayout::Plan &plan, Fun &undo, Fun &redo)
{
    if (plan.targets.empty()) {
        return true;
    }
    std::vector<int> createdTracks;
    for (int neighbour : plan.newLanes) {
        const bool isAudio = m_timeline.isAudioTrack(neighbour);
        int created = -1;
        // Away from the main track
        if (!m_timeline.requestTrackInsertion(m_timeline.getTrackPosition(neighbour) + (isAudio ? 0 : 1), created, QString(), isAudio, undo, redo)) {
            return false;
        }
        createdTracks.push_back(created);
    }

    struct Moving
    {
        int id;
        int from;
        int oldPosition;
        int track;
        int position;
        bool isClip;
    };
    std::vector<Moving> slides;
    std::vector<Moving> jumps;
    std::vector<Target> subtitles;
    QMap<int, std::pair<MixInfo, MixInfo>> mixes;
    std::unordered_set<int> tracksWithMix;
    // A place that is free for sure
    int parking = 1;
    for (const auto &clip : now.main) {
        parking = std::max(parking, clip.end());
    }
    for (const auto &item : now.items) {
        parking = std::max(parking, item.second.end());
    }
    for (const Target &target : plan.targets) {
        parking = std::max(parking, target.start);
    }
    for (const Target &target : plan.targets) {
        if (m_timeline.isSubTitle(target.id)) {
            subtitles.push_back(target);
            continue;
        }
        const bool isClip = m_timeline.isClip(target.id);
        const int track = m_timeline.getItemTrackId(target.id);
        const int position = m_timeline.getItemPosition(target.id);
        Moving moving{target.id, track, position, track, target.start, isClip};
        const auto item = now.items.find(target.id);
        if (item != now.items.end()) {
            if (target.lane < 0) {
                moving.track = createdTracks[size_t(-target.lane - 1)];
            } else {
                moving.track = target.lane;
            }
        }
        if (isClip) {
            // The clip starts before its edit point if there is a mix
            moving.position -= m_timeline.getItemLogicalPosition(target.id) - position;
            const auto mix = m_timeline.getTrackById_const(track)->getMixInfo(target.id);
            if (mix.first.firstClipId > -1 || mix.second.firstClipId > -1) {
                mixes.insert(target.id, mix);
                tracksWithMix.insert(track);
            }
        }
        (plan.jumps.count(target.id) > 0 ? jumps : slides).push_back(moving);
    }

    Fun sync_mixes = [this, tracksWithMix]() {
        for (int tid : tracksWithMix) {
            m_timeline.getTrackById_const(tid)->syncronizeMixes(true);
        }
        return true;
    };
    std::vector<int> moved;
    for (const Moving &moving : slides) {
        moved.push_back(moving.id);
    }
    Fun update_view = [this, moved]() {
        const QVector<int> roles{TimelineModel::StartRole};
        for (int id : moved) {
            const QModelIndex index = m_timeline.isClip(id) ? m_timeline.makeClipIndexFromID(id) : m_timeline.makeCompositionIndexFromID(id);
            m_timeline.notifyChange(index, index, roles);
        }
        m_timeline.updateDuration();
        return true;
    };
    // This is what is done last when undoing
    PUSH_LAMBDA(sync_mixes, undo);

    const auto moveComposition = [&](const Moving &moving, int track, int position) {
        return m_timeline.requestCompositionMove(moving.id, track, -1, position, track != moving.from, true, undo, redo);
    };

    // What goes past the others steps aside first
    for (const Moving &moving : jumps) {
        const bool done = moving.isClip ? m_timeline.getTrackById(moving.from)->requestClipDeletion(moving.id, true, true, undo, redo, true, false)
                                        : m_timeline.requestCompositionMove(moving.id, moving.from, -1, parking, true, true, undo, redo);
        if (!done) {
            return false;
        }
        if (!moving.isClip) {
            parking += m_timeline.getCompositionPlaytime(moving.id) + 1;
        }
    }
    // The others never meet: from the left if they go to the left, from the right if they go to the right
    std::sort(slides.begin(), slides.end(), [](const Moving &a, const Moving &b) {
        const bool leftA = a.position < a.oldPosition;
        const bool leftB = b.position < b.oldPosition;
        if (leftA != leftB) {
            return leftA;
        }
        return leftA ? a.oldPosition < b.oldPosition : a.oldPosition > b.oldPosition;
    });
    const auto moveClip = [&](const Moving &moving, bool updateView) {
        QMap<int, int> together{{moving.id, moving.from}};
        const auto mix = mixes.value(moving.id);
        if (mix.first.firstClipId > -1) {
            together.insert(mix.first.firstClipId, moving.from);
        }
        if (mix.second.secondClipId > -1) {
            together.insert(mix.second.secondClipId, moving.from);
        }
        return m_timeline.requestClipMove(moving.id, moving.track, moving.position, false, updateView, true, true, undo, redo, false, true, together, mix) ==
               TimelineModel::MoveSuccess;
    };
    for (const Moving &moving : slides) {
        if (moving.isClip ? !moveClip(moving, false) : !moveComposition(moving, moving.track, moving.position)) {
            return false;
        }
    }
    for (const Moving &moving : jumps) {
        const bool done = moving.isClip ? moveClip(moving, true)
                                        : m_timeline.requestCompositionMove(moving.id, moving.track, -1, moving.position, true, true, undo, redo);
        if (!done) {
            return false;
        }
    }
    if (!moveSubtitles(subtitles, undo, redo)) {
        return false;
    }
    sync_mixes();
    PUSH_LAMBDA(sync_mixes, redo);
    update_view();
    PUSH_LAMBDA(update_view, redo);
    PUSH_LAMBDA(update_view, undo);
    return true;
}

bool MagneticTrack::moveSubtitles(const std::vector<Target> &targets, Fun &undo, Fun &redo)
{
    if (targets.empty()) {
        return true;
    }
    const double fps = pCore->getCurrentFps();
    const auto &model = m_timeline.m_subtitleModel;
    std::unordered_map<int, Target> waiting;
    int parking = 1;
    for (const Target &target : targets) {
        waiting.emplace(target.id, target);
        parking = std::max(parking, target.start);
    }
    for (int id : model->getAllSubIds()) {
        parking = std::max(parking, model->getStartPosForId(id).frames(fps));
    }
    bool first = true;
    const auto moveTo = [&](int id, int position, bool last) {
        const bool done = m_timeline.requestSubtitleMove(id, model->getLayerForId(id), position, true, first, last, true, undo, redo);
        first = false;
        return done;
    };
    // Two of them can't start at the same time on a layer: those whose place is free go first
    while (!waiting.empty()) {
        std::unordered_map<int, std::unordered_set<int>> starts;
        for (int id : model->getAllSubIds()) {
            starts[model->getLayerForId(id)].insert(model->getStartPosForId(id).frames(fps));
        }
        auto next = std::find_if(waiting.begin(), waiting.end(), [&](const auto &it) { return starts[model->getLayerForId(it.first)].count(it.second.start) == 0; });
        if (next == waiting.end()) {
            if (!moveTo(waiting.begin()->first, ++parking, false)) {
                return false;
            }
            continue;
        }
        if (!moveTo(next->first, next->second.start, waiting.size() == 1)) {
            return false;
        }
        waiting.erase(next);
    }
    return true;
}
