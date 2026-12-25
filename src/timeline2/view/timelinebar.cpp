/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "timeline2/view/timelinebar.h"
#include "style/vernastyle.h"

#include <KAcceleratorManager>
#include <KActionCollection>
#include <KLocalizedString>
#include <KSelectAction>
#include <KStandardAction>

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QWidgetAction>

namespace {
constexpr int BarHeight = 42;
constexpr int IconSize = 18;
constexpr int ButtonSize = 30;
/** The volume slider has steps of a tenth of a decibel */
constexpr int VolumeSteps = 10;
constexpr int MinimumVolume = -50;
constexpr int MaximumVolume = 20;
constexpr int TimePadding = 10;

QString volumeText(int sliderValue)
{
    return i18nc("Volume in decibels", "%1 dB", QLocale().toString(double(sliderValue) / VolumeSteps, 'f', 1));
}
} // namespace

TimecodeButton::TimecodeButton(KSelectAction *action, QWidget *parent)
    : QToolButton(parent)
    , m_action(action)
{
    setAutoRaise(true);
    setPopupMode(QToolButton::InstantPopup);
    setFocusPolicy(Qt::TabFocus);
    setToolTip(i18nc("@info:tooltip", "Playhead position and duration, click to change the time format"));
    auto *menu = new QMenu(this);
    menu->addActions(action->actions());
    setMenu(menu);
    connect(action, &QAction::changed, this, &TimecodeButton::updateText);
    updateText();
}

void TimecodeButton::updateText()
{
    if (font() != m_action->font()) {
        setFont(m_action->font());
    }
    if (text() != m_action->text()) {
        const bool resized = text().size() != m_action->text().size();
        setText(m_action->text());
        if (resized) {
            updateGeometry();
        }
    }
}

QSize TimecodeButton::sizeHint() const
{
    return {fontMetrics().horizontalAdvance(text()) + 2 * TimePadding, ButtonSize};
}

void TimecodeButton::paintEvent(QPaintEvent *)
{
    QStylePainter painter(this);
    QStyleOptionToolButton option;
    initStyleOption(&option);
    option.text.clear();
    option.features &= ~QStyleOptionToolButton::HasMenu;
    painter.drawComplexControl(QStyle::CC_ToolButton, option);

    // "position / duration": only the position matters most of the time
    const int split = text().indexOf(QLatin1String(" / "));
    const QString position = text().left(split);
    QRect area = rect().adjusted(TimePadding, 0, -TimePadding, 0);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(area, Qt::AlignVCenter | Qt::AlignLeft, position);
    if (split >= 0) {
        area.setLeft(area.left() + fontMetrics().horizontalAdvance(position));
        painter.setPen(VernaStyle::dimmedTextColor(palette()));
        painter.drawText(area, Qt::AlignVCenter | Qt::AlignLeft, text().mid(split));
    }
}

TimelineBar::TimelineBar(QWidget *parent)
    : QWidget(parent)
    , m_left(new QHBoxLayout)
    , m_center(new QHBoxLayout)
    , m_right(new QHBoxLayout)
{
    setFixedHeight(BarHeight);
    KAcceleratorManager::setNoAccel(this);
    m_left->setSpacing(2);
    m_left->addStretch(1);
    m_right->setSpacing(2);
    m_right->addStretch(1);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->setSpacing(12);
    // Same stretch on both sides, so that the time stays in the middle whatever is selected
    layout->addLayout(m_left, 1);
    layout->addLayout(m_center);
    layout->addLayout(m_right, 1);
}

