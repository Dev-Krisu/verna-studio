/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "test_utils.hpp"
// test specific headers
#include "doc/kdenlivedoc.h"
#include "timeline2/model/magneticlayout.hpp"

#include <map>
#include <random>
#include <tuple>

using namespace fakeit;

namespace {
using Layout = MagneticLayout;

Layout::Item clipOver(int id, int lane, int start, int duration)
{
    return {id, Layout::Kind::Clip, lane, start, duration, id, -1, false, false};
}

Layout::Change orderOf(const std::vector<int> &ids)
{
    Layout::Change change;
    change.order = ids;
    return change;
}

int targetOf(const Layout::Plan &plan, int id)
{
    for (const Layout::Target &target : plan.targets) {
        if (target.id == id) {
            return target.start;
        }
    }
    return -1;
}
} // namespace

TEST_CASE("Positions in the magnetic mode", "[Magnetic]")
{
    Layout::State before;
    before.main = {{1, 0, 100}, {2, 100, 50}, {3, 150, 80}};
    before.lanes = {{10, false, true}, {11, false, false}};

    SECTION("What lies over a clip moves with it")
    {
        before.items[20] = clipOver(20, 11, 160, 10);
        Layout::State now = before;
        now.main.erase(now.main.begin());
        const Layout::Plan plan = Layout::plan(before, now, orderOf({2, 3}));
        REQUIRE(targetOf(plan, 2) == 0);
        REQUIRE(targetOf(plan, 3) == 50);
        REQUIRE(targetOf(plan, 20) == 60);
    }

    SECTION("Only what changes is in the plan")
    {
        REQUIRE(Layout::plan(before, before, orderOf({1, 2, 3})).targets.empty());
        Layout::Change change = orderOf({1, 2, 3});
        change.gapIndex = 2;
        change.gapLength = 30;
        const Layout::Plan plan = Layout::plan(before, before, change);
        REQUIRE(plan.targets.size() == 1);
        REQUIRE(targetOf(plan, 3) == 180);
    }

    SECTION("The closest cut")
    {
        REQUIRE(Layout::slotAt(before, 0) == 0);
        REQUIRE(Layout::slotAt(before, 49) == 0);
        REQUIRE(Layout::slotAt(before, 50) == 1);
        REQUIRE(Layout::slotAt(before, 1000) == 3);
        // A dragged clip changes places when it covers half of the other one
        REQUIRE(Layout::slotAt(before, 24, {1}) == 0);
        REQUIRE(Layout::slotAt(before, 25, {1}) == 1);
        REQUIRE(Layout::slotAt(before, 49, {2}) == 0);
        REQUIRE(Layout::slotAt(before, 50, {2}) == 1);
    }

    SECTION("The clips that changed places")
    {
        Layout::State now = before;
        std::swap(now.main[0], now.main[2]);
        REQUIRE(Layout::displaced(before, before).empty());
        REQUIRE(Layout::displaced(before, now).size() == 2);
    }
}

