/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "colorpanel.h"
#include "assets/view/widgets/colorwheel.h"
#include "assets/view/widgets/curves/cubic/kis_curve_widget.h"
#include "style/vernastyle.h"
#include "widgets/dragvalue.h"

#include <KLocalizedString>
#include <QApplication>
#include <QEvent>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <optional>

namespace {

constexpr int PartSpacing = 28;
constexpr int WheelSpacing = 16;
constexpr int SmallestCurve = 130;
constexpr int LargestCurve = 340;

/** The wheels show colors between 0 and 1, these are the parameters that belong to the ends of that range. */
struct ToneRange
{
    double minimum;
    double maximum;
};

ToneRange toneRange(ClipAdjustments::Tone tone)
{
    switch (tone) {
    case ClipAdjustments::Tone::Shadows:
        return {-1, 1};
    case ClipAdjustments::Tone::Midtones:
        return {0, 2};
    case ClipAdjustments::Tone::Highlights:
        return {0, 4};
    }
    return {0, 1};
}

ClipAdjustments::Rgb toneValues(ClipAdjustments::Tone tone, const NegQColor &color)
{
    const ToneRange range = toneRange(tone);
    const auto value = [range](double part) { return range.minimum + part * (range.maximum - range.minimum); };
    return {value(color.redF()), value(color.greenF()), value(color.blueF())};
}

QList<double> wheelValues(ClipAdjustments::Tone tone, const ClipAdjustments::Rgb &values)
{
    const ToneRange range = toneRange(tone);
    QList<double> result;
    for (double value : values) {
        result << (value - range.minimum) / (range.maximum - range.minimum);
    }
    return result;
}

QColor channelColor(ClipAdjustments::Channel channel)
{
    switch (channel) {
    case ClipAdjustments::Channel::Red:
        return QColor(0xff, 0x5c, 0x5c);
    case ClipAdjustments::Channel::Green:
        return QColor(0x4c, 0xd1, 0x64);
    case ClipAdjustments::Channel::Blue:
        return QColor(0x5a, 0x9b, 0xff);
    default:
        // The color of the text
        return {};
    }
}

KisCubicCurve curveOf(const QString &points)
{
    KisCubicCurve curve;
    if (!points.isEmpty()) {
        curve.fromString(points);
    }
    return curve;
}

/** Empty if the curve is a straight line that doesn't change anything */
QString normalizedCurve(const QString &points)
{
    return curveOf(points).points() == KisCubicCurve().points() ? QString() : points;
}

} // namespace

ColorPanel::ColorPanel(ClipSelection *selection, QWidget *parent)
    : QWidget(parent)
    , m_selection(selection)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(12, 4, 12, 4);
    bar->setSpacing(4);
    const auto addButton = [this, bar](const QString &icon, const QString &text, const QString &toolTip) {
        auto *button = new QToolButton(this);
        button->setAutoRaise(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setIcon(QIcon::fromTheme(icon));
        button->setText(text);
        button->setToolTip(toolTip);
        // Keys like space still belong to the playback
        button->setFocusPolicy(Qt::NoFocus);
        bar->addWidget(button);
        return button;
    };
    m_timelineButton = addButton(QStringLiteral("view-list-details"), i18n("Timeline"), i18n("Show the timeline instead of the clips"));
    m_timelineButton->setCheckable(true);
    connect(m_timelineButton, &QToolButton::toggled, this, &ColorPanel::timelineRequested);
    m_hint = new QLabel(this);
    m_hint->setAlignment(Qt::AlignCenter);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    m_hint->setPalette(hintColors);
    // Long names must not make the window wider
    m_hint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    bar->addWidget(m_hint, 1);
    m_resetButton = addButton(QStringLiteral("edit-reset"), i18nc("@action:button remove all changes of the colors", "Reset All"),
                              i18n("Go back to the original colors of the clip"));
    connect(m_resetButton, &QToolButton::clicked, m_selection, &ClipSelection::resetColors);
    m_compareButton = addButton(QStringLiteral("view-split-left-right"), i18nc("@action:button compare the picture with and without changed colors", "Before/After"),
                                i18n("Show the picture without the changed colors, click again to go back"));
    m_compareButton->setCheckable(true);
    connect(m_compareButton, &QToolButton::clicked, m_selection, &ClipSelection::setColorsHidden);
    auto *largePreview = addButton(QStringLiteral("view-fullscreen"), i18nc("@action:button", "Large Preview"), i18n("Show the picture on the whole screen, press F11 to go back"));
    connect(largePreview, &QToolButton::clicked, this, &ColorPanel::largePreviewRequested);
    layout->addLayout(bar);

    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    auto *tools = new QWidget(m_scroll);
    auto *parts = new QHBoxLayout(tools);
    parts->setContentsMargins(16, 4, 16, 10);
    parts->setSpacing(PartSpacing);
    parts->addStretch(1);
    m_basic = addPart(parts, i18nc("@title:group basic settings of the colors", "Basic"), Section::Colors, createSliders());
    // Longer sliders are more precise
    parts->setStretchFactor(m_basic, 3);
    addPart(parts, i18nc("@title:group", "Color Wheels"), Section::Wheels, createWheels());
    createCurve();
    addPart(parts, i18nc("@title:group", "Curves"), Section::Curves, m_curve, m_channels);
    parts->addStretch(1);
    m_scroll->setWidget(tools);
    m_scroll->viewport()->installEventFilter(this);
    layout->addWidget(m_scroll, 1);

    connect(m_selection, &ClipSelection::changed, this, &ColorPanel::refresh);
}

