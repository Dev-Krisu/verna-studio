/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clipselection.h"
#include "core.h"
#include "timeline2/model/timelineitemmodel.hpp"

#include <KLocalizedString>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {

ClipSelection::Section sectionOf(ClipSelection::Setting setting)
{
    using Setting = ClipSelection::Setting;
    using Section = ClipSelection::Section;
    switch (setting) {
    case Setting::Volume:
        return Section::Sound;
    case Setting::Exposure:
    case Setting::Contrast:
    case Setting::Temperature:
    case Setting::Tint:
    case Setting::Saturation:
    case Setting::Vibrance:
        return Section::Colors;
    default:
        return Section::Picture;
    }
}

QString changeText(ClipSelection::Setting setting)
{
    using Setting = ClipSelection::Setting;
    switch (setting) {
    case Setting::PositionX:
    case Setting::PositionY:
        return i18n("Move picture");
    case Setting::Scale:
        return i18n("Scale picture");
    case Setting::Rotation:
        return i18n("Rotate picture");
    case Setting::Opacity:
        return i18n("Change opacity");
    case Setting::CropLeft:
    case Setting::CropTop:
    case Setting::CropRight:
    case Setting::CropBottom:
        return i18n("Crop picture");
    case Setting::Volume:
        return i18n("Change clip volume");
    case Setting::Speed:
        return i18n("Change clip speed");
    case Setting::Exposure:
    case Setting::Contrast:
    case Setting::Temperature:
    case Setting::Tint:
    case Setting::Saturation:
    case Setting::Vibrance:
        return i18n("Change colors");
    }
    return {};
}

} // namespace

ClipSelection::ClipSelection(QObject *parent)
    : QObject(parent)
{
}

bool ClipSelection::setClips(const std::shared_ptr<TimelineItemModel> &timeline, const QList<int> &clips)
{
    if (m_timeline.lock() == timeline && m_clips == clips) {
        return false;
    }
    finishChange();
    setColorsHidden(false);
    m_timeline = timeline;
    m_clips = clips;
    Q_EMIT changed();
    return true;
}

void ClipSelection::setMainClip(int clip)
{
    if (m_mainClip == clip) {
        return;
    }
    finishChange();
    m_mainClip = clip;
    Q_EMIT changed();
}

QList<int> ClipSelection::clips() const
{
    const auto timeline = m_timeline.lock();
    QList<int> clips;
    if (!timeline) {
        return clips;
    }
    for (int clip : m_clips) {
        if (!timeline->isClip(clip)) {
            continue;
        }
        if (clip == m_mainClip) {
            clips.prepend(clip);
        } else {
            clips << clip;
        }
    }
    return clips;
}

QList<int> ClipSelection::clips(Section section) const
{
    QList<int> result = clips();
    result.removeIf([this, section](int clip) { return !settings(clip).has(section); });
    return result;
}

int ClipSelection::shownClip(Section section) const
{
    const QList<int> candidates = clips(section);
    return candidates.isEmpty() ? -1 : candidates.first();
}

ClipAdjustments ClipSelection::settings(int clip) const
{
    return ClipAdjustments(m_timeline.lock(), clip, pCore->getMonitorPosition());
}

QList<int> ClipSelection::speedClips() const
{
    const auto timeline = m_timeline.lock();
    QList<int> result = clips();
    for (int clip : clips()) {
        const int partner = timeline->getClipSplitPartner(clip);
        if (partner != -1 && !result.contains(partner)) {
            result << partner;
        }
    }
    result.removeIf([this](int clip) { return !settings(clip).canChangeSpeed(); });
    return result;
}

bool ClipSelection::canChangeSpeed() const
{
    return !speedClips().isEmpty();
}

void ClipSelection::setValue(Setting setting, double value, int decimals, bool finished)
{
    const double precision = std::pow(10, decimals);
    value = std::round(precision * value) / precision;
    const QList<int> all = setting == Setting::Speed ? speedClips() : clips(sectionOf(setting));
    QList<int> targets = all;
    targets.removeIf([&](int clip) { return std::round(precision * settings(clip).value(setting)) == std::round(precision * value); });
    if (targets.isEmpty()) {
        if (finished) {
            finishChange();
        }
        return;
    }
    if (m_pending || !finished) {
        // All changes that become one undo step have to include the same clips
        targets = all;
    }
    const bool done = change(
        targets, changeText(setting), [setting, value](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setValue(setting, value, undo, redo); },
        finished);
    if (!done) {
        pCore->displayMessage(setting == Setting::Speed ? i18n("There is not enough free space behind the clip to change its speed")
                                                        : i18n("This setting cannot be changed"),
                              ErrorMessage, 500);
    }
}

void ClipSelection::setFlipped(Qt::Orientation orientation, bool flipped)
{
    change(clips(Section::Picture), i18n("Flip picture"),
           [orientation, flipped](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setFlipped(orientation, flipped, undo, redo); });
}

void ClipSelection::setRect(const QRectF &rect)
{
    change(
        clips(Section::Picture), i18n("Adjust picture"), [rect](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setRect(rect, undo, redo); },
        false);
}

