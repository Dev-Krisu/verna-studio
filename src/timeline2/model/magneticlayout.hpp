/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

/** @brief The arithmetic of the magnetic mode: where everything goes when the clips of the main track change.
 *
 *  The clips of the main track follow each other without a gap. Whatever lies over them (or under them, for the sound) travels with the clip it covers.
 *  This class only computes positions, see MagneticTrack for the part that reads and changes the timeline.
 */
class MagneticLayout
{
public:
    enum class Kind { Clip, Composition, Subtitle };

    /** @brief A clip of the main track. All positions here are those of the edit points: a mix with the next clip does not count */
    struct MainClip
    {
        int id;
        int start;
        int duration;
        int end() const { return start + duration; }
    };

    /** @brief Anything that is not a clip of the main track */
    struct Item
    {
        int id;
        Kind kind;
        /** Track id, or SubtitleLane minus the layer */
        int lane;
        int start;
        int duration;
        /** Items with the same number never change their distances */
        int unit;
        /** The clip of the main track that this one is the sound of, or -1 */
        int soundOf;
        bool isAudio;
        /** On a locked track */
        bool locked;
        int end() const { return start + duration; }
    };

    struct Lane
    {
        int id;
        bool isAudio;
        /** Nothing can be sent there: a locked track, or the main one */
        bool closed;
    };

    static constexpr int SubtitleLane = -1000;

    /** @brief The timeline at some point */
    struct State
    {
        /** In their order on the track */
        std::vector<MainClip> main;
        std::unordered_map<int, Item> items;
        /** All tracks, from bottom to top */
        std::vector<Lane> lanes;
        /** Pairs of clips joined by a mix */
        std::vector<std::pair<int, int>> mixes;

        const MainClip *mainClip(int id) const;
        /** True if the clips of the main track are the same, at the same place */
        bool sameMain(const State &other) const;
        /** True if the clips of the main track have no gap between them, nor before the first one */
        bool isCompact() const;
    };

    /** @brief What has to happen on the main track */
    struct Change
    {
        /** All clips of the main track, in the wanted order */
        std::vector<int> order;
        /** Leave gapLength frames empty before the clip with this index */
        int gapIndex{-1};
        int gapLength{0};
        /** Clips of the main track that change places with others, as opposed to those that are only pushed */
        std::unordered_set<int> moved;
    };

    struct Target
    {
        int id;
        int start;
        /** The track. -1 is the first item of Plan::newLanes, -2 the second one... It never changes for the clips of the main track */
        int lane;
    };

    struct Plan
    {
        /** Only what changes */
        std::vector<Target> targets;
        /** Items that have to be taken out of their track before the others move, because they go past them or to another track */
        std::unordered_set<int> jumps;
        /** Tracks to create: above this one for video, below for audio */
        std::vector<int> newLanes;
        /** Mixes that can't survive. If there are any, they have to be removed first and the plan has to be made again */
        std::vector<std::pair<int, int>> brokenMixes;
        /** Sounds that would start before the timeline, and how much of their start has to be cut. Then the plan has to be made again */
        std::vector<std::pair<int, int>> tooEarly;
    };

    /** @brief Compute the new positions
     *  @param before the timeline before the action of the user, it tells what belongs to what
     *  @param now the timeline as it is
     */
    static Plan plan(const State &before, const State &now, const Change &change);

    /** @brief The index in the main track where a clip lands if it is dropped at this frame: at the closest cut
     *  @param skipped clips that are being moved, they don't count
     */
    static int slotAt(const State &state, int frame, const std::unordered_set<int> &skipped = {});

    /** @brief The clips of the main track that are not in the same order as before. As few as possible */
    static std::unordered_set<int> displaced(const State &before, const State &now);
};