QWidget *ColorPanel::addPart(QHBoxLayout *layout, const QString &title, Section section, QWidget *content, QWidget *headerWidget)
{
    auto *part = new QWidget;
    auto *partLayout = new QVBoxLayout(part);
    partLayout->setContentsMargins(0, 0, 0, 0);
    partLayout->setSpacing(4);

    auto *header = new QHBoxLayout;
    header->setSpacing(2);
    auto *label = new QLabel(title, part);
    QFont titleFont = label->font();
    titleFont.setBold(true);
    label->setFont(titleFont);
    header->addWidget(label, 1);
    auto *reset = new QToolButton(part);
    reset->setAutoRaise(true);
    reset->setFocusPolicy(Qt::NoFocus);
    reset->setIcon(QIcon::fromTheme(QStringLiteral("edit-reset")));
    reset->setToolTip(i18n("Undo all changes of this section"));
    // Keep its place, so that nothing moves when it appears
    QSizePolicy resetPolicy = reset->sizePolicy();
    resetPolicy.setRetainSizeWhenHidden(true);
    reset->setSizePolicy(resetPolicy);
    connect(reset, &QToolButton::clicked, this, [this, section]() { m_selection->reset(section); });
    m_resetButtons[section] = reset;
    header->addWidget(reset);
    if (headerWidget) {
        header->addWidget(headerWidget);
    }
    partLayout->addLayout(header);
    partLayout->addWidget(content);
    partLayout->addStretch(1);
    layout->addWidget(part);
    return part;
}

QWidget *ColorPanel::createSliders()
{
    auto *sliders = new QWidget;
    auto *form = new QFormLayout(sliders);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(4);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    const QList<std::pair<Setting, QString>> settings{{Setting::Exposure, i18nc("@label brightness of a picture", "Exposure")},
                                                      {Setting::Contrast, i18n("Contrast")},
                                                      {Setting::Temperature, i18nc("@label white balance of a picture, blue to yellow", "Temperature")},
                                                      {Setting::Tint, i18nc("@label white balance of a picture, green to magenta", "Tint")},
                                                      {Setting::Saturation, i18n("Saturation")},
                                                      {Setting::Vibrance, i18nc("@label saturation of pale colors", "Vibrance")}};
    for (const auto &[setting, label] : settings) {
        auto *slider = new DragValue(label, 0, 0, -100, 100, -1, QString(), true, false, sliders);
        slider->setMinimumWidth(190);
        if (auto *bar = slider->findChild<QSlider *>()) {
            // The unchanged picture is in the middle
            bar->setProperty("fillFromCenter", true);
        }
        connect(slider, &DragValue::customValueChanged, this, [this, changed = setting, slider](double value, bool, bool createUndoEntry) {
            m_draggedSlider = createUndoEntry ? nullptr : slider;
            if (!prepareChange(createUndoEntry)) {
                return;
            }
            const QScopedValueRollback<bool> preview(m_preparing, !createUndoEntry);
            m_selection->setValue(changed, value, 0, createUndoEntry);
            if (createUndoEntry) {
                // Show the value that is really used
                refresh();
            }
        });
        m_sliders[setting] = slider;
        form->addRow(label, slider);
    }
    return sliders;
}

