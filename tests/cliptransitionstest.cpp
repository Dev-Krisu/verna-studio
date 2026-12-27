/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "test_utils.hpp"
// test specific headers
#include "doc/kdenlivedoc.h"
#include "timeline2/model/cliptransitions.hpp"
#include "transitions/transitionsrepository.hpp"

#include <QScopeGuard>

using namespace fakeit;

TEST_CASE("Transitions between clips", "[ClipTransitions]")
{
    auto binModel = pCore->projectItemModel();
    binModel->clean();
    std::shared_ptr<DocUndoStack> undoStack = std::make_shared<DocUndoStack>(nullptr);
    KdenliveDoc document(undoStack);
    pCore->projectManager()->testSetDocument(&document);
    // Release registered clips before the next section cleans the bin. The
    // project manager otherwise retains a pointer to the previous document.
    auto cleanup = qScopeGuard([&]() {
        pCore->projectManager()->closeCurrentDocument(false, false);
        binModel->clean();
    });
    QDateTime documentDate = QDateTime::currentDateTime();
    KdenliveTests::updateTimeline(false, QString(), QString(), documentDate, 0);
    auto timeline = document.getTimeline(document.uuid());
    pCore->projectManager()->testSetActiveTimeline(timeline);
    timeline->setMirrorTracksFollow(false);
    ClipTransitions transitions(*timeline);

    while (timeline->getTracksIds(false).count() > 1) {
        REQUIRE(timeline->requestTrackDeletion(timeline->getTracksIds(false).constFirst()));
    }
    const int main = timeline->getTracksIds(false).constFirst();
    const int sound = timeline->getTracksIds(true).constFirst();
    const auto track = KdenliveTests::getTrackById_const(timeline, main);
    const auto soundTrack = KdenliveTests::getTrackById_const(timeline, sound);

    const QString binId = KdenliveTests::createAVProducer(pCore->getProjectProfile(), binModel);
    const int duration = timeline->binClipsDuration(binId);
    REQUIRE(duration > 20);
    const int length = std::min(pCore->getDurationFromString(KdenliveSettings::mix_duration()), duration / 2);

    // Complete clips, without any spare frames
    timeline->setMagnetic(true, true);
    QList<int> clips;
    REQUIRE(timeline->requestClipsPlacement({binId, binId, binId}, main, -1, 0, clips));
    REQUIRE(clips.count() == 3);
    const int first = clips.at(0);
    const int second = clips.at(1);
    const int third = clips.at(2);
    const QString dissolve = QStringLiteral("dissolve");
    const int steps = undoStack->count();

    SECTION("Finding the place")
    {
        REQUIRE(transitions.closestJoin(main, 0) == second);
        REQUIRE(transitions.closestJoin(main, duration + 3) == second);
        REQUIRE(transitions.closestJoin(main, 10 * duration) == third);
        REQUIRE(transitions.closestJoin(sound, 0) == -1);
        REQUIRE(transitions.wantedJoins({}, sound, 0) == std::vector<int>{second});
        REQUIRE(transitions.wantedJoins({first}, sound, 10 * duration) == std::vector<int>{second});
        REQUIRE(transitions.wantedJoins({second}, sound, duration + 2) == std::vector<int>{second});
        REQUIRE(transitions.wantedJoins({second}, sound, 2 * duration - 2) == std::vector<int>{third});
        REQUIRE(transitions.wantedJoins({first, second, third}, sound, 0) == std::vector<int>{second, third});
        REQUIRE(transitions.wantedJoins({first, third}, sound, 0).empty());
        REQUIRE_FALSE(transitions.add({first}, dissolve));
        REQUIRE(undoStack->count() == steps);
    }

    SECTION("Complete clips are shortened")
    {
        const auto isShortened = [&]() {
            REQUIRE(timeline->checkConsistency());
            REQUIRE(track->mixCount() == 1);
            REQUIRE(track->getMixInfo(second).first.firstClipId == first);
            REQUIRE(timeline->getMixDuration(second) == length);
            REQUIRE(soundTrack->mixCount() == 1);
            // One clip loses its last frames, the other one its first frames
            REQUIRE(timeline->getItemLogicalPosition(second) == duration - length / 2);
            REQUIRE(timeline->getItemLogicalPosition(third) == 2 * duration - length);
        };
        REQUIRE(transitions.add({second}, dissolve));
        REQUIRE(undoStack->count() == steps + 1);
        isShortened();
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(track->mixCount() == 0);
        REQUIRE(timeline->getClipPosition(second) == duration);
        REQUIRE(timeline->getClipPosition(third) == 2 * duration);
        REQUIRE(timeline->getClipPlaytime(first) == duration);
        undoStack->redo();
        isShortened();

        // Another transition at the same place only replaces the first one
        REQUIRE(transitions.add({second}, QStringLiteral("slide")));
        REQUIRE(undoStack->count() == steps + 2);
        isShortened();
        REQUIRE(track->getMixParams(second).first == QLatin1String("slide"));
        undoStack->undo();
        isShortened();
        REQUIRE(track->getMixParams(second).first == dissolve);
        undoStack->undo();
        REQUIRE(track->mixCount() == 0);
        REQUIRE(timeline->checkConsistency());
    }

    SECTION("Clips with spare frames keep their length")
    {
        const int cut = length;
        REQUIRE(timeline->requestItemResize(first, duration - cut, true) == duration - cut);
        REQUIRE(timeline->requestItemResize(second, duration - cut, false) == duration - cut);
        REQUIRE(timeline->getClipPosition(second) == duration - cut);
        REQUIRE(transitions.add({second}, dissolve));
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getItemLogicalPosition(second) == duration - cut);
        REQUIRE(timeline->getItemLogicalPosition(third) == 2 * (duration - cut));
        REQUIRE(timeline->getMixDuration(second) == length);
        const int audio = timeline->getClipSplitPartner(second);
        REQUIRE(timeline->getMixDuration(audio) == length);
        undoStack->undo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(track->mixCount() == 0);
        REQUIRE(soundTrack->mixCount() == 0);
        REQUIRE(timeline->getClipPosition(second) == duration - cut);
        undoStack->redo();
        REQUIRE(timeline->checkConsistency());
        REQUIRE(timeline->getMixDuration(second) == length);
        REQUIRE(timeline->getMixDuration(audio) == length);
    }

    SECTION("Several transitions in one step")
    {
        REQUIRE(transitions.add({second, third}, dissolve));
        REQUIRE(undoStack->count() == steps + 1);
        REQUIRE(track->mixCount() == 2);
        const int cut = timeline->getItemLogicalPosition(third);
        REQUIRE(timeline->getClipByPosition(main, cut - 1) == second);
        REQUIRE(timeline->getClipByPosition(main, cut) == third);
        REQUIRE(timeline->checkConsistency());
        undoStack->undo();
        REQUIRE(track->mixCount() == 0);
        REQUIRE(timeline->getClipPosition(third) == 2 * duration);
        REQUIRE(timeline->checkConsistency());
        undoStack->redo();
        REQUIRE(track->mixCount() == 2);
        REQUIRE(timeline->checkConsistency());
    }

    SECTION("Without the magnetic mode nothing is shortened")
    {
        timeline->setMagnetic(false, true);
        const int count = undoStack->count();
        REQUIRE_FALSE(transitions.add({second}, dissolve));
        REQUIRE(undoStack->count() == count);
        REQUIRE(timeline->checkConsistency());
    }

    SECTION("The transitions of the gallery exist")
    {
        for (const char *name : {"wiperight", "wipedown", "diagonal", "curtain", "gates", "slideleft", "zoom", "spin", "closer", "circle", "box", "clock"}) {
            CAPTURE(name);
            const QString id = QStringLiteral("verna.") + QLatin1String(name);
            REQUIRE(TransitionsRepository::get()->exists(id));
        }
        const auto parameter = [&](const QString &name) {
            const auto params = track->getMixParams(second).second;
            for (const auto &param : params) {
                if (param.first == name) {
                    return param.second.toString();
                }
            }
            return QString();
        };
        REQUIRE_FALSE(transitions.add({second}, QStringLiteral("missing.transition")));
        REQUIRE(undoStack->count() == steps);
        REQUIRE(transitions.add({second}, QStringLiteral("verna.circle")));
        REQUIRE(track->getMixParams(second).first == QLatin1String("verna.circle"));
        REQUIRE(parameter(QStringLiteral("resource")) == QLatin1String("%luma16.pgm"));
        const int audio = timeline->getClipSplitPartner(second);
        REQUIRE(audio >= 0);
        REQUIRE(soundTrack->getMixInfo(audio).first.secondClipId == audio);
        REQUIRE_FALSE(transitions.add({audio}, QStringLiteral("verna.spin")));
        REQUIRE(transitions.add({second}, QStringLiteral("verna.spin")));
        REQUIRE(track->getMixParams(second).first == QLatin1String("verna.spin"));
        REQUIRE(parameter(QStringLiteral("fix_rotate_x")) == QLatin1String("0=-360;-1=0"));
        REQUIRE(soundTrack->getMixParams(audio).first == QLatin1String("mix"));
        undoStack->undo();
        REQUIRE(parameter(QStringLiteral("resource")) == QLatin1String("%luma16.pgm"));
        REQUIRE(timeline->checkConsistency());
    }
}