void ClipSelection::setTone(ClipAdjustments::Tone tone, const ClipAdjustments::Rgb &values, bool finished)
{
    const QList<int> targets = clips(Section::Wheels);
    if (!m_pending && std::all_of(targets.cbegin(), targets.cend(), [&](int clip) { return settings(clip).tone(tone) == values; })) {
        return;
    }
    change(
        targets, i18n("Change colors"),
        [tone, values](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setTone(tone, values, undo, redo); }, finished);
}

void ClipSelection::setCurve(ClipAdjustments::Channel channel, const QString &points, bool finished)
{
    const QList<int> targets = clips(Section::Curves);
    if (!m_pending && std::all_of(targets.cbegin(), targets.cend(), [&](int clip) { return settings(clip).curve(channel) == points; })) {
        return;
    }
    change(
        targets, i18n("Change colors"),
        [channel, points](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setCurve(channel, points, undo, redo); }, finished);
}

void ClipSelection::resetColors()
{
    QList<int> targets = clips(Section::Colors);
    targets.removeIf([this](int clip) { return !settings(clip).hasColors(); });
    if (!targets.isEmpty()) {
        change(targets, i18n("Reset colors"), [](ClipAdjustments &clip, Fun &undo, Fun &redo) {
            return std::all_of(ClipAdjustments::ColorSections.cbegin(), ClipAdjustments::ColorSections.cend(),
                               [&](Section section) { return clip.reset(section, undo, redo); });
        });
    }
}

void ClipSelection::setColorsHidden(bool hidden)
{
    if (hidden == areColorsHidden()) {
        return;
    }
    finishChange();
    m_clipsWithoutColors = hidden ? clips(Section::Colors) : m_clipsWithoutColors;
    applyColorsHidden(hidden);
    if (!hidden) {
        m_clipsWithoutColors.clear();
    }
    pCore->refreshProjectMonitorOnce();
    Q_EMIT changed();
}

bool ClipSelection::areColorsHidden() const
{
    return !m_clipsWithoutColors.isEmpty();
}

void ClipSelection::applyColorsHidden(bool hidden)
{
    const auto timeline = m_timeline.lock();
    if (!timeline) {
        return;
    }
    for (int clip : std::as_const(m_clipsWithoutColors)) {
        if (timeline->isClip(clip)) {
            settings(clip).setColorsHidden(hidden);
        }
    }
}

void ClipSelection::toggleKeyframe(Section section)
{
    const int shown = shownClip(section);
    if (shown == -1) {
        return;
    }
    const bool remove = settings(shown).isOnKeyframe(section);
    QList<int> targets = clips(section);
    targets.removeIf([&](int clip) {
        const ClipAdjustments current = settings(clip);
        return current.isOnKeyframe(section) != remove || !current.canToggleKeyframe(section);
    });
    if (!targets.isEmpty()) {
        change(targets, remove ? i18n("Remove keyframe") : i18n("Add keyframe"),
               [section](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.toggleKeyframe(section, undo, redo); });
    }
}

void ClipSelection::reset(Section section)
{
    QList<int> targets = clips(section);
    targets.removeIf([this, section](int clip) { return !settings(clip).isChanged(section); });
    if (!targets.isEmpty()) {
        change(targets, i18n("Reset clip settings"), [section](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.reset(section, undo, redo); });
    }
}

bool ClipSelection::change(const QList<int> &clips, const QString &text, const Change &change, bool finished)
{
    // Show what is changed
    setColorsHidden(false);
    const int playhead = pCore->getMonitorPosition();
    if (m_pending && (m_pending->text != text || m_pending->playhead != playhead)) {
        finishChange();
    }
    Fun undo = []() { return true; };
    Fun redo = []() { return true; };
    for (int clip : clips) {
        ClipAdjustments current = settings(clip);
        if (!change(current, undo, redo)) {
            undo();
            finishChange();
            Q_EMIT changed();
            return false;
        }
    }
    if (m_pending) {
        // What the first change added stays, and all values are replaced. So there is no need to keep the changes in between.
        m_pending->lastRedo = redo;
    } else {
        m_pending = Pending{text, playhead, undo, redo, {}};
    }
    if (finished) {
        finishChange();
    }
    Q_EMIT changed();
    return true;
}

bool ClipSelection::isChanging() const
{
    return m_pending.has_value();
}

void ClipSelection::finishChange()
{
    if (!m_pending) {
        return;
    }
    const Pending pending = *std::exchange(m_pending, std::nullopt);
    if (m_timeline.expired()) {
        return;
    }
    const Fun redo = pending.lastRedo ? Fun([pending]() { return pending.firstRedo() && pending.lastRedo(); }) : pending.firstRedo;
    pCore->pushUndo(pending.undo, redo, pending.text);
}

ClipSelection::SavedColors::SavedColors(ClipSelection *selection)
    : m_selection(selection && selection->areColorsHidden() ? selection : nullptr)
{
    if (m_selection) {
        m_selection->applyColorsHidden(false);
    }
}

ClipSelection::SavedColors::~SavedColors()
{
    if (m_selection) {
        m_selection->applyColorsHidden(true);
    }
}
