/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "magneticlayout.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <tuple>

namespace {
using Kind = MagneticLayout::Kind;
using MainClip = MagneticLayout::MainClip;
using Item = MagneticLayout::Item;
using State = MagneticLayout::State;
using Target = MagneticLayout::Target;

/** How an item is tied to the main track */
struct Anchor
{
    enum Type {
        /** To nothing, it keeps its position */
        None,
        /** To the clip it lies over */
        Clip,
        /** Same, but it covers more than this clip: it follows when the clip is pushed, not when it goes somewhere else */
        Background,
        /** It starts after the last clip */
        Tail
    };
    Type type{None};
    int clip{-1};
};

/** All items with the same unit number */
struct Unit
{
    std::vector<const Item *> items;
    int delta{0};
    /** The lower, the sooner it takes its place. The next ones have to make do with what is left */
    int priority{0};

    const Item *first() const
    {
        return *std::min_element(items.begin(), items.end(), [](const Item *a, const Item *b) { return a->start < b->start || (a->start == b->start && a->id < b->id); });
    }
};

enum Priority { Locked, Sound, Pinned, Follower, Orphan };

Anchor findAnchor(const State &state, const Unit &unit)
{
    Anchor anchor;
    if (state.main.empty() || unit.items.empty()) {
        return anchor;
    }
    int start = unit.items.front()->start;
    int end = unit.items.front()->end();
    bool isAudio = true;
    for (const Item *item : unit.items) {
        start = std::min(start, item->start);
        end = std::max(end, item->end());
        isAudio = isAudio && item->isAudio;
    }
    if (start >= state.main.back().end()) {
        anchor.type = Anchor::Tail;
        return anchor;
    }
    int best = 0;
    bool found = false;
    for (const MainClip &clip : state.main) {
        const int overlap = std::min(end, clip.end()) - std::max(start, clip.start);
        if (overlap <= 0) {
            continue;
        }
        if (start <= clip.start && end >= clip.end() && end - start > clip.duration) {
            anchor.type = Anchor::Background;
        }
        // The first clip it covers for the most part, or else the one it covers most
        if (!found && overlap > best) {
            best = overlap;
            anchor.clip = clip.id;
            found = 2 * overlap >= std::min(clip.duration, end - start);
        }
    }
    if (anchor.clip == -1) {
        // In a gap
        anchor.type = Anchor::None;
    } else if (anchor.type == Anchor::Background) {
        if (isAudio && start == 0) {
            // Music from the beginning of the film stays there, even if a clip comes before the others
            anchor.type = Anchor::None;
        }
    } else {
        anchor.type = Anchor::Clip;
    }
    return anchor;
}

std::unordered_map<int, Unit> unitsOf(const State &state)
{
    std::unordered_map<int, Unit> units;
    for (const auto &item : state.items) {
        units[item.second.unit].items.push_back(&item.second);
    }
    return units;
}

/** Where the items that already have their place are */
class Occupancy
{
public:
    bool isFree(const Item &item, int start, int lane) const
    {
        const auto it = m_places.find({lane, item.kind});
        if (it == m_places.end()) {
            return true;
        }
        return std::none_of(it->second.begin(), it->second.end(), [&](const std::pair<int, int> &place) {
            // Subtitles can overlap, but not start together
            return item.kind == Kind::Subtitle ? place.first == start : place.first < start + item.duration && start < place.second;
        });
    }