QToolButton *TimelineBar::createButton(QAction *action)
{
    auto *button = new QToolButton(this);
    if (action) {
        button->setDefaultAction(action);
    }
    button->setToolButtonStyle(Qt::ToolButtonIconOnly);
    button->setAutoRaise(true);
    button->setIconSize(QSize(IconSize, IconSize));
    button->setFixedSize(ButtonSize, ButtonSize);
    // The keyboard stays in the timeline after a click
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

void TimelineBar::addRight(QWidget *widget)
{
    m_right->addWidget(widget, 0, Qt::AlignVCenter);
}

void TimelineBar::addRight(QAction *action)
{
    addRight(createButton(action));
}

QToolButton *TimelineBar::addCommand(QAction *action, const QString &icon, const QString &toolTip)
{
    QToolButton *button = nullptr;
    if (icon.isEmpty() && toolTip.isEmpty()) {
        button = createButton(action);
    } else {
        button = createButton();
        button->setIcon(QIcon::fromTheme(icon));
        button->setToolTip(toolTip);
        button->setAccessibleName(toolTip);
        if (action) {
            connect(button, &QToolButton::clicked, action, &QAction::trigger);
            button->setEnabled(action->isEnabled());
            connect(action, &QAction::enabledChanged, button, &QWidget::setEnabled);
        }
    }
    m_left->insertWidget(m_left->count() - 1, button, 0, Qt::AlignVCenter);
    button->hide();
    return button;
}

QToolButton *TimelineBar::createVolumeButton()
{
    QToolButton *button = addCommand(nullptr, QStringLiteral("audio-volume-high"), i18nc("@info:tooltip", "Clip volume"));
    button->setPopupMode(QToolButton::InstantPopup);

    auto *panel = new QWidget;
    auto *layout = new QHBoxLayout(panel);
    layout->setContentsMargins(12, 8, 8, 8);
    layout->setSpacing(8);
    m_volumeSlider = new QSlider(Qt::Horizontal, panel);
    m_volumeSlider->setRange(MinimumVolume * VolumeSteps, MaximumVolume * VolumeSteps);
    m_volumeSlider->setSingleStep(VolumeSteps / 2);
    m_volumeSlider->setPageStep(3 * VolumeSteps);
    m_volumeSlider->setMinimumWidth(200);
    // One undo step for the whole movement
    m_volumeSlider->setTracking(false);
    m_volumeSlider->setAccessibleName(button->toolTip());
    m_volumeLabel = new QLabel(panel);
    m_volumeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_volumeLabel->setMinimumWidth(m_volumeLabel->fontMetrics().horizontalAdvance(volumeText(MinimumVolume * VolumeSteps)) + 4);
    auto *reset = new QToolButton(panel);
    reset->setIcon(QIcon::fromTheme(QStringLiteral("edit-undo-symbolic"), QIcon::fromTheme(QStringLiteral("edit-undo"))));
    reset->setToolTip(i18nc("@info:tooltip", "Original volume"));
    reset->setAccessibleName(reset->toolTip());
    reset->setAutoRaise(true);
    layout->addWidget(m_volumeSlider, 1);
    layout->addWidget(m_volumeLabel);
    layout->addWidget(reset);

    connect(m_volumeSlider, &QSlider::sliderMoved, this, [this](int value) { m_volumeLabel->setText(volumeText(value)); });
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int value) {
        m_volumeLabel->setText(volumeText(value));
        Q_EMIT volumeChanged(double(value) / VolumeSteps);
    });
    connect(reset, &QToolButton::clicked, this, [this]() { m_volumeSlider->setValue(0); });

    auto *menu = new QMenu(button);
    auto *action = new QWidgetAction(menu);
    action->setDefaultWidget(panel);
    menu->addAction(action);
    connect(menu, &QMenu::aboutToShow, this, &TimelineBar::volumeRequested);
    button->setMenu(menu);
    return button;
}

void TimelineBar::setVolume(double decibels)
{
    if (!m_volumeSlider) {
        return;
    }
    const QSignalBlocker blocker(m_volumeSlider);
    m_volumeSlider->setValue(qRound(decibels * VolumeSteps));
    m_volumeLabel->setText(volumeText(m_volumeSlider->value()));
}