TEST_CASE("The main track has no gaps in the magnetic mode", "[Magnetic]")
{
    auto binModel = pCore->projectItemModel();
    binModel->clean();
    std::shared_ptr<DocUndoStack> undoStack = std::make_shared<DocUndoStack>(nullptr);
    KdenliveDoc document(undoStack);
    pCore->projectManager()->testSetDocument(&document);
    QDateTime documentDate = QDateTime::currentDateTime();
    KdenliveTests::updateTimeline(false, QString(), QString(), documentDate, 0);
    auto timeline = document.getTimeline(document.uuid());
    pCore->projectManager()->testSetActiveTimeline(timeline);
    timeline->setMirrorTracksFollow(false);

    while (timeline->getTracksIds(true).count() > 1) {
        REQUIRE(timeline->requestTrackDeletion(timeline->getTracksIds(true).constFirst()));
    }
    while (timeline->getTracksIds(false).count() > 1) {
        REQUIRE(timeline->requestTrackDeletion(timeline->getTracksIds(false).constFirst()));
    }
    const int main = timeline->getTracksIds(false).constFirst();
    const int sound = timeline->getTracksIds(true).constFirst();

    const QString binId = KdenliveTests::createAVProducer(pCore->getProjectProfile(), binModel);
    const QString titleId = KdenliveTests::createProducer(pCore->getProjectProfile(), "red", binModel, 10, false);
    const int duration = timeline->binClipsDuration(binId);
    REQUIRE(duration > 20);

    const auto position = [&](int id) { return timeline->getClipPosition(id); };
    const auto isCompact = [&]() {
        std::map<int, int> clips;
        for (int id : timeline->getItemsInRange(main, 0, -1, false)) {
            clips[position(id)] = timeline->getClipPlaytime(id);
        }
        int end = 0;
        for (const auto &clip : clips) {
            if (clip.first != end) {
                return false;
            }
            end += clip.second;
        }
        return true;
    };
    const auto check = [&]() {
        REQUIRE(timeline->checkConsistency());
        REQUIRE(isCompact());
        for (int id : timeline->getItemsInRange(main, 0, -1, false)) {
            const int partner = timeline->getClipSplitPartner(id);
            if (partner > -1) {
                REQUIRE(position(partner) == position(id));
                REQUIRE(timeline->getClipPlaytime(partner) == timeline->getClipPlaytime(id));
            }
        }
    };

    // Three clips with sound, and a title over the last one
    QList<int> clips;
    REQUIRE(timeline->requestClipsPlacement({binId, binId, binId}, main, -1, 0, clips));
    REQUIRE(clips.count() == 3);
    const int first = clips.at(0);
    const int second = clips.at(1);
    const int third = clips.at(2);
    QList<int> titles;
    REQUIRE(timeline->requestClipsPlacement({titleId}, -1, timeline->getTracksCount(), 2 * duration + 5, titles));
    const int title = titles.constFirst();
    const int titleTrack = timeline->getClipTrackId(title);
    REQUIRE(titleTrack != main);
    const auto startIs = [&](int a, int b, int c, int t) {
        REQUIRE(position(first) == a);
        REQUIRE(position(second) == b);
        REQUIRE(position(third) == c);
        REQUIRE(position(title) == t);
    };
    startIs(0, duration, 2 * duration, 2 * duration + 5);

    SECTION("Nothing changes in the classic mode")
    {
        REQUIRE_FALSE(timeline->isMagnetic());
        REQUIRE(timeline->magneticTrackId() == -1);
        REQUIRE(timeline->requestItemDeletionAndCleanup(first));
        REQUIRE(position(second) == duration);
        // Switching the mode on closes the gap, this can be undone
        const int steps = undoStack->count();
        timeline->setMagnetic(true, true);
        REQUIRE(undoStack->count() == steps + 1);
        REQUIRE(position(second) == 0);
        REQUIRE(position(third) == duration);
        REQUIRE(position(title) == duration + 5);
        check();
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(position(second) == duration);
        REQUIRE(position(title) == 2 * duration + 5);
        // Back to the classic mode
        timeline->setMagnetic(false, true);
        REQUIRE(timeline->requestItemDeletionAndCleanup(second));
        REQUIRE(position(third) == 2 * duration);
    }

    SECTION("Deleting a clip closes the gap")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(timeline->magneticTrackId() == main);
        const int steps = undoStack->count();
        REQUIRE(timeline->requestItemDeletionAndCleanup(second));
        REQUIRE(undoStack->count() == steps + 1);
        check();
        REQUIRE(position(first) == 0);
        REQUIRE(position(third) == duration);
        REQUIRE(position(title) == duration + 5);
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        undoStack->redo();
        check();
        REQUIRE(position(third) == duration);
        REQUIRE(position(title) == duration + 5);
        // The other tracks are free
        REQUIRE(timeline->requestClipsPlacement({titleId}, titleTrack, -1, 3 * duration, titles));
        REQUIRE(timeline->requestItemDeletionAndCleanup(title));
        REQUIRE(position(titles.constFirst()) == 3 * duration);
        check();
    }

    SECTION("Dropping clips parts the others")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(timeline->magneticPosition(duration + 3, -1, true) == duration);
        QList<int> dropped;
        const int steps = undoStack->count();
        REQUIRE(timeline->requestClipsPlacement({binId, binId}, main, -1, duration + 3, dropped));
        REQUIRE(undoStack->count() == steps + 1);
        check();
        REQUIRE(dropped.count() == 2);
        REQUIRE(position(dropped.at(0)) == duration);
        REQUIRE(position(dropped.at(1)) == 2 * duration);
        startIs(0, 3 * duration, 4 * duration, 4 * duration + 5);
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        undoStack->redo();
        check();
        startIs(0, 3 * duration, 4 * duration, 4 * duration + 5);
        // After the end there is no gap either
        REQUIRE(timeline->requestClipsPlacement({binId}, main, -1, 50 * duration, dropped));
        check();
        REQUIRE(position(dropped.constFirst()) == 5 * duration);
    }

    SECTION("Inserting a clip in another way parts the others too")
    {
        timeline->setMagnetic(true, true);
        int id = -1;
        REQUIRE(timeline->requestClipInsertion(binId, main, 1, id, true, true, false));
        check();
        REQUIRE(position(id) == 0);
        REQUIRE(position(first) == duration);
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("Changing the order")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(timeline->isMagneticClip(third, true));
        REQUIRE_FALSE(timeline->isMagneticClip(title, true));
        const int steps = undoStack->count();
        REQUIRE(timeline->requestItemMoveAndCleanup(third, main, -1, 1, true));
        REQUIRE(undoStack->count() == steps + 1);
        check();
        // The title is still over the same picture
        startIs(duration, 2 * duration, 0, 5);
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        undoStack->redo();
        check();
        startIs(duration, 2 * duration, 0, 5);
        // With the sound as well
        REQUIRE(timeline->requestItemMoveAndCleanup(timeline->getClipSplitPartner(third), sound, -1, 10 * duration, true));
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        // Nothing to do
        const int before = undoStack->count();
        timeline->requestItemMoveAndCleanup(second, main, -1, duration + 2, true);
        REQUIRE(undoStack->count() == before);
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("Moving between the tracks")
    {
        timeline->setMagnetic(true, true);
        // From the main track to another one
        REQUIRE(timeline->requestItemMoveAndCleanup(first, titleTrack, -1, 0, true));
        check();
        REQUIRE(position(first) == 0);
        REQUIRE(timeline->getClipTrackId(first) == titleTrack);
        REQUIRE(position(second) == 0);
        REQUIRE(position(third) == duration);
        REQUIRE(position(title) == duration + 5);
        // And back, between the two others
        REQUIRE(timeline->requestItemMoveAndCleanup(first, main, -1, duration - 2, true));
        check();
        REQUIRE(position(second) == 0);
        REQUIRE(position(first) == duration);
        REQUIRE(position(third) == 2 * duration);
        REQUIRE(position(title) == 2 * duration + 5);
        undoStack->undo();
        check();
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("Trimming")
    {
        timeline->setMagnetic(true, true);
        const int steps = undoStack->count();
        // The end
        REQUIRE(timeline->requestItemResize(first, duration - 8, true, true) == duration - 8);
        REQUIRE(undoStack->count() == steps + 1);
        check();
        startIs(0, duration - 8, 2 * duration - 8, 2 * duration - 3);
        // The start: the clip stays where it is
        REQUIRE(timeline->requestItemResize(second, duration - 6, false, true) == duration - 6);
        check();
        startIs(0, duration - 8, 2 * duration - 14, 2 * duration - 9);
        // Longer again
        REQUIRE(timeline->requestItemResize(second, duration, false, true) == duration);
        check();
        startIs(0, duration - 8, 2 * duration - 8, 2 * duration - 3);
        REQUIRE(timeline->requestItemResize(first, duration, true, true) == duration);
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        for (int i = 0; i < 4; ++i) {
            undoStack->undo();
            check();
        }
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        for (int i = 0; i < 4; ++i) {
            undoStack->redo();
            check();
        }
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("The trimming preview can be reverted")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(timeline->requestItemResize(first, duration - 8, true, true) == duration - 8);
        const int steps = undoStack->count();
        Fun undo = []() { return true; };
        Fun redo = []() { return true; };
        REQUIRE(timeline->requestItemResize(first, duration, true, true, undo, redo));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(position(second) == duration);
        REQUIRE(undo());
        REQUIRE(timeline->checkConsistency());
        REQUIRE(position(second) == duration - 8);
        REQUIRE(position(title) == 2 * duration - 3);
        REQUIRE(undoStack->count() == steps);
        check();
    }

    SECTION("Cutting")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(TimelineFunctions::requestClipCut(timeline, second, duration + 10));
        check();
        const int part = timeline->getClipByPosition(main, duration + 12);
        REQUIRE(part != second);
        REQUIRE(timeline->requestItemDeletionAndCleanup(part));
        check();
        startIs(0, duration, duration + 10, duration + 15);
        undoStack->undo();
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("Changing the speed")
    {
        timeline->setMagnetic(true, true);
        REQUIRE(timeline->requestClipTimeWarp(first, 50., false, true));
        check();
        const int slow = timeline->getClipPlaytime(first);
        REQUIRE(slow > duration);
        startIs(0, slow, slow + duration, slow + duration + 5);
        undoStack->undo();
        check();
        startIs(0, duration, 2 * duration, 2 * duration + 5);
    }

    SECTION("Pasting")
    {
        timeline->setMagnetic(true, true);
        const QString copied = TimelineFunctions::copyClips(timeline, {second});
        REQUIRE_FALSE(copied.isEmpty());
        const int count = timeline->getClipsCount();
        REQUIRE(TimelineFunctions::pasteClips(timeline, copied, main, duration + 2));
        REQUIRE(timeline->getClipsCount() == count + 2);
        check();
        startIs(0, 2 * duration, 3 * duration, 3 * duration + 5);
        undoStack->undo();
        check();
        REQUIRE(timeline->getClipsCount() == count);
        startIs(0, duration, 2 * duration, 2 * duration + 5);
        undoStack->redo();
        check();
        REQUIRE(timeline->getClipsCount() == count + 2);
    }

    SECTION("A locked main track is left alone")
    {
        timeline->setMagnetic(true, true);
        timeline->setTrackLockedState(main, true);
        REQUIRE(timeline->magneticTrackId() == -1);
        timeline->setTrackLockedState(main, false);
        REQUIRE(timeline->magneticTrackId() == main);
        REQUIRE(timeline->requestItemDeletionAndCleanup(first));
        check();
    }

    SECTION("Many changes, undone and done again")
    {
        timeline->setMagnetic(true, true);
        using Place = std::tuple<int, int, int>;
        const auto state = [&]() {
            std::map<int, Place> places;
            for (int track : timeline->getTracksIds(true) + timeline->getTracksIds(false)) {
                for (int id : timeline->getItemsInRange(track, 0, -1, false)) {
                    places[id] = Place(track, position(id), timeline->getClipPlaytime(id));
                }
            }
            return places;
        };
        std::mt19937 generator(7);
        const auto random = [&](int from, int to) { return from + int(generator() % unsigned(to - from + 1)); };
        const int firstStep = undoStack->index();
        std::vector<std::map<int, Place>> states{state()};
        for (int i = 0; i < 120; ++i) {
            std::vector<int> ids;
            for (int id : timeline->getItemsInRange(main, 0, -1, false)) {
                ids.push_back(id);
            }
            std::sort(ids.begin(), ids.end());
            const int id = ids.empty() ? -1 : ids.at(size_t(random(0, int(ids.size()) - 1)));
            const int steps = undoStack->index();
            const int frame = random(0, timeline->duration() + 20);
            const int action = id == -1 ? 0 : random(0, 6);
            CAPTURE(i, action, id, frame);
            QList<int> added;
            switch (action) {
            case 0:
                timeline->requestClipsPlacement({binId}, main, -1, frame, added);
                break;
            case 1:
                if (ids.size() > 3) {
                    timeline->requestItemDeletionAndCleanup(id);
                }
                break;
            case 2:
                timeline->requestItemMoveAndCleanup(id, main, -1, frame, true);
                break;
            case 3:
                timeline->requestItemResize(id, random(5, duration), random(0, 1) == 1, true);
                break;
            case 4:
                timeline->requestClipsPlacement({titleId}, -1, timeline->getTracksCount(), frame, added);
                break;
            case 5:
                timeline->requestItemMoveAndCleanup(id, -1, timeline->getTracksCount(), frame, true);
                break;
            default:
                TimelineFunctions::requestClipCut(timeline, id, position(id) + timeline->getClipPlaytime(id) / 2);
                break;
            }
            check();
            // One action is one step
            REQUIRE(undoStack->index() <= steps + 1);
            if (undoStack->index() > steps) {
                states.push_back(state());
            } else {
                REQUIRE(state() == states.back());
            }
        }
        const int lastStep = undoStack->index();
        REQUIRE(lastStep - firstStep == int(states.size()) - 1);
        for (int step = lastStep - 1; step >= firstStep; --step) {
            undoStack->undo();
            CAPTURE(step);
            check();
            REQUIRE(state() == states.at(size_t(step - firstStep)));
        }
        for (int step = firstStep + 1; step <= lastStep; ++step) {
            undoStack->redo();
            CAPTURE(step);
            check();
            REQUIRE(state() == states.at(size_t(step - firstStep)));
        }
    }

    timeline->setMagnetic(false, false);
    pCore->projectManager()->closeCurrentDocument(false, false);
}

TEST_CASE("A dragged clip needs room in the classic mode", "[Magnetic]")
{
    auto binModel = pCore->projectItemModel();
    binModel->clean();
    std::shared_ptr<DocUndoStack> undoStack = std::make_shared<DocUndoStack>(nullptr);
    KdenliveDoc document(undoStack);
    pCore->projectManager()->testSetDocument(&document);
    QDateTime documentDate = QDateTime::currentDateTime();
    KdenliveTests::updateTimeline(false, QString(), QString(), documentDate, 0);
    auto timeline = document.getTimeline(document.uuid());
    pCore->projectManager()->testSetActiveTimeline(timeline);

    const QString binId = KdenliveTests::createProducer(pCore->getProjectProfile(), "red", binModel, 40, false);
    const int track = timeline->getTracksIds(false).constFirst();
    int first = -1;
    int second = -1;
    REQUIRE(timeline->requestClipInsertion(binId, track, 0, first));
    REQUIRE(timeline->requestClipInsertion(binId, track, 100, second));

    // A clip is not in its own way
    REQUIRE_FALSE(timeline->hasRoom(track, 90, 40));
    REQUIRE(timeline->hasRoom(track, 90, 40, 0, second));
    REQUIRE_FALSE(timeline->hasRoom(track, 30, 40, 0, second));
    // It can stop next to the other one if that is close enough
    REQUIRE_FALSE(timeline->hasRoom(track, 30, 40, 5, second));
    REQUIRE(timeline->hasRoom(track, 30, 40, 10, second));
    // Not if there is no room there
    REQUIRE_FALSE(timeline->hasRoom(track, 30, 70, 10, -1));
    REQUIRE(timeline->hasRoom(track, 30, 60, 10, -1));
    REQUIRE_FALSE(timeline->hasRoom(track, 5, 40, 10, second));

    pCore->projectManager()->closeCurrentDocument(false, false);
}