    void add(const Item &item, int start, int lane) { m_places[{lane, item.kind}].emplace_back(start, start + item.duration); }

private:
    /** Start and end of the items of a kind on a track */
    std::map<std::pair<int, Kind>, std::vector<std::pair<int, int>>> m_places;
};

/** Items that can only move together: one alone, or several joined by mixes */
struct Block
{
    std::vector<int> ids;
    int oldStart;
    int newStart;
    bool changesLane;
};

/** @brief Find what can't slide to its new place on its track */
void findJumps(const State &now, const std::unordered_map<int, int> &newStart, const std::unordered_map<int, int> &newLane, MagneticLayout::Plan &plan)
{
    std::unordered_map<int, int> previousInMix;
    std::unordered_map<int, std::pair<int, int>> mixOf;
    for (const auto &mix : now.mixes) {
        previousInMix[mix.second] = mix.first;
        mixOf[mix.second] = mix;
    }
    std::unordered_map<int, int> itemStart;
    for (const Target &target : plan.targets) {
        itemStart[target.id] = target.start;
    }
    struct Moving
    {
        int id;
        int oldStart;
        int newStart;
        bool changesLane;
    };
    std::map<std::pair<int, Kind>, std::vector<Moving>> lanes;
    for (const MainClip &clip : now.main) {
        // No track has this number
        lanes[{-1, Kind::Clip}].push_back({clip.id, clip.start, newStart.at(clip.id), false});
    }
    for (const auto &it : now.items) {
        const Item &item = it.second;
        if (item.kind != Kind::Subtitle) {
            const auto start = itemStart.find(item.id);
            lanes[{item.lane, item.kind}].push_back({item.id, item.start, start == itemStart.end() ? item.start : start->second, newLane.at(item.id) != item.lane});
        }
    }
    for (auto &lane : lanes) {
        std::sort(lane.second.begin(), lane.second.end(), [](const Moving &a, const Moving &b) { return a.oldStart < b.oldStart; });
        std::vector<Block> blocks;
        for (const Moving &item : lane.second) {
            const auto previous = previousInMix.find(item.id);
            if (previous != previousInMix.end() && !blocks.empty() && blocks.back().ids.back() == previous->second) {
                blocks.back().ids.push_back(item.id);
                blocks.back().changesLane = blocks.back().changesLane || item.changesLane;
            } else {
                blocks.push_back({{item.id}, item.oldStart, item.newStart, item.changesLane});
            }
        }
        // The heaviest sequence of blocks that keep their order slides, the others jump. Mixes don't survive a jump, so they weigh the most
        std::vector<int> weight(blocks.size(), 0);
        std::vector<int> previous(blocks.size(), -1);
        int last = -1;
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (blocks[i].changesLane) {
                continue;
            }
            for (size_t j = 0; j < i; ++j) {
                if (!blocks[j].changesLane && blocks[j].newStart < blocks[i].newStart && weight[j] > weight[i]) {
                    weight[i] = weight[j];
                    previous[i] = int(j);
                }
            }
            weight[i] += blocks[i].ids.size() > 1 ? int(blocks.size()) : 1;
            if (last == -1 || weight[i] > weight[size_t(last)]) {
                last = int(i);
            }
        }
        std::vector<bool> slides(blocks.size(), false);
        for (; last > -1; last = previous[size_t(last)]) {
            slides[size_t(last)] = true;
        }
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (slides[i]) {
                continue;
            }
            for (size_t j = 0; j < blocks[i].ids.size(); ++j) {
                plan.jumps.insert(blocks[i].ids[j]);
                if (j > 0) {
                    plan.brokenMixes.push_back(mixOf.at(blocks[i].ids[j]));
                }
            }
        }
    }
}
} // namespace

const MagneticLayout::MainClip *MagneticLayout::State::mainClip(int id) const
{
    const auto it = std::find_if(main.begin(), main.end(), [id](const MainClip &clip) { return clip.id == id; });
    return it == main.end() ? nullptr : &*it;
}

bool MagneticLayout::State::sameMain(const State &other) const
{
    return std::equal(main.begin(), main.end(), other.main.begin(), other.main.end(),
                      [](const MainClip &a, const MainClip &b) { return a.id == b.id && a.start == b.start && a.duration == b.duration; });
}

bool MagneticLayout::State::isCompact() const
{
    int position = 0;
    for (const MainClip &clip : main) {
        if (clip.start != position) {
            return false;
        }
        position = clip.end();
    }
    return true;
}

int MagneticLayout::slotAt(const State &state, int frame, const std::unordered_set<int> &skipped)
{
    int index = 0;
    // The others are considered as if they had already closed up: a dragged clip changes places with one of them when it covers half of it
    int start = 0;
    for (const MainClip &clip : state.main) {
        if (skipped.count(clip.id) > 0) {
            continue;
        }
        if (2 * frame < 2 * start + clip.duration) {
            break;
        }
        start += clip.duration;
        ++index;
    }
    return index;
}

std::unordered_set<int> MagneticLayout::displaced(const State &before, const State &now)
{
    std::unordered_map<int, int> rank;
    for (const MainClip &clip : before.main) {
        rank.emplace(clip.id, int(rank.size()));
    }
    // The longest sequence of clips in the same order: tails[n] is the last clip of the best one that has n + 1 clips
    std::vector<int> ids;
    std::vector<int> tails;
    std::unordered_map<int, int> previous;
    for (const MainClip &clip : now.main) {
        if (rank.count(clip.id) == 0) {
            continue;
        }
        ids.push_back(clip.id);
        const auto place = std::lower_bound(tails.begin(), tails.end(), clip.id, [&rank](int a, int b) { return rank.at(a) < rank.at(b); });
        previous[clip.id] = place == tails.begin() ? -1 : *std::prev(place);
        if (place == tails.end()) {
            tails.push_back(clip.id);
        } else {
            *place = clip.id;
        }
    }
    std::unordered_set<int> result(ids.begin(), ids.end());
    for (int id = tails.empty() ? -1 : tails.back(); id != -1; id = previous.at(id)) {
        result.erase(id);
    }
    return result;
}