QWidget *ColorPanel::createWheels()
{
    auto *wheels = new QWidget;
    auto *layout = new QHBoxLayout(wheels);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(WheelSpacing);
    const QList<std::tuple<Tone, QString, QString>> tones{
        {Tone::Shadows, QStringLiteral("lift"), i18nc("@label dark parts of a picture", "Shadows")},
        {Tone::Midtones, QStringLiteral("gamma"), i18nc("@label parts of a picture between dark and bright", "Midtones")},
        {Tone::Highlights, QStringLiteral("gain"), i18nc("@label bright parts of a picture", "Highlights")}};
    for (const auto &[tone, id, name] : tones) {
        const ToneRange range = toneRange(tone);
        const QList<double> neutral = wheelValues(tone, ClipAdjustments::neutralTone(tone));
        auto *wheel = new ColorWheel(id, name, NegQColor::fromRgbF(neutral.at(0), neutral.at(1), neutral.at(2)), wheels);
        wheel->setFactorDefaultZero(1, neutral.at(0), 0);
        wheel->setNumberRange(range.minimum, range.maximum);
        wheel->setColor(neutral);
        wheel->setToolTip(i18n("Drag the point to add a color, and the slider to change the brightness. Right-click to reset them."));
        connect(wheel, &ColorWheel::colorChange, this, [this, changed = tone](const NegQColor &, const NegQColor &color, bool createUndo) {
            if (!prepareChange(createUndo)) {
                return;
            }
            const QScopedValueRollback<bool> preview(m_preparing, !createUndo);
            m_selection->setTone(changed, toneValues(changed, color), createUndo);
        });
        m_wheels[tone] = wheel;
        layout->addWidget(wheel, 0, Qt::AlignTop);
    }
    return wheels;
}

void ColorPanel::createCurve()
{
    m_channels = new QTabBar(this);
    m_channels->setDrawBase(false);
    m_channels->setExpanding(false);
    m_channels->setFocusPolicy(Qt::NoFocus);
    const QList<std::pair<QString, QString>> channels{{i18nc("@title:tab all colors", "All"), i18n("All colors")},
                                                      {i18nc("@title:tab red, one letter", "R"), i18n("Red")},
                                                      {i18nc("@title:tab green, one letter", "G"), i18n("Green")},
                                                      {i18nc("@title:tab blue, one letter", "B"), i18n("Blue")}};
    for (const auto &[name, toolTip] : channels) {
        m_channels->setTabToolTip(m_channels->addTab(name), toolTip);
    }
    connect(m_channels, &QTabBar::currentChanged, this, &ColorPanel::refresh);

    m_curve = new KisCurveWidget(this);
    m_curve->setToolTip(i18n("Dark parts are on the left and bright parts on the right. Click to add a point, right-click to delete it."));
    connect(m_curve, &KisCurveWidget::modified, this, [this]() {
        // The same signal while the user is dragging a point and in the end
        const bool finished = !(QApplication::mouseButtons() & Qt::LeftButton);
        if (!prepareChange(finished)) {
            return;
        }
        const QScopedValueRollback<bool> preview(m_preparing, !finished);
        m_selection->setCurve(channel(), normalizedCurve(m_curve->toString()), finished);
    });
}

bool ColorPanel::isTimelineRequested() const
{
    return m_timelineButton->isChecked();
}

bool ColorPanel::contains(const QWidget *widget) const
{
    return widget && isVisible() && (widget == this || isAncestorOf(widget));
}

void ColorPanel::deletePoint()
{
    if (m_curve->hasFocus()) {
        m_curve->slotDeleteCurrentPoint();
    }
}

ColorPanel::Channel ColorPanel::channel() const
{
    return Channel(m_channels->currentIndex());
}

bool ColorPanel::prepareChange(bool finished)
{
    // Keep the control responsive at pointer speed, but limit expensive
    // filter rebuilds during a drag. Always commit the exact release value.
    if (m_preparing || (!finished && m_selection->isChanging() && m_previewClock.isValid() && m_previewClock.elapsed() < 33)) {
        return false;
    }
    if (!m_selection->isChanging()) {
        const QScopedValueRollback<bool> preparing(m_preparing, true);
        Q_EMIT aboutToChange();
    }
    if (finished) {
        m_previewClock.invalidate();
    } else {
        m_previewClock.start();
    }
    return true;
}

