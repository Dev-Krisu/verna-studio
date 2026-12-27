/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"
#include "test_utils.hpp"

#include "assets/clipselection.h"
#include "assets/equalizergraph.h"
#include "assets/titlepanel.h"
#include "assets/keyframes/model/keyframemodellist.hpp"
#include "doc/kdenlivedoc.h"
#include "effects/effectstack/model/effectitemmodel.hpp"
#include "kdenlivesettings.h"
#include "timeline2/model/clipadjustments.hpp"

#include "titler/textstyles.h"

#include <QPlainTextEdit>
#include <map>

using Setting = ClipAdjustments::Setting;
using Section = ClipAdjustments::Section;

TEST_CASE("Basic settings of clips", "[ClipAdjustments]")
{
    auto binModel = pCore->projectItemModel();
    std::shared_ptr<DocUndoStack> undoStack = std::make_shared<DocUndoStack>(nullptr);
    KdenliveDoc document(undoStack);
    pCore->projectManager()->testSetDocument(&document);
    KdenliveTests::updateTimeline(false, QString(), QString(), QDateTime::currentDateTime(), 0);
    auto timeline = document.getTimeline(document.uuid());
    pCore->projectManager()->testSetActiveTimeline(timeline);

    int lowerTrack = -1;
    int upperTrack = -1;
    int audioTrack = -1;
    REQUIRE(timeline->requestTrackInsertion(-1, lowerTrack));
    REQUIRE(timeline->requestTrackInsertion(-1, upperTrack));
    REQUIRE(timeline->requestTrackInsertion(0, audioTrack, QString(), true));
    const QString colorId = KdenliveTests::createProducer(pCore->getProjectProfile(), "red", binModel, 20);
    const QString soundId = KdenliveTests::createProducerWithSound(pCore->getProjectProfile(), binModel, 20);
    int lower = -1;
    int upper = -1;
    int sound = -1;
    // The lower clip has sound, which goes to the audio track
    REQUIRE(timeline->requestClipInsertion(soundId, lowerTrack, 100, lower, true, true, false));
    REQUIRE(timeline->requestClipInsertion(colorId, upperTrack, 100, upper));
    sound = timeline->getClipSplitPartner(lower);
    REQUIRE(sound != -1);
    REQUIRE(timeline->getClipTrackId(sound) == audioTrack);

    const QSize frame = pCore->getCurrentFrameSize();
    const auto stack = timeline->getClipEffectStackModel(upper);
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };

    const auto at = [timeline](int clip, int playhead) { return ClipAdjustments(timeline, clip, playhead); };
    const auto isEnabled = [](const std::shared_ptr<EffectItemModel> &effect) { return effect && effect->filter().get_int("disable") == 0; };

    SECTION("Untouched clips have default values and no effects")
    {
        const auto clip = at(upper, 100);
        CHECK(clip.has(Section::Picture));
        CHECK_FALSE(clip.has(Section::Sound));
        CHECK_FALSE(clip.canChangeSpeed());
        CHECK(clip.rect() == QRectF(QPointF(0, 0), frame));
        CHECK(clip.value(Setting::PositionX) == 0);
        CHECK(clip.value(Setting::Scale) == 100);
        CHECK(clip.value(Setting::Opacity) == 100);
        CHECK(clip.value(Setting::CropLeft) == 0);
        CHECK(clip.value(Setting::Speed) == 100);
        CHECK_FALSE(clip.isAnimated(Section::Picture));
        CHECK_FALSE(clip.isOnKeyframe(Section::Picture));
        CHECK(stack->rowCount() == 0);
        CHECK(at(sound, 100).has(Section::Sound));
        CHECK(at(sound, 100).value(Setting::Volume) == 0);
    }

    SECTION("Picture settings change independently of each other")
    {
        auto clip = at(upper, 105);
        REQUIRE(clip.setValue(Setting::Scale, 50, undo, redo));
        REQUIRE(clip.setValue(Setting::PositionX, 40, undo, redo));
        REQUIRE(clip.setValue(Setting::PositionY, -30, undo, redo));
        REQUIRE(clip.setValue(Setting::Rotation, 45, undo, redo));
        REQUIRE(clip.setValue(Setting::Opacity, 25, undo, redo));
        const auto check = [&]() {
            // The value is the same for the whole clip
            for (int playhead : {100, 119}) {
                CHECK(at(upper, playhead).value(Setting::Scale) == Approx(50).margin(0.2));
                CHECK(at(upper, playhead).value(Setting::PositionX) == 40);
                CHECK(at(upper, playhead).value(Setting::PositionY) == -30);
                CHECK(at(upper, playhead).value(Setting::Rotation) == 45);
                CHECK(at(upper, playhead).value(Setting::Opacity) == 25);
            }
            CHECK_FALSE(at(upper, 105).isAnimated(Section::Picture));
            CHECK(isEnabled(stack->getBuiltInEffect("qtblend")));
        };
        check();
        CHECK(at(lower, 105).value(Setting::Scale) == 100);

        REQUIRE(undo());
        CHECK(stack->rowCount() == 0);
        CHECK(at(upper, 105).rect() == QRectF(QPointF(0, 0), frame));
        REQUIRE(redo());
        check();
    }

    SECTION("The transform is disabled while it doesn't change anything")
    {
        auto clip = at(upper, 100);
        REQUIRE(clip.setValue(Setting::Rotation, 10, undo, redo));
        CHECK(isEnabled(stack->getBuiltInEffect("qtblend")));
        Fun undoReturn = []() { return true; };
        Fun redoReturn = []() { return true; };
        REQUIRE(clip.setValue(Setting::Rotation, 0, undoReturn, redoReturn));
        CHECK_FALSE(isEnabled(stack->getBuiltInEffect("qtblend")));
        REQUIRE(undoReturn());
        CHECK(isEnabled(stack->getBuiltInEffect("qtblend")));
        REQUIRE(redoReturn());
        CHECK_FALSE(isEnabled(stack->getBuiltInEffect("qtblend")));
    }

    SECTION("Crop and flip")
    {
        auto clip = at(upper, 100);
        REQUIRE(clip.setValue(Setting::Opacity, 100, undo, redo));
        REQUIRE(clip.setValue(Setting::CropLeft, 20, undo, redo));
        REQUIRE(clip.setValue(Setting::CropTop, 12.5, undo, redo));
        CHECK(clip.value(Setting::CropLeft) == 20);
        CHECK(clip.value(Setting::CropTop) == 12.5);
        CHECK(clip.value(Setting::CropRight) == 0);
        CHECK(clip.value(Setting::CropBottom) == 0);
        // Crop needs the transform
        CHECK(isEnabled(stack->getBuiltInEffect("qtcrop")));
        CHECK(isEnabled(stack->getBuiltInEffect("qtblend")));

        // There is always something left
        REQUIRE(clip.setValue(Setting::CropRight, 90, undo, redo));
        CHECK(clip.value(Setting::CropRight) == 79);
        REQUIRE(clip.setValue(Setting::CropRight, 0, undo, redo));

        // The hidden edge moves with the picture
        REQUIRE(clip.setFlipped(Qt::Horizontal, true, undo, redo));
        CHECK(clip.isFlipped(Qt::Horizontal));
        CHECK_FALSE(clip.isFlipped(Qt::Vertical));
        CHECK(clip.value(Setting::CropLeft) == 0);
        CHECK(clip.value(Setting::CropRight) == 20);
        CHECK(clip.value(Setting::CropTop) == 12.5);

        const auto id = [&](int row) { return std::static_pointer_cast<EffectItemModel>(stack->getEffectStackRow(row))->getAssetId(); };
        REQUIRE(stack->rowCount() == 3);
        CHECK(id(0) == QLatin1String("avfilter.hflip"));
        CHECK(id(1) == QLatin1String("qtcrop"));
        CHECK(id(2) == QLatin1String("qtblend"));
        REQUIRE(stack->checkConsistency());

        Fun undoReset = []() { return true; };
        Fun redoReset = []() { return true; };
        REQUIRE(clip.reset(Section::Picture, undoReset, redoReset));
        CHECK_FALSE(clip.isChanged(Section::Picture));
        CHECK(stack->rowCount() == 0);
        REQUIRE(undoReset());
        CHECK(clip.isChanged(Section::Picture));
        CHECK(clip.isFlipped(Qt::Horizontal));

        REQUIRE(clip.setFlipped(Qt::Horizontal, false, undo, redo));
        CHECK(clip.value(Setting::CropLeft) == 20);
        REQUIRE(clip.setValue(Setting::CropLeft, 0, undo, redo));
        REQUIRE(clip.setValue(Setting::CropTop, 0, undo, redo));
        CHECK_FALSE(isEnabled(stack->getBuiltInEffect("qtblend")));

        REQUIRE(undo());
        CHECK(stack->rowCount() == 0);
        CHECK(stack->checkConsistency());
        REQUIRE(redo());
        CHECK(stack->rowCount() == 2);
        CHECK(clip.value(Setting::CropLeft) == 0);
    }

    SECTION("A cut keeps the settings on both sides")
    {
        auto clip = at(upper, 100);
        REQUIRE(clip.setValue(Setting::Scale, 50, undo, redo));
        REQUIRE(clip.setValue(Setting::CropLeft, 20, undo, redo));
        REQUIRE(TimelineFunctions::requestClipCut(timeline, upper, 110));
        const int right = timeline->getClipByPosition(upperTrack, 112);
        REQUIRE(right != upper);
        for (int part : {upper, right}) {
            CHECK(at(part, 110).value(Setting::Scale) == Approx(50).margin(0.2));
            CHECK(at(part, 110).value(Setting::CropLeft) == 20);
            CHECK(isEnabled(timeline->getClipEffectStackModel(part)->getBuiltInEffect("qtblend")));
        }
    }

    SECTION("Pasted effects replace the settings")
    {
        REQUIRE(at(upper, 100).setValue(Setting::CropLeft, 20, undo, redo));
        REQUIRE(at(lower, 100).setValue(Setting::Scale, 50, undo, redo));
        QDomDocument xml;
        const auto lowerStack = timeline->getClipEffectStackModel(lower);
        REQUIRE(lowerStack->fromXml(stack->toXml(xml), undo, redo));
        CHECK(lowerStack->rowCount() == 2);
        CHECK(at(lower, 100).value(Setting::Scale) == 100);
        CHECK(at(lower, 100).value(Setting::CropLeft) == 20);
        // Crop needs the transform, although it doesn't change anything itself
        CHECK(isEnabled(lowerStack->getBuiltInEffect("qtblend")));
    }

    SECTION("Keyframes")
    {
        REQUIRE(at(upper, 105).toggleKeyframe(Section::Picture, undo, redo));
        CHECK(at(upper, 105).isAnimated(Section::Picture));
        CHECK(at(upper, 105).isOnKeyframe(Section::Picture));
        CHECK_FALSE(at(upper, 106).isOnKeyframe(Section::Picture));

        // A change elsewhere adds a keyframe
        REQUIRE(at(upper, 115).setValue(Setting::PositionX, 100, undo, redo));
        CHECK(at(upper, 115).isOnKeyframe(Section::Picture));
        CHECK(at(upper, 105).value(Setting::PositionX) == 0);
        CHECK(at(upper, 110).value(Setting::PositionX) == Approx(50).margin(1));
        CHECK(at(upper, 119).value(Setting::PositionX) == 100);
        CHECK(at(upper, 110).neighbourKeyframe(Section::Picture, true) == 115);
        CHECK(at(upper, 110).neighbourKeyframe(Section::Picture, false) == 105);
        CHECK_FALSE(at(upper, 115).neighbourKeyframe(Section::Picture, true).has_value());

        // Outside of the clip, the closest keyframe is changed
        REQUIRE(at(upper, 300).setValue(Setting::PositionX, 60, undo, redo));
        CHECK(at(upper, 115).value(Setting::PositionX) == 60);
        CHECK_FALSE(at(upper, 300).canToggleKeyframe(Section::Picture));

        // The first keyframe stays as long as there are others
        CHECK_FALSE(at(upper, 100).canToggleKeyframe(Section::Picture));
        CHECK_FALSE(at(upper, 100).toggleKeyframe(Section::Picture, undo, redo));
        REQUIRE(at(upper, 115).toggleKeyframe(Section::Picture, undo, redo));
        REQUIRE(at(upper, 105).toggleKeyframe(Section::Picture, undo, redo));
        CHECK(at(upper, 119).value(Setting::PositionX) == 0);

        REQUIRE(undo());
        CHECK(stack->rowCount() == 0);
    }

    SECTION("An animation can start at the first frame")
    {
        CHECK_FALSE(at(sound, 100).isOnKeyframe(Section::Sound));
        REQUIRE(at(sound, 100).toggleKeyframe(Section::Sound, undo, redo));
        CHECK(at(sound, 100).isOnKeyframe(Section::Sound));
        REQUIRE(at(sound, 110).setValue(Setting::Volume, -10, undo, redo));
        CHECK(at(sound, 100).value(Setting::Volume) == 0);
        CHECK(at(sound, 110).value(Setting::Volume) == Approx(-10));

        REQUIRE(at(sound, 110).toggleKeyframe(Section::Sound, undo, redo));
        REQUIRE(at(sound, 100).toggleKeyframe(Section::Sound, undo, redo));
        CHECK_FALSE(at(sound, 100).isAnimated(Section::Sound));
        REQUIRE(at(sound, 110).setValue(Setting::Volume, -20, undo, redo));
        CHECK(at(sound, 100).value(Setting::Volume) == Approx(-20));

        CHECK(at(sound, 100).isChanged(Section::Sound));
        REQUIRE(at(sound, 100).reset(Section::Sound, undo, redo));
        CHECK_FALSE(at(sound, 100).isChanged(Section::Sound));
        CHECK(at(sound, 100).value(Setting::Volume) == 0);

        // There is no picture to change
        CHECK_FALSE(at(sound, 100).setValue(Setting::Scale, 50, undo, redo));
        CHECK_FALSE(at(upper, 100).setValue(Setting::Volume, 5, undo, redo));
    }

    SECTION("Speed")
    {
        auto clip = at(sound, 100);
        REQUIRE(clip.canChangeSpeed());
        REQUIRE(clip.setValue(Setting::Speed, 200, undo, redo));
        CHECK(clip.value(Setting::Speed) == Approx(200));
        CHECK(timeline->getClipPlaytime(sound) == 10);
        REQUIRE(undo());
        CHECK(clip.value(Setting::Speed) == Approx(100));
        CHECK(timeline->getClipPlaytime(sound) == 20);
    }

    SECTION("Clip at a point of the picture")
    {
        const QPointF center = QRectF(QPointF(0, 0), frame).center();
        const QPointF corner(5, 5);
        CHECK(ClipAdjustments::clipAt(timeline, 100, center) == upper);
        CHECK(ClipAdjustments::clipAt(timeline, 100, QPointF(-5, 5)) == -1);
        CHECK(ClipAdjustments::clipAt(timeline, 50, center) == -1);
        CHECK(ClipAdjustments::clipsAt(timeline, 100) == QList<int>{upper, lower});
        CHECK(ClipAdjustments::clipsAt(timeline, 50).isEmpty());

        // A smaller picture on top leaves the one below reachable
        REQUIRE(at(upper, 100).setValue(Setting::Scale, 50, undo, redo));
        CHECK(ClipAdjustments::clipAt(timeline, 100, center) == upper);
        CHECK(ClipAdjustments::clipAt(timeline, 100, corner) == lower);
        REQUIRE(at(lower, 100).setValue(Setting::CropLeft, 10, undo, redo));
        CHECK(ClipAdjustments::clipAt(timeline, 100, corner) == -1);
    }

    SECTION("A change applies to all selected clips and is one undo step")
    {
        ClipSelection selection;
        CHECK(selection.setClips(timeline, {lower, upper, sound}));
        CHECK_FALSE(selection.setClips(timeline, {lower, upper, sound}));
        selection.setMainClip(upper);
        CHECK(selection.clips(Section::Picture) == QList<int>{upper, lower});
        CHECK(selection.shownClip(Section::Picture) == upper);
        CHECK(selection.shownClip(Section::Sound) == sound);

        const auto checkOpacity = [&](double opacity) {
            CHECK(at(lower, 100).value(Setting::Opacity) == Approx(opacity));
            CHECK(at(upper, 100).value(Setting::Opacity) == Approx(opacity));
        };
        const int step = undoStack->index();
        selection.setValue(Setting::Opacity, 80, 0, false);
        checkOpacity(80);
        selection.setValue(Setting::Opacity, 60, 0, false);
        CHECK(selection.isChanging());
        CHECK(undoStack->index() == step);
        selection.setValue(Setting::Opacity, 40.2, 0);
        checkOpacity(40);
        CHECK_FALSE(selection.isChanging());
        CHECK(undoStack->index() == step + 1);
        undoStack->undo();
        checkOpacity(100);
        CHECK(stack->rowCount() == 0);
        undoStack->redo();
        checkOpacity(40);

        // The clips already have that value
        selection.setValue(Setting::Opacity, 40, 0);
        CHECK(undoStack->index() == step + 1);

        const QRectF rect(10, 20, 640, 360);
        selection.setRect(rect);
        selection.finishChange();
        CHECK(at(lower, 100).rect() == rect);
        CHECK(at(upper, 100).rect() == rect);
        CHECK(isEnabled(stack->getBuiltInEffect("qtblend")));
        CHECK(undoStack->index() == step + 2);

        selection.reset(Section::Picture);
        CHECK(undoStack->index() == step + 3);
        CHECK_FALSE(at(upper, 100).isChanged(Section::Picture));
        selection.reset(Section::Picture);
        CHECK(undoStack->index() == step + 3);
        undoStack->undo();
        CHECK(at(upper, 100).rect() == rect);
    }

    SECTION("Typing survives synchronous panel refresh and undo")
    {
        const auto title = TextStyles::create(QStringLiteral("simple"), QStringLiteral("Your text"), frame);
        REQUIRE(title);
        const auto id = KdenliveTests::createTextProducer(pCore->getProjectProfile(), binModel, title->toXml(), QStringLiteral("Custom name"), 20);
        int textClip = -1;
        REQUIRE(timeline->requestClipInsertion(id, upperTrack, 140, textClip));
        ClipSelection selection;
        selection.setClips(timeline, {textClip});
        QWidget parent;
        TitlePanel panel(&selection, &parent);
        QObject::connect(&selection, &ClipSelection::changed, &panel, &TitlePanel::refresh);
        QObject::connect(undoStack.get(), &QUndoStack::indexChanged, &selection, &ClipSelection::changed);
        panel.editText();
        auto *editor = panel.findChild<QPlainTextEdit *>();
        REQUIRE(editor);
        REQUIRE(editor->textCursor().hasSelection());
        // The next keystroke will push a previous command, like a playhead
        // change used to do. Its indexChanged arrives inside textChanged.
        selection.setValue(Setting::Opacity, 80, 0, false);
        const int step = undoStack->index();
        QString expected;
        for (const auto letter : QStringLiteral("hey")) {
            expected.append(letter);
            editor->insertPlainText(QString(letter));
            panel.refresh();
            REQUIRE(editor->toPlainText() == expected);
            REQUIRE(editor->textCursor().position() == expected.size());
        }
        selection.finishChange();
        REQUIRE(undoStack->index() == step + 2);
        REQUIRE(selection.settings(textClip).title()->text == QStringLiteral("hey"));
        undoStack->undo();
        REQUIRE(editor->toPlainText() == title->text);
        undoStack->redo();
        REQUIRE(editor->toPlainText() == QStringLiteral("hey"));
        QTextCursor cursor = editor->textCursor();
        cursor.setPosition(2);
        cursor.setPosition(1, QTextCursor::KeepAnchor);
        editor->setTextCursor(cursor);
        panel.refresh();
        REQUIRE(editor->textCursor().selectedText() == QStringLiteral("e"));
        editor->insertPlainText(QStringLiteral("ę & "));
        selection.finishChange();
        REQUIRE(editor->toPlainText() == QStringLiteral("hę & y"));
    }

    SECTION("The final curve position survives undo and redo")
    {
        ClipSelection selection;
        selection.setClips(timeline, {upper});
        const int step = undoStack->index();
        const auto red = ClipAdjustments::Channel::Red;
        const QString finalPoints = QStringLiteral("0/0;0.4/0.8;1/1;");
        selection.setCurve(red, QStringLiteral("0/0;0.4/0.6;1/1;"), false);
        selection.setCurve(red, QStringLiteral("0/0;0.4/0.7;1/1;"), false);
        selection.setCurve(red, finalPoints, true);
        REQUIRE(undoStack->index() == step + 1);
        REQUIRE(selection.settings(upper).curve(red) == finalPoints);
        undoStack->undo();
        REQUIRE(selection.settings(upper).curve(red).isEmpty());
        undoStack->redo();
        REQUIRE(selection.settings(upper).curve(red) == finalPoints);
    }

    SECTION("Colors")
    {
        using Tone = ClipAdjustments::Tone;
        using Channel = ClipAdjustments::Channel;
        const std::map<Setting, double> values{{Setting::Exposure, 50}, {Setting::Contrast, -40},  {Setting::Temperature, 30},
                                               {Setting::Tint, -20},    {Setting::Saturation, 60}, {Setting::Vibrance, -50}};
        const ClipAdjustments::Rgb midtones{1.2, 1, 0.9};
        const QString points = QStringLiteral("0/0;0.5/0.7;1/1;");
        CHECK_FALSE(at(upper, 100).hasColors());
        CHECK_FALSE(at(sound, 100).has(Section::Colors));

        auto clip = at(upper, 100);
        for (const auto &[setting, value] : values) {
            CHECK(clip.value(setting) == 0);
            REQUIRE(clip.setValue(setting, value, undo, redo));
        }
        CHECK(clip.isChanged(Section::Colors));
        CHECK_FALSE(clip.isChanged(Section::Wheels));
        CHECK_FALSE(clip.isChanged(Section::Curves));
        REQUIRE(clip.setTone(Tone::Midtones, midtones, undo, redo));
        REQUIRE(clip.setCurve(Channel::Red, points, undo, redo));
        const auto check = [&]() {
            for (const auto &[setting, value] : values) {
                CHECK(at(upper, 110).value(setting) == Approx(value).margin(0.5));
            }
            for (size_t channel = 0; channel < midtones.size(); channel++) {
                CHECK(at(upper, 110).tone(Tone::Midtones)[channel] == Approx(midtones[channel]).margin(0.001));
                CHECK(at(upper, 110).tone(Tone::Shadows)[channel] == Approx(0).margin(0.001));
            }
            CHECK(at(upper, 110).curve(Channel::Red) == points);
            CHECK(at(upper, 110).curve(Channel::Blue).isEmpty());
            CHECK(at(upper, 110).hasColors());
        };
        check();
        REQUIRE(undo());
        CHECK(stack->rowCount() == 0);
        CHECK_FALSE(at(upper, 100).hasColors());
        REQUIRE(redo());
        check();
    }

    SECTION("Compare the picture without colors")
    {
        ClipSelection selection;
        selection.setClips(timeline, {upper});
        selection.setValue(Setting::Exposure, 50, 0);
        const auto exposure = stack->getBuiltInEffect("avfilter.exposure");
        REQUIRE(isEnabled(exposure));

        selection.setColorsHidden(true);
        CHECK(selection.areColorsHidden());
        CHECK_FALSE(isEnabled(exposure));
        CHECK(at(upper, 100).value(Setting::Exposure) == Approx(50).margin(0.5));
        CHECK(at(upper, 100).hasColors());
        {
            // The project is saved with its colors
            const ClipSelection::CompleteProject complete;
            CHECK(isEnabled(exposure));
        }
        CHECK_FALSE(isEnabled(exposure));

        // A change is always visible
        selection.setValue(Setting::Saturation, 20, 0);
        CHECK_FALSE(selection.areColorsHidden());
        CHECK(isEnabled(exposure));

        selection.resetColors();
        CHECK_FALSE(at(upper, 100).hasColors());
        CHECK(stack->rowCount() == 0);
    }

    SECTION("Sound tools")
    {
        CHECK(at(sound, 100).has(Section::SoundTools));
        CHECK(at(sound, 100).has(Section::Equalizer));
        CHECK_FALSE(at(upper, 100).has(Section::SoundTools));
        CHECK_FALSE(at(sound, 100).hasSoundTools());
        CHECK(at(sound, 100).bands() == ClipAdjustments::neutralBands());

        std::map<Setting, double> values{
            {Setting::Noise, 80}, {Setting::Voice, 50}, {Setting::Leveling, 40}, {Setting::Hissing, 30}, {Setting::Balance, -60}};
        // Some of them need modules that can be missing
        for (auto it = values.begin(); it != values.end();) {
            it = ClipAdjustments::isAvailable(it->first) ? std::next(it) : values.erase(it);
        }
        ClipAdjustments::Bands bands = ClipAdjustments::neutralBands();
        bands[0] = {80, 6};
        bands[4] = {9000, -3.5};
        auto clip = at(sound, 100);
        for (const auto &[setting, value] : values) {
            CHECK(clip.value(setting) == 0);
            REQUIRE(clip.setValue(setting, value, undo, redo));
        }
        CHECK_FALSE(clip.isChanged(Section::Equalizer));
        REQUIRE(clip.setBand(0, bands[0], undo, redo));
        REQUIRE(clip.setBand(4, bands[4], undo, redo));
        const auto check = [&]() {
            for (const auto &[setting, value] : values) {
                CHECK(at(sound, 110).value(setting) == Approx(value).margin(0.1));
            }
            CHECK(at(sound, 110).bands() == bands);
            CHECK(at(sound, 110).isChanged(Section::Equalizer));
            CHECK(at(sound, 110).value(Setting::Volume) == 0);
        };
        check();
        REQUIRE(undo());
        CHECK_FALSE(at(sound, 100).hasSoundTools());
        CHECK(at(sound, 100).bands() == ClipAdjustments::neutralBands());
        REQUIRE(redo());
        check();
    }

    SECTION("A sound track has the same tools as its clips")
    {
        CHECK(at(audioTrack, 0).has(Section::SoundTools));
        CHECK_FALSE(at(audioTrack, 0).has(Section::Sound));
        CHECK_FALSE(at(audioTrack, 0).has(Section::Picture));
        CHECK_FALSE(at(upperTrack, 0).has(Section::SoundTools));

        const ClipAdjustments::Band louder{1200, 4};
        ClipSelection clips;
        ClipSelection track;
        clips.setClips(timeline, {sound});
        track.setClips(timeline, {audioTrack});
        const int step = undoStack->index();
        track.setBand(2, {1100, 2}, false);
        track.setBand(2, louder, true);
        CHECK(undoStack->index() == step + 1);
        CHECK(at(audioTrack, 0).bands()[2] == louder);
        CHECK_FALSE(at(sound, 100).hasSoundTools());

        const auto effect = timeline->getTrackEffectStackModel(audioTrack)->getBuiltInEffect("verna.equalizer3");
        REQUIRE(isEnabled(effect));
        CHECK(QString::fromUtf8(effect->getAsset()->get("av.t")) == QLatin1String("o"));
        track.setSoundToolsHidden(true);
        CHECK_FALSE(isEnabled(effect));
        {
            const ClipSelection::CompleteProject complete;
            CHECK(isEnabled(effect));
        }
        CHECK_FALSE(isEnabled(effect));
        track.setSoundToolsHidden(false);
        CHECK(isEnabled(effect));

        undoStack->undo();
        CHECK_FALSE(at(audioTrack, 0).hasSoundTools());
    }

    SECTION("Higher sound tracks are not part of the project")
    {
        const auto height = [&](int track) { return timeline->data(timeline->makeTrackIndexFromID(track), TimelineModel::HeightRole).toInt(); };
        timeline->setTrackHeight(audioTrack, 40);
        timeline->setTrackHeight(upperTrack, 70);
        timeline->setLargeSoundTracks(true);
        int soundTracks = 0;
        for (int i = 0; i < timeline->getTracksCount(); i++) {
            soundTracks += timeline->isAudioTrack(timeline->getTrackIndexFromPosition(i)) ? 1 : 0;
        }
        const int videoTracks = timeline->getTracksCount() - soundTracks;

        // The sound tracks share what the thin video tracks leave
        timeline->setSoundViewHeight(videoTracks * 30 + soundTracks * 150, 30);
        CHECK(height(audioTrack) == 150);
        CHECK(height(upperTrack) == 30);
        // The view scrolls when they would get too low
        timeline->setSoundViewHeight(100, 30);
        CHECK(height(audioTrack) == 75);

        timeline->setTrackProperty(audioTrack, QStringLiteral("kdenlive:trackheight"), QStringLiteral("120"));
        CHECK(height(audioTrack) == 120);
        timeline->setTrackProperty(upperTrack, QStringLiteral("kdenlive:trackheight"), QStringLiteral("120"));
        timeline->setTrackProperty(upperTrack, QStringLiteral("kdenlive:collapsed"), QStringLiteral("30"));
        CHECK(height(upperTrack) == 30);

        timeline->setLargeSoundTracks(false);
        CHECK(height(audioTrack) == 40);
        CHECK(height(upperTrack) == 70);
    }

    SECTION("The graph of the equalizer")
    {
        ClipAdjustments::Bands bands = ClipAdjustments::neutralBands();
        CHECK(EqualizerGraph::response(bands, 440) == 0);
        bands[0].gain = 6;
        bands[2].gain = -9;
        bands[4].gain = 3;
        CHECK(EqualizerGraph::response(bands, 20) == Approx(6).margin(0.5));
        CHECK(EqualizerGraph::response(bands, 1000) == Approx(-9).margin(0.5));
        CHECK(EqualizerGraph::response(bands, 20000) == Approx(3).margin(0.5));
    }

    timeline.reset();
    pCore->projectManager()->closeCurrentDocument(false, false);
}