MagneticLayout::Plan MagneticLayout::plan(const State &before, const State &now, const Change &change)
{
    Plan result;

    // The main track
    std::unordered_map<int, int> newStart;
    std::unordered_map<int, const MainClip *> clips;
    for (const MainClip &clip : now.main) {
        clips[clip.id] = &clip;
    }
    int position = 0;
    for (int i = 0; i < int(change.order.size()); ++i) {
        if (i == change.gapIndex) {
            position += change.gapLength;
        }
        const int id = change.order[size_t(i)];
        newStart[id] = position;
        position += clips.at(id)->duration;
    }
    const auto shift = [&](int id) { return newStart.at(id) - clips.at(id)->start; };

    std::unordered_map<int, size_t> beforeIndex;
    for (size_t i = 0; i < before.main.size(); ++i) {
        beforeIndex[before.main[i].id] = i;
    }
    // The closest clip on the left that was not moved nor removed
    const auto survivorBefore = [&](size_t index) {
        while (index > 0) {
            const int id = before.main[--index].id;
            if (newStart.count(id) > 0 && change.moved.count(id) == 0) {
                return id;
            }
        }
        return -1;
    };

    const std::unordered_map<int, Unit> beforeUnits = unitsOf(before);
    std::unordered_map<int, Unit> units = unitsOf(now);

    // Sets the movement of an item tied to a clip. Returns false if the user moved the item
    const auto follow = [&](Unit &unit, int clip, int itemOffset) {
        const auto previous = beforeIndex.find(clip);
        if (previous == beforeIndex.end()) {
            return false;
        }
        const MainClip &old = before.main[previous->second];
        const int clipOffset = clips.at(clip)->start - old.start;
        if (itemOffset != clipOffset) {
            if (itemOffset != 0) {
                return false;
            }
            // Only the clip has moved. If its start was trimmed, the item stays over the same picture
            unit.delta = clips.at(clip)->end() == old.end() ? 0 : clipOffset;
        }
        unit.delta += shift(clip);
        return true;
    };

    std::vector<Unit *> ordered;
    for (auto &it : units) {
        Unit &unit = it.second;
        ordered.push_back(&unit);
        const Item *first = unit.first();
        if (std::any_of(unit.items.begin(), unit.items.end(), [](const Item *item) { return item->locked; })) {
            unit.priority = Locked;
            continue;
        }
        if (first->soundOf > -1 && clips.count(first->soundOf) > 0) {
            unit.priority = Sound;
            unit.delta = shift(first->soundOf);
            const int excess = -first->start - unit.delta;
            if (excess > 0 && excess < first->duration) {
                result.tooEarly.emplace_back(first->id, excess);
            }
            continue;
        }
        unit.priority = Pinned;
        int offset = 0;
        bool known = true;
        for (const Item *item : unit.items) {
            const auto previous = before.items.find(item->id);
            const bool same = previous != before.items.end() && previous->second.lane == item->lane;
            if (!same || (item != unit.items.front() && item->start - previous->second.start != offset)) {
                known = false;
                break;
            }
            offset = item->start - previous->second.start;
        }
        if (!known) {
            // The user just put it there
            continue;
        }
        const Unit &previousUnit = beforeUnits.at(before.items.at(first->id).unit);
        const Anchor anchor = findAnchor(before, previousUnit);
        if (anchor.type == Anchor::None) {
            unit.priority = offset == 0 ? Follower : Pinned;
            continue;
        }
        if (anchor.type == Anchor::Tail) {
            const int last = survivorBefore(before.main.size());
            if (last == -1 || follow(unit, last, offset)) {
                unit.priority = Follower;
            }
            continue;
        }
        const size_t index = beforeIndex.at(anchor.clip);
        const int distance = first->start - offset - before.main[index].start;
        if (newStart.count(anchor.clip) > 0 && (anchor.type == Anchor::Clip || change.moved.count(anchor.clip) == 0)) {
            if (follow(unit, anchor.clip, offset)) {
                unit.priority = Follower;
                if (distance >= 0) {
                    // Its picture was trimmed away
                    unit.delta = std::max(unit.delta, newStart.at(anchor.clip) - first->start);
                }
            }
            continue;
        }
        if (offset != 0) {
            continue;
        }
        // Its clip is gone, it stays where the clip was
        const int left = survivorBefore(index);
        const int hole = left == -1 ? 0 : newStart.at(left) + clips.at(left)->duration;
        unit.delta = hole + distance - first->start;
        unit.priority = anchor.type == Anchor::Background ? Follower : Orphan;
    }
    for (Unit *unit : ordered) {
        unit->delta = std::max(unit->delta, -unit->first()->start);
    }
    std::sort(ordered.begin(), ordered.end(), [](const Unit *a, const Unit *b) {
        const Item *itemA = a->first();
        const Item *itemB = b->first();
        return std::make_tuple(a->priority, itemA->start + a->delta, itemA->id) < std::make_tuple(b->priority, itemB->start + b->delta, itemB->id);
    });

    // Mixes between clips that go different ways
    std::unordered_map<int, int> deltas;
    for (const Unit *unit : ordered) {
        for (const Item *item : unit->items) {
            deltas[item->id] = unit->delta;
        }
    }
    for (const auto &start : newStart) {
        deltas[start.first] = shift(start.first);
    }
    for (const auto &mix : now.mixes) {
        if (deltas.count(mix.first) == 0 || deltas.count(mix.second) == 0 || deltas.at(mix.first) != deltas.at(mix.second)) {
            result.brokenMixes.push_back(mix);
        }
    }
    if (!result.brokenMixes.empty() || !result.tooEarly.empty()) {
        return result;
    }

    // Tracks, in the order in which they are tried
    std::vector<Lane> lanes = now.lanes;
    const auto alternatives = [&](int lane) {
        std::vector<int> found;
        const auto self = std::find_if(lanes.begin(), lanes.end(), [lane](const Lane &l) { return l.id == lane; });
        if (self == lanes.end()) {
            return found;
        }
        const auto add = [&](const Lane &candidate) {
            if (candidate.isAudio == self->isAudio && !candidate.closed) {
                found.push_back(candidate.id);
            }
        };
        // Away from the main track first: up for the video, down for the audio
        if (self->isAudio) {
            std::for_each(std::make_reverse_iterator(self), lanes.rend(), add);
            std::for_each(std::next(self), lanes.end(), add);
        } else {
            std::for_each(std::next(self), lanes.end(), add);
            std::for_each(std::make_reverse_iterator(self), lanes.rend(), add);
        }
        return found;
    };

    Occupancy placed;
    std::unordered_map<int, int> newLane;
    for (size_t u = 0; u < ordered.size(); ++u) {
        const Unit *unit = ordered[u];
        std::map<int, std::vector<const Item *>> byLane;
        for (const Item *item : unit->items) {
            byLane[item->lane].push_back(item);
        }
        for (const auto &group : byLane) {
            const auto fits = [&](int lane) {
                return std::all_of(group.second.begin(), group.second.end(),
                                   [&](const Item *item) { return placed.isFree(*item, item->start + unit->delta, lane); });
            };
            int lane = group.first;
            const bool isSubtitle = group.second.front()->kind == Kind::Subtitle;
            if (unit->priority != Locked && !isSubtitle && !fits(lane)) {
                std::optional<int> free;
                for (int candidate : alternatives(lane)) {
                    if (!fits(candidate)) {
                        continue;
                    }
                    // Not in the way of the ones that come later
                    const bool wanted = std::any_of(ordered.begin() + long(u) + 1, ordered.end(), [&](const Unit *later) {
                        return std::any_of(later->items.begin(), later->items.end(), [&](const Item *other) {
                            return other->lane == candidate && std::any_of(group.second.begin(), group.second.end(), [&](const Item *item) {
                                       const int start = item->start + unit->delta;
                                       const int otherStart = other->start + later->delta;
                                       return item->kind == other->kind && start < otherStart + other->duration && otherStart < start + item->duration;
                                   });
                        });
                    });
                    if (!wanted) {
                        free = candidate;
                        break;
                    }
                }
                if (!free) {
                    result.newLanes.push_back(lane);
                    free = -int(result.newLanes.size());
                    auto self = std::find_if(lanes.begin(), lanes.end(), [lane](const Lane &l) { return l.id == lane; });
                    const Lane created{*free, self->isAudio, false};
                    lanes.insert(created.isAudio ? self : std::next(self), created);
                }
                lane = *free;
            }
            for (const Item *item : group.second) {
                int start = item->start + unit->delta;
                while (isSubtitle && unit->priority != Locked && !placed.isFree(*item, start, lane)) {
                    ++start;
                }
                placed.add(*item, start, lane);
                newLane[item->id] = lane;
                if (start != item->start || lane != item->lane) {
                    result.targets.push_back({item->id, start, lane});
                }
            }
        }
    }
    for (const MainClip &clip : now.main) {
        if (newStart.at(clip.id) != clip.start) {
            result.targets.push_back({clip.id, newStart.at(clip.id), 0});
        }
    }
    findJumps(now, newStart, newLane, result);
    return result;
}