void ColorPanel::refresh()
{
    if (!isVisible() || m_preparing) {
        // Happens when the panel is shown, or after the change
        return;
    }
    const QList<int> clips = m_selection->clips(Section::Colors);
    if (m_shownClips != clips) {
        m_shownClips = clips;
        m_draggedSlider = nullptr;
    }
    m_scroll->widget()->setEnabled(!clips.isEmpty());
    m_compareButton->setChecked(m_selection->areColorsHidden());
    if (clips.isEmpty()) {
        m_hint->setText(i18n("Select a clip to change its colors"));
    } else if (m_selection->areColorsHidden()) {
        m_hint->setText(i18n("The picture is shown without the changed colors"));
    } else {
        m_hint->setText(clips.size() > 1 ? i18np("Changes apply to the selected clip.", "Changes apply to all %1 selected clips.", clips.size()) : QString());
    }

    // Without a clip, show the values of the unchanged picture
    const auto settings = clips.isEmpty() ? std::nullopt : std::optional<ClipAdjustments>(m_selection->settings(clips.first()));
    const bool hasColors = std::any_of(clips.cbegin(), clips.cend(), [this](int clip) { return m_selection->settings(clip).hasColors(); });
    m_resetButton->setEnabled(hasColors);
    m_compareButton->setEnabled(hasColors);
    for (const auto &[section, button] : m_resetButtons) {
        button->setVisible(settings && settings->isChanged(section));
    }
    for (const auto &[setting, slider] : m_sliders) {
        if (slider == m_draggedSlider) {
            continue;
        }
        const double value = settings ? settings->value(setting) : 0;
        const QSignalBlocker blocker(slider);
        slider->setValue(value);
    }
    if (m_selection->isChanging()) {
        // The wheels and the curve already show what the user is doing
        return;
    }
    for (const auto &[tone, wheel] : m_wheels) {
        const ClipAdjustments::Rgb values = settings ? settings->tone(tone) : ClipAdjustments::neutralTone(tone);
        const ClipAdjustments::Rgb shown = toneValues(tone, wheel->color());
        // Setting the same color again would forget the direction of a color that is almost gray
        if (!std::equal(values.cbegin(), values.cend(), shown.cbegin(), [](double first, double second) { return qAbs(first - second) < 0.0005; })) {
            wheel->setColor(wheelValues(tone, values));
        }
    }
    QList<QPair<KisCubicCurve, QColor>> others;
    for (Channel other : {Channel::All, Channel::Red, Channel::Green, Channel::Blue}) {
        if (other != channel() && settings) {
            const QString points = settings->curve(other);
            if (!points.isEmpty()) {
                const auto curve = curveOf(points);
                if (!(curve == KisCubicCurve())) {
                    others << qMakePair(curve, channelColor(other));
                }
            }
        }
    }
    m_curve->setGhostCurves(others);
    m_curve->setCurveColor(channelColor(channel()));
    const QString points = settings ? normalizedCurve(settings->curve(channel())) : QString();
    if (points != normalizedCurve(m_curve->toString())) {
        // Forgets which point is selected
        m_curve->setFromString(curveOf(points).toString());
    }
}

void ColorPanel::updateSizes()
{
    const QMargins margins = m_scroll->widget()->layout()->contentsMargins();
    const QSize available = m_scroll->viewport()->size().shrunkBy(margins);
    const QWidget *header = m_resetButtons.at(Section::Curves);
    const int height = available.height() - qMax(header->sizeHint().height(), m_channels->sizeHint().height()) - 4;
    const int curve = qBound(SmallestCurve, height, LargestCurve);
    // The rest of the width is for the wheels, as long as the sliders have enough space
    const int width = available.width() - m_basic->minimumSizeHint().width() - curve - 2 * PartSpacing;
    for (const auto &[tone, wheel] : m_wheels) {
        wheel->fitInto(QSize((width - 2 * WheelSpacing) / 3, height));
    }
    m_curve->setFixedSize(curve, curve);
    m_basic->setMaximumWidth(qMax(m_basic->minimumSizeHint().width(), 420));
}

void ColorPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateSizes();
    refresh();
}

bool ColorPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_scroll->viewport() && event->type() == QEvent::Resize) {
        updateSizes();
    }
    return QWidget::eventFilter(watched, event);
}