void TimelineBar::setup(KActionCollection *actions, KSelectAction *timeFormat)
{
    const auto action = [actions](const char *name) { return actions->action(QLatin1String(name)); };
    const auto addTool = [this](QAction *tool) {
        QToolButton *button = createButton(tool);
        m_left->insertWidget(m_left->count() - 1, button, 0, Qt::AlignVCenter);
        return button;
    };
    addTool(action("select_tool"));
    addTool(action("razor_tool"));
    // The other tools are chosen in the menu on the right, the active one is shown here
    for (const char *name : {"spacer_tool", "slip_tool", "ripple_tool", "multicam_tool"}) {
        QAction *tool = action(name);
        QToolButton *button = addTool(tool);
        button->setVisible(tool->isChecked());
        connect(tool, &QAction::toggled, button, &QWidget::setVisible);
    }

    m_separator = new QWidget(this);
    m_separator->setFixedSize(1, IconSize);
    m_separator->setAutoFillBackground(true);
    m_separator->setBackgroundRole(QPalette::Mid);
    m_left->insertSpacing(m_left->count() - 1, 6);
    m_left->insertWidget(m_left->count() - 1, m_separator, 0, Qt::AlignVCenter);
    m_left->insertSpacing(m_left->count() - 1, 6);
    m_separator->hide();

    m_split = addCommand(action("cut_timeline_clip"), QStringLiteral("split"), i18nc("@info:tooltip", "Split at the playhead"));
    m_delete = addCommand(action("delete_timeline_selection"), QStringLiteral("edit-delete"), i18nc("@info:tooltip", "Delete"));
    m_editText = addCommand(action("edit_title_clip"));
    m_speed = addCommand(action("edit_item_speed"));
    m_duration = addCommand(action("edit_item_duration"));
    m_volume = createVolumeButton();
    m_copy = addCommand(actions->action(KStandardAction::name(KStandardAction::Copy)));
    m_detachAudio = addCommand(action("ungroup_clip"), QStringLiteral("remove-link"), i18nc("@info:tooltip", "Detach audio"));

    m_more = addCommand(nullptr, QStringLiteral("overflow-menu"), i18nc("@info:tooltip More commands for the selected clips", "More"));
    m_more->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(m_more);
    const std::initializer_list<std::initializer_list<const char *>> groups = {
        {"edit_item_duration", "edit_item_remap", "mix_clip"},
        {"duplicate_timeline_clip", "extract_clip", "replace_timeline_clip", "save_to_bin"},
        {"clip_enable_all", "clip_disable_all", "clip_split"},
        {"group_clip", "ungroup_clip"},
        {"paste_effects", "delete_effects"},
    };
    for (const auto &group : groups) {
        menu->addSeparator();
        for (const char *name : group) {
            menu->addAction(action(name));
        }
    }
    m_more->setMenu(menu);

    m_center->addWidget(new TimecodeButton(timeFormat, this));
}

void TimelineBar::setSelection(const TimelineController::SelectionState &state)
{
    if (!m_more) {
        return;
    }
    int clips = 0;
    for (int count : state.clipCounts) {
        clips += count;
    }
    const int items = clips + state.compositionCount + state.subtitleCount;
    const bool singleTitle = items == 1 && state.clipCounts.value(ClipType::Text) + state.clipCounts.value(ClipType::TextTemplate) == 1;
    const bool hasSpeed = m_speed->defaultAction()->isEnabled() && !singleTitle;
    m_separator->setVisible(items > 0 || state.hasSelectedMix);
    m_split->setVisible(clips + state.subtitleCount > 0);
    m_delete->setVisible(items > 0 || state.hasSelectedMix);
    m_editText->setVisible(singleTitle);
    m_speed->setVisible(hasSpeed);
    // The duration of images, titles and transitions is free, they have no speed
    m_duration->setVisible(items > 0 && !hasSpeed);
    m_volume->setVisible(state.audioOnlyClipCount > 0);
    m_copy->setVisible(items > 0);
    m_detachAudio->setVisible(state.isAvSplitPair);
    m_more->setVisible(items > 0);
}
