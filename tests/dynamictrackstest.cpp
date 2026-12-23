/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "test_utils.hpp"
// test specific headers
#include "doc/kdenlivedoc.h"

using namespace fakeit;

TEST_CASE("Tracks are created and removed with the clips", "[DynamicTracks]")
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

    // Start with one video and one audio track
    while (timeline->getTracksIds(true).count() > 1) {
        REQUIRE(timeline->requestTrackDeletion(timeline->getTracksIds(true).constFirst()));
    }
    while (timeline->getTracksIds(false).count() > 1) {
        REQUIRE(timeline->requestTrackDeletion(timeline->getTracksIds(false).constFirst()));
    }
    const int videoTrack = timeline->getTracksIds(false).constFirst();
    const int audioTrack = timeline->getTracksIds(true).constFirst();
    REQUIRE(timeline->getTracksCount() == 2);

    const QString binId = KdenliveTests::createAVProducer(pCore->getProjectProfile(), binModel);
    const int duration = timeline->binClipsDuration(binId);
    REQUIRE(duration > 0);

    auto videoCount = [&]() { return timeline->getTracksIds(false).count(); };
    auto audioCount = [&]() { return timeline->getTracksIds(true).count(); };

    SECTION("The kind of the dropped clips")
    {
        REQUIRE(timeline->newTrackKind(binId) == 0);
        REQUIRE(timeline->newTrackKind(QStringLiteral("A") + binId) == 1);
        REQUIRE(timeline->newTrackKind(QStringLiteral("9999")) == -1);
    }

    SECTION("Dropping on an existing track adds no track")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId, binId}, videoTrack, -1, 0, clips));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(clips.count() == 2);
        REQUIRE(timeline->getTracksCount() == 2);
        REQUIRE(timeline->getClipTrackId(clips.at(1)) == videoTrack);
        REQUIRE(timeline->getClipPosition(clips.at(1)) == duration);
        // All clips are inserted by one action
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getClipsCount() == 0);
        undoStack->redo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getClipsCount() == 4);
        undoStack->undo();
    }

    SECTION("Dropping above the tracks adds a video track, and an audio track only if needed")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId}, videoTrack, -1, 0, clips));
        const int first = clips.constFirst();
        // The audio track is taken at this place
        REQUIRE(timeline->requestClipsPlacement({binId}, -1, timeline->getTracksCount(), 0, clips));
        const int second = clips.constFirst();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE(audioCount() == 2);
        REQUIRE(timeline->getTrackPosition(timeline->getClipTrackId(second)) == 3);
        // It is free here
        REQUIRE(timeline->requestClipsPlacement({binId}, -1, timeline->getTracksCount(), 10 * duration, clips));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 3);
        REQUIRE(audioCount() == 2);

        // Deleting the clips removes the tracks that were created for them
        REQUIRE(timeline->requestItemDeletionAndCleanup(second));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE(audioCount() == 1);
        REQUIRE(timeline->requestItemDeletionAndCleanup(clips.constFirst()));
        REQUIRE(videoCount() == 1);
        // The last track of each kind stays
        REQUIRE(timeline->requestItemDeletionAndCleanup(first));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 1);
        REQUIRE(audioCount() == 1);
        for (int i = 0; i < 6; ++i) {
            undoStack->undo();
            REQUIRE(timeline->checkConsistency());
        }
        REQUIRE(timeline->getTracksCount() == 2);
        for (int i = 0; i < 6; ++i) {
            undoStack->redo();
            REQUIRE(timeline->checkConsistency());
        }
        REQUIRE(timeline->getTracksCount() == 2);
    }

    SECTION("Moving a clip to a new track and back")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId, binId}, videoTrack, -1, 0, clips));
        const int moved = clips.at(1);
        const int partner = timeline->getClipSplitPartner(moved);
        REQUIRE(timeline->canMoveToNewTrack(moved, true));
        REQUIRE(timeline->requestItemMoveAndCleanup(moved, -1, timeline->getTracksCount(), 5, true));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE(timeline->getClipPosition(moved) == 5);
        // The audio follows, on a new track because the first one is taken at this place
        REQUIRE(timeline->getClipPosition(partner) == 5);
        REQUIRE(audioCount() == 2);
        REQUIRE(timeline->getClipTrackId(partner) != audioTrack);
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getTracksCount() == 2);
        REQUIRE(timeline->getClipPosition(partner) == duration);
        REQUIRE(timeline->getClipTrackId(partner) == audioTrack);
        undoStack->redo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getTracksCount() == 4);
        // On the first track the video has room after the other clip, so its second track goes away
        const int newTrack = timeline->getClipTrackId(moved);
        REQUIRE_FALSE(timeline->canMoveIfMirrorsMakeRoom(moved, videoTrack, 5, true));
        REQUIRE(timeline->canMoveIfMirrorsMakeRoom(moved, newTrack, 10, true));
        REQUIRE(timeline->requestItemMoveAndCleanup(moved, videoTrack, -1, duration, true));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 1);
    }

    SECTION("Moving without a change of position keeps the audio on its track")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId, binId}, videoTrack, -1, 0, clips));
        const int moved = clips.at(1);
        REQUIRE(timeline->requestItemMoveAndCleanup(moved, -1, timeline->getTracksCount(), duration, true));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE(audioCount() == 1);
        REQUIRE(timeline->getClipPosition(moved) == duration);
        const int newTrack = timeline->getClipTrackId(moved);
        REQUIRE(newTrack != videoTrack);
        // Back on the first track, the other one vanishes
        REQUIRE(timeline->requestItemMoveAndCleanup(moved, videoTrack, -1, 3 * duration, true));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 1);
        REQUIRE(timeline->getClipTrackId(moved) == videoTrack);
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE(timeline->getClipTrackId(moved) == newTrack);
        undoStack->undo();
        REQUIRE(videoCount() == 1);
        REQUIRE(timeline->getClipPosition(moved) == duration);
        undoStack->redo();
        undoStack->redo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 1);
        REQUIRE(timeline->getClipPosition(moved) == 3 * duration);
    }

    SECTION("A track with a name is kept")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId}, videoTrack, -1, 0, clips));
        REQUIRE(timeline->requestClipsPlacement({binId}, -1, timeline->getTracksCount(), 2 * duration, clips));
        const int clip = clips.constFirst();
        const int track = timeline->getClipTrackId(clip);
        timeline->setTrackProperty(track, QStringLiteral("kdenlive:track_name"), QStringLiteral("Titles"));
        REQUIRE(timeline->requestItemDeletionAndCleanup(clip));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(videoCount() == 2);
        REQUIRE_FALSE(timeline->isTrackUntouched(track));
        timeline->setTrackProperty(track, QStringLiteral("kdenlive:track_name"), QString());
        REQUIRE(timeline->isTrackUntouched(track));
    }

    SECTION("Room on a track")
    {
        QList<int> clips;
        REQUIRE(timeline->requestClipsPlacement({binId}, videoTrack, -1, 0, clips));
        REQUIRE_FALSE(timeline->hasRoom(videoTrack, 0, duration));
        REQUIRE_FALSE(timeline->hasRoom(audioTrack, duration - 1, duration));
        REQUIRE(timeline->hasRoom(videoTrack, duration, duration));
        REQUIRE_FALSE(timeline->hasRoom(9999, duration, duration));
    }
    pCore->projectManager()->closeCurrentDocument(false, false);
}
