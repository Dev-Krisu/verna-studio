/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "audiopanel.h"
#include "audiomixer/mixermanager.hpp"
#include "core.h"
#include "equalizergraph.h"
#include "monitor/scopes/sharedframe.h"
#include "style/vernastyle.h"
#include "timeline2/model/timelineitemmodel.hpp"
#include "widgets/dragvalue.h"

#include <KLocalizedString>
#include <KSqueezedTextLabel>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <optional>

namespace {

constexpr int PartSpacing = 24;

/** The volume and balance of a track belong to the mixer */
bool isMixerSetting(ClipSelection::Setting setting)
{
    return setting == ClipSelection::Setting::Volume || setting == ClipSelection::Setting::Balance;
}

int decimals(ClipSelection::Setting setting)
{
    return setting == ClipSelection::Setting::Volume ? 1 : 0;
}

} // namespace

AudioPanel::AudioPanel(ClipSelection *clips, QWidget *parent)
    : QWidget(parent)
    , m_scroll(new QScrollArea(this))
    , m_clips(clips)
    , m_track(new ClipSelection(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(12, 4, 12, 4);
    bar->setSpacing(4);
    m_target = new QTabBar(this);
    m_target->setDrawBase(false);
    m_target->setExpanding(false);
    // Keys like space still belong to the playback
    m_target->setFocusPolicy(Qt::NoFocus);
    m_target->setTabToolTip(m_target->addTab(i18nc("@title:tab change the sound of the selected clips", "Clip")), i18n("Change the sound of the selected clips"));
    m_target->setTabToolTip(m_target->addTab(i18nc("@title:tab change the sound of a whole track", "Track")),
                            i18n("Change the sound of all clips on a track together"));
    bar->addWidget(m_target);
    m_hint = new KSqueezedTextLabel(this);
    m_hint->setTextElideMode(Qt::ElideRight);
    m_hint->setAlignment(Qt::AlignCenter);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    m_hint->setPalette(hintColors);
    // Long names must not make the window wider
    m_hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar->addWidget(m_hint, 1);
    const auto addButton = [this, bar](const QString &icon, const QString &text, const QString &toolTip) {
        auto *button = new QToolButton(this);
        button->setAutoRaise(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIcon(QIcon::fromTheme(icon));
        button->setText(text);
        button->setToolTip(toolTip);
        button->setFocusPolicy(Qt::NoFocus);
        bar->addWidget(button);
        return button;
    };
    m_resetButton = addButton(QStringLiteral("edit-reset"), i18nc("@action:button remove all changes of the sound", "Reset All"), i18n("Go back to the original sound"));
    connect(m_resetButton, &QToolButton::clicked, this, &AudioPanel::resetAll);
    m_compareButton = addButton(QStringLiteral("view-split-left-right"), i18nc("@action:button compare the sound with and without the changes", "Before/After"),
                                i18n("Play the sound without these tools at the same volume, click again to go back"));
    m_compareButton->setCheckable(true);
    connect(m_compareButton, &QToolButton::clicked, this, &AudioPanel::compare);
    layout->addLayout(bar);

    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_tools = new QWidget(m_scroll);
    m_parts = new QHBoxLayout(m_tools);
    m_parts->setContentsMargins(12, 2, 12, 8);
    m_parts->setSpacing(PartSpacing);
    m_parts->addWidget(addPart(i18nc("@title:group basic settings of the sound", "Basic"), m_resetSliders, createSliders()), 2);
    m_equalizer = new EqualizerGraph(m_tools);
    m_parts->addWidget(addPart(i18nc("@title:group", "Equalizer"), m_resetEqualizer, m_equalizer), 3);
    m_scroll->setWidget(m_tools);
    layout->addWidget(m_scroll, 1);

    connect(m_target, &QTabBar::currentChanged, this, [this]() {
        // Only what is shown here can be compared
        stopComparing();
        refresh();
    });
    connect(m_resetSliders, &QToolButton::clicked, this, &AudioPanel::resetSliders);
    connect(m_resetEqualizer, &QToolButton::clicked, this, [this]() { selection()->reset({Section::Equalizer}, i18n("Reset equalizer")); });
    connect(m_equalizer, &EqualizerGraph::bandChanged, this,
            [this](int index, double frequency, double gain, bool finished) { selection()->setBand(index, {frequency, gain}, finished); });
    connect(m_clips, &ClipSelection::changed, this, &AudioPanel::refresh);
    connect(m_track, &ClipSelection::changed, this, &AudioPanel::refresh);
    if (pCore->mixer()) {
        connect(pCore->mixer(), &MixerManager::trackMixChanged, this, [this](int track) {
            if (isTrackMode() && m_shown.contains(track)) {
                refresh();
            }
        });
    }
}

QWidget *AudioPanel::addPart(const QString &title, QToolButton *&reset, QWidget *content)
{
    auto *part = new QWidget(m_tools);
    auto *layout = new QVBoxLayout(part);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto *header = new QHBoxLayout;
    header->setSpacing(2);
    auto *label = new QLabel(title, part);
    QFont titleFont = label->font();
    titleFont.setBold(true);
    label->setFont(titleFont);
    header->addWidget(label, 1);
    reset = new QToolButton(part);
    reset->setAutoRaise(true);
    reset->setFocusPolicy(Qt::NoFocus);
    reset->setIcon(QIcon::fromTheme(QStringLiteral("edit-reset")));
    reset->setToolTip(i18n("Undo all changes of this section"));
    // Keep its place, otherwise everything below would move
    QSizePolicy policy = reset->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    reset->setSizePolicy(policy);
    header->addWidget(reset);
    layout->addLayout(header);
    layout->addWidget(content, 1);
    return part;
}

QWidget *AudioPanel::createSliders()
{
    auto *sliders = new QWidget(m_tools);
    auto *form = new QFormLayout(sliders);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(2);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    struct Slider
    {
        Setting setting;
        QString label;
        QString toolTip;
        double minimum;
        double maximum;
        QString suffix;
    };
    const QString percent = QStringLiteral("%");
    const QList<Slider> settings{
        {Setting::Volume, i18n("Volume"), QString(), -60, 20, i18nc("decibel", "dB")},
        {Setting::Noise, i18nc("@label:slider", "Remove Noise"), i18n("Removes hum, fans and other steady noise behind a voice. Music gets worse with it."), 0, 100, percent},
        {Setting::Voice, i18nc("@label:slider", "Clear Voice"), i18n("Makes words easier to understand"), 0, 100, percent},
        {Setting::Leveling, i18nc("@label:slider", "Even Loudness"), i18n("Raises quiet parts and lowers loud ones"), 0, 100, percent},
        {Setting::Hissing, i18nc("@label:slider", "Less Hissing"), i18n("Softens sharp s and sh sounds of a voice"), 0, 100, percent},
        {Setting::Balance, i18nc("@label:slider move the sound to one side", "Left / Right"), i18n("Moves the sound to the left or right loudspeaker"), -100, 100, QString()}};
    for (const Slider &row : settings) {
        auto *slider = new DragValue(row.label, 0, decimals(row.setting), row.minimum, row.maximum, -1, row.suffix, true, false, sliders);
        slider->setMinimumWidth(150);
        auto *label = new QLabel(row.label, sliders);
        const bool isAvailable = ClipAdjustments::isAvailable(row.setting);
        const QString toolTip = isAvailable ? row.toolTip : i18n("This tool is missing in the installed multimedia libraries");
        label->setToolTip(toolTip);
        slider->setToolTip(toolTip);
        label->setEnabled(isAvailable);
        slider->setEnabled(isAvailable);
        if (auto *bar = slider->findChild<QSlider *>(); bar && row.setting == Setting::Balance) {
            // Both sides are equally loud in the middle
            bar->setProperty("fillFromCenter", true);
        }
        connect(slider, &DragValue::customValueChanged, this, [this, setting = row.setting, slider](double value, bool, bool createUndoEntry) {
            m_draggedSlider = createUndoEntry ? nullptr : slider;
            setValue(setting, value, createUndoEntry);
            if (createUndoEntry) {
                // Show the value that is really used
                refresh();
            }
        });
        m_sliders[row.setting] = slider;
        form->addRow(label, slider);
    }
    return sliders;
}

bool AudioPanel::isTrackMode() const
{
    return m_target->currentIndex() == 1;
}

ClipSelection *AudioPanel::selection() const
{
    return isTrackMode() ? m_track : m_clips;
}

void AudioPanel::setTrack(const std::shared_ptr<TimelineItemModel> &timeline, int track)
{
    if (timeline && track != -1) {
        const QString tag = timeline->getTrackTagById(track);
        const QString name = timeline->getTrackProperty(track, QStringLiteral("kdenlive:track_name")).toString();
        m_trackName = name.isEmpty() ? tag : i18nc("%1 is the number of a track and %2 its name", "%1 %2", tag, name);
    }
    if (!m_track->setClips(timeline, track == -1 ? QList<int>() : QList<int>{track})) {
        refresh();
    }
}

bool AudioPanel::contains(const QWidget *widget) const
{
    return widget && isVisible() && (widget == this || isAncestorOf(widget));
}

void AudioPanel::setValue(Setting setting, double value, bool finished)
{
    if (!isTrackMode() || !isMixerSetting(setting)) {
        selection()->setValue(setting, value, decimals(setting), finished);
        return;
    }
    const int track = m_track->shownClip(Section::SoundTools);
    if (track == -1 || !pCore->mixer()) {
        return;
    }
    if (setting == Setting::Volume) {
        pCore->mixer()->setTrackVolume(track, value);
    } else {
        pCore->mixer()->setTrackBalance(track, value);
    }
}

bool AudioPanel::isMixerChanged() const
{
    const int track = m_track->shownClip(Section::SoundTools);
    const MixerManager *mixer = pCore->mixer();
    return isTrackMode() && track != -1 && mixer && (!qFuzzyIsNull(mixer->trackVolume(track)) || !qFuzzyIsNull(mixer->trackBalance(track)));
}

void AudioPanel::resetMixer()
{
    if (isMixerChanged()) {
        setValue(Setting::Volume, 0, true);
        setValue(Setting::Balance, 0, true);
    }
}

void AudioPanel::resetSliders()
{
    selection()->reset({Section::Sound, Section::SoundTools}, i18n("Reset sound"));
    resetMixer();
}

void AudioPanel::resetAll()
{
    selection()->reset({Section::Sound, Section::SoundTools, Section::Equalizer}, i18n("Reset sound"));
    resetMixer();
}

void AudioPanel::compare(bool hidden)
{
    selection()->setSoundToolsHidden(hidden);
    Q_EMIT soundSwitched();
}

void AudioPanel::stopComparing()
{
    if (m_clips->areSoundToolsHidden() || m_track->areSoundToolsHidden()) {
        m_clips->setSoundToolsHidden(false);
        m_track->setSoundToolsHidden(false);
        Q_EMIT soundSwitched();
    }
}

void AudioPanel::refresh()
{
    if (!isVisible()) {
        // Happens when the panel is shown
        return;
    }
    const ClipSelection *current = selection();
    const QList<int> items = current->clips(Section::SoundTools);
    if (m_shown != items) {
        m_shown = items;
        m_draggedSlider = nullptr;
    }
    m_tools->setEnabled(!items.isEmpty());
    const bool isCompared = current->areSoundToolsHidden();
    m_compareButton->setChecked(isCompared);
    if (items.isEmpty()) {
        m_hint->setText(isTrackMode() ? i18n("Click the header of a sound track to change it") : i18n("Select a clip with sound to change it"));
    } else if (isCompared) {
        m_hint->setText(i18n("You hear the sound without these tools"));
    } else if (isTrackMode()) {
        m_hint->setText(i18n("Changes apply to all clips on the track %1.", m_trackName));
    } else {
        m_hint->setText(items.size() > 1 ? i18np("Changes apply to the selected clip.", "Changes apply to all %1 selected clips.", items.size()) : QString());
    }

    // Without a clip, show the values of the unchanged sound
    const auto settings = items.isEmpty() ? std::nullopt : std::optional<ClipAdjustments>(current->settings(items.first()));
    const bool hasTools = std::any_of(items.cbegin(), items.cend(), [current](int item) { return current->settings(item).hasSoundTools(); });
    const bool isVolumeChanged = settings && ((settings->has(Section::Sound) && settings->isChanged(Section::Sound)) || isMixerChanged());
    m_compareButton->setEnabled(hasTools);
    m_resetButton->setEnabled(hasTools || isVolumeChanged);
    m_resetSliders->setVisible(isVolumeChanged || (settings && settings->isChanged(Section::SoundTools)));
    m_resetEqualizer->setVisible(settings && settings->isChanged(Section::Equalizer));

    const int track = isTrackMode() && !items.isEmpty() ? items.first() : -1;
    const MixerManager *mixer = track == -1 ? nullptr : pCore->mixer();
    for (const auto &[setting, slider] : m_sliders) {
        if (slider == m_draggedSlider) {
            continue;
        }
        double value = 0;
        if (mixer && isMixerSetting(setting)) {
            value = setting == Setting::Volume ? mixer->trackVolume(track) : mixer->trackBalance(track);
        } else if (settings) {
            value = settings->value(setting);
        }
        const QSignalBlocker blocker(slider);
        slider->setValue(value);
    }
    m_equalizer->setBands(settings ? settings->bands() : ClipAdjustments::neutralBands());
}

void AudioPanel::refreshVolume()
{
    // Only clip volume can be keyframed. Do not fetch the complete EQ and
    // mixer state, or overwrite a number being typed, on every frame.
    if (!isVisible() || isTrackMode() || m_shown.isEmpty()) {
        return;
    }
    DragValue *slider = m_sliders.at(Setting::Volume);
    if (slider == m_draggedSlider || slider->hasEditFocus() || !m_clips->clips().contains(m_shown.first())) {
        return;
    }
    const auto settings = m_clips->settings(m_shown.first());
    if (settings.isAnimated(Section::Sound)) {
        const QSignalBlocker blocker(slider);
        slider->setValue(settings.value(Setting::Volume));
    }
}

void AudioPanel::showSound(const SharedFrame &frame)
{
    if (isVisible()) {
        m_equalizer->showSound(frame);
    }
}

void AudioPanel::clearSound()
{
    m_equalizer->clearSound();
}

void AudioPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    arrangeParts();
    refresh();
}

void AudioPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    arrangeParts();
}

void AudioPanel::arrangeParts()
{
    const QSize sliders = m_parts->itemAt(0)->widget()->minimumSizeHint();
    const QSize equalizer = m_parts->itemAt(1)->widget()->minimumSizeHint();
    const QMargins margins = m_parts->contentsMargins();
    const bool isRow = width() >= sliders.width() + PartSpacing + equalizer.width() + margins.left() + margins.right();
    m_parts->setDirection(isRow ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    // The timeline must not cover some of the sliders, scroll only when the equalizer is below them
    m_scroll->setMinimumHeight(sliders.height() + margins.top() + margins.bottom());
}
