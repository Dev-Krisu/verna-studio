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
    case Setting::Noise:
    case Setting::Voice:
    case Setting::Leveling:
    case Setting::Hissing:
    case Setting::Balance:
        return Section::SoundTools;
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
    case Setting::Noise:
        return i18n("Remove noise");
    case Setting::Voice:
        return i18n("Make voice clearer");
    case Setting::Leveling:
        return i18n("Even out loudness");
    case Setting::Hissing:
        return i18n("Reduce hissing");
    case Setting::Balance:
        return i18n("Move sound to the side");
    }
    return {};
}

} // namespace

QList<ClipSelection *> ClipSelection::s_comparing;

ClipSelection::ClipSelection(QObject *parent)
    : QObject(parent)
{
}

ClipSelection::~ClipSelection()
{
    s_comparing.removeAll(this);
}

bool ClipSelection::setClips(const std::shared_ptr<TimelineItemModel> &timeline, const QList<int> &clips)
{
    if (m_timeline.lock() == timeline && m_clips == clips) {
        return false;
    }
    finishChange();
    setHidden(Tools::None);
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
        if (!timeline->isClip(clip) && !timeline->isTrack(clip)) {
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
        targets, changeText(setting), [setting, value, finished](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setValue(setting, value, undo, redo, finished); },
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

QList<int> ClipSelection::titles() const
{
    QList<int> result = clips();
    result.removeIf([this](int clip) { return !settings(clip).isTitle(); });
    return result;
}

void ClipSelection::setText(int clip, const QString &text, bool finished)
{
    if (!clips().contains(clip)) {
        return;
    }
    std::optional<TitleText> title = settings(clip).title();
    if (!title || (title->text == text && !m_pending)) {
        return;
    }
    title->text = text;
    change({clip}, i18n("Change text"), [title](ClipAdjustments &current, Fun &undo, Fun &redo) { return current.setTitle(*title, undo, redo); }, finished, Scope::WholeClip);
}

void ClipSelection::changeTitles(const std::function<void(TitleText &)> &changeTitle, bool finished)
{
    QList<int> targets;
    QStringList sources;
    const auto timeline = m_timeline.lock();
    for (int clip : titles()) {
        // Clips made from the same title have a common text
        const QString source = timeline->getClipBinId(clip);
        if (!sources.contains(source) && settings(clip).title()) {
            sources << source;
            targets << clip;
        }
    }
    if (targets.isEmpty()) {
        return;
    }
    change(
        targets, i18n("Change style of the text"),
        [changeTitle](ClipAdjustments &current, Fun &undo, Fun &redo) {
            auto title = current.title();
            if (!title) {
                return false;
            }
            changeTitle(*title);
            return current.setTitle(*title, undo, redo);
        },
        finished, Scope::WholeClip);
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
        [channel, points](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setCurve(channel, points, undo, redo); }, finished, Scope::WholeClip);
}

void ClipSelection::setBand(int index, const ClipAdjustments::Band &band, bool finished)
{
    if (index < 0 || index >= ClipAdjustments::BandCount) {
        return;
    }
    const QList<int> targets = clips(Section::Equalizer);
    if (!m_pending && std::all_of(targets.cbegin(), targets.cend(), [&](int clip) { return settings(clip).bands()[index] == band; })) {
        return;
    }
    change(
        targets, i18n("Change equalizer"),
        [index, band, finished](ClipAdjustments &clip, Fun &undo, Fun &redo) { return clip.setBand(index, band, undo, redo, finished); }, finished, Scope::WholeClip);
}

void ClipSelection::resetColors()
{
    reset(QList<Section>(ClipAdjustments::ColorSections.cbegin(), ClipAdjustments::ColorSections.cend()), i18n("Reset colors"));
}

void ClipSelection::setColorsHidden(bool hidden)
{
    if (hidden != areColorsHidden()) {
        setHidden(hidden ? Tools::Colors : Tools::None);
    }
}

bool ClipSelection::areColorsHidden() const
{
    return m_hidden == Tools::Colors;
}

void ClipSelection::setSoundToolsHidden(bool hidden)
{
    if (hidden != areSoundToolsHidden()) {
        setHidden(hidden ? Tools::Sound : Tools::None);
    }
}

bool ClipSelection::areSoundToolsHidden() const
{
    return m_hidden == Tools::Sound;
}

void ClipSelection::setHidden(Tools tools)
{
    const QList<int> targets = tools == Tools::None ? QList<int>() : clips(tools == Tools::Colors ? Section::Colors : Section::SoundTools);
    if (targets.isEmpty()) {
        tools = Tools::None;
    }
    if (tools == m_hidden) {
        return;
    }
    finishChange();
    applyHidden(false);
    m_hidden = tools;
    m_hiddenClips = targets;
    applyHidden(true);
    s_comparing.removeAll(this);
    if (m_hidden != Tools::None) {
        s_comparing << this;
    }
    pCore->refreshProjectMonitorOnce();
    Q_EMIT changed();
}

void ClipSelection::applyHidden(bool hidden)
{
    const auto timeline = m_timeline.lock();
    if (!timeline) {
        return;
    }
    for (int clip : std::as_const(m_hiddenClips)) {
        if (!timeline->isClip(clip) && !timeline->isTrack(clip)) {
            continue;
        }
        if (m_hidden == Tools::Colors) {
            settings(clip).setColorsHidden(hidden);
        } else if (m_hidden == Tools::Sound) {
            settings(clip).setSoundToolsHidden(hidden);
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
    reset({section}, i18n("Reset clip settings"));
}

void ClipSelection::reset(const QList<Section> &sections, const QString &text)
{
    const auto isChanged = [this, &sections](int clip) {
        const ClipAdjustments current = settings(clip);
        return std::any_of(sections.cbegin(), sections.cend(), [&current](Section section) { return current.has(section) && current.isChanged(section); });
    };
    QList<int> targets = clips();
    targets.removeIf([&isChanged](int clip) { return !isChanged(clip); });
    if (!targets.isEmpty()) {
        change(targets, text, [sections](ClipAdjustments &clip, Fun &undo, Fun &redo) {
            return std::all_of(sections.cbegin(), sections.cend(),
                               [&](Section section) { return !clip.has(section) || clip.reset(section, undo, redo); });
        });
    }
}

bool ClipSelection::change(const QList<int> &clips, const QString &text, const Change &change, bool finished, Scope scope)
{
    // Preserve the playback buffer while applying an edit. Mark each affected
    // sequence's audio thumbnail dirty once when the outermost guard exits.
    pCore->setAudioInvalidationPaused(true);
    struct ScopeGuard {
        ~ScopeGuard() { pCore->setAudioInvalidationPaused(false); }
    } guard;

    // Show what is changed
    setHidden(Tools::None);
    // A monitor tick must not split one text edit or curve drag into a
    // series of undo commands. Animated parameters still need frame boundaries.
    const int playhead = scope == Scope::WholeClip ? -1 : pCore->getMonitorPosition();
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

ClipSelection::CompleteProject::CompleteProject()
    : m_selections(s_comparing)
{
    for (ClipSelection *selection : m_selections) {
        selection->applyHidden(false);
    }
}

ClipSelection::CompleteProject::~CompleteProject()
{
    for (ClipSelection *selection : m_selections) {
        selection->applyHidden(true);
    }
}
