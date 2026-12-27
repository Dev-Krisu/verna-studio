/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clippanel.h"
#include "clipframe.h"
#include "core.h"
#include "mainwindow.h"
#include "monitor/monitor.h"
#include "style/vernastyle.h"
#include "titlepanel.h"
#include "widgets/dragvalue.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <QApplication>
#include <QDragEnterEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIconEngine>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

const QString EffectMimeType = QStringLiteral("kdenlive/effect");

/** @brief Diamond in the color of the text, or filled while there is a keyframe at the playhead. */
class KeyframeIcon : public QIconEngine
{
public:
    explicit KeyframeIcon(bool filled)
        : m_filled(filled)
    {
    }

    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        const QPalette palette = QApplication::palette();
        const QColor color = m_filled ? palette.color(QPalette::Highlight)
                                      : palette.color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active, QPalette::ButtonText);
        const QPointF center = QRectF(rect).center();
        const double radius = rect.width() * 0.36;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(QPen(color, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->setBrush(m_filled ? QBrush(color) : QBrush(Qt::NoBrush));
        painter->drawPolygon(QPolygonF{center - QPointF(0, radius), center + QPointF(radius, 0), center + QPointF(0, radius), center - QPointF(radius, 0)});
        painter->restore();
    }

    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap pixmap(size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return pixmap;
    }

    QIconEngine *clone() const override { return new KeyframeIcon(*this); }

private:
    bool m_filled;
};

QToolButton *addButton(QHBoxLayout *layout, QWidget *parent, const QIcon &icon, const QString &toolTip)
{
    auto *button = new QToolButton(parent);
    button->setAutoRaise(true);
    button->setIcon(icon);
    button->setToolTip(toolTip);
    layout->addWidget(button);
    return button;
}

} // namespace

ClipPanel::ClipPanel(QWidget *parent)
    : QWidget(parent)
    , m_selection(new ClipSelection(this))
    , m_frame(new ClipFrame(m_selection, this))
    , m_severalClips(new QLabel(this))
    , m_title(new TitlePanel(m_selection, this))
{
    setAcceptDrops(true);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 16);
    layout->setSpacing(20);

    m_severalClips->setWordWrap(true);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    m_severalClips->setPalette(hintColors);
    layout->addWidget(m_severalClips);
    layout->addWidget(m_title);

    QFormLayout *form = nullptr;
    QHBoxLayout *header = nullptr;
    const QString percent = QStringLiteral("%");

    m_picture = addPart(layout, i18nc("@title:group settings of the picture of a clip", "Picture"), form, header);
    addKeyframeButtons(header, Section::Picture);
    form->addRow(i18n("Position"),
                 joinFields(m_picture, {createField(m_picture, Setting::PositionX, i18nc("horizontal position", "X"), 0, 0, -99999, 99999, {}, false),
                                        createField(m_picture, Setting::PositionY, i18nc("vertical position", "Y"), 0, 0, -99999, 99999, {}, false)}));
    form->addRow(i18n("Scale"), createField(m_picture, Setting::Scale, i18n("Scale"), 100, 1, 1, 400, percent, true));
    form->addRow(i18n("Rotation"), createField(m_picture, Setting::Rotation, i18n("Rotation"), 0, 1, -360, 360, QStringLiteral("°"), true));
    const QString opacity = i18nc("@label opacity of the picture, should be short", "Opacity");
    form->addRow(opacity, createField(m_picture, Setting::Opacity, opacity, 100, 0, 0, 100, percent, true));
    form->addRow(i18nc("@label hide the edges of the picture", "Crop"),
                 joinFields(m_picture, {createField(m_picture, Setting::CropLeft, i18nc("left edge", "Left"), 0, 1, 0, 99, percent, false),
                                        createField(m_picture, Setting::CropRight, i18nc("right edge", "Right"), 0, 1, 0, 99, percent, false),
                                        createField(m_picture, Setting::CropTop, i18nc("top edge", "Top"), 0, 1, 0, 99, percent, false),
                                        createField(m_picture, Setting::CropBottom, i18nc("bottom edge", "Bottom"), 0, 1, 0, 99, percent, false)}));
    auto *flip = new QWidget(m_picture);
    auto *flipLayout = new QHBoxLayout(flip);
    flipLayout->setContentsMargins(0, 0, 0, 0);
    m_flipButtons[Qt::Horizontal] = addButton(flipLayout, flip, QIcon::fromTheme(QStringLiteral("object-flip-horizontal")), i18n("Flip horizontally"));
    m_flipButtons[Qt::Vertical] = addButton(flipLayout, flip, QIcon::fromTheme(QStringLiteral("object-flip-vertical")), i18n("Flip vertically"));
    flipLayout->addStretch();
    for (const auto &[orientation, button] : m_flipButtons) {
        button->setCheckable(true);
        connect(button, &QToolButton::clicked, this,
                [this, flipped = orientation](bool checked) { m_selection->setFlipped(flipped, checked); });
    }
    form->addRow(i18nc("@label mirror the picture", "Flip"), flip);

    m_sound = addPart(layout, i18nc("@title:group settings of the sound of a clip", "Sound"), form, header);
    addKeyframeButtons(header, Section::Sound);
    form->addRow(i18n("Volume"), createField(m_sound, Setting::Volume, i18n("Volume"), 0, 1, -60, 20, i18nc("decibel", "dB"), true));

    const QString speed = i18nc("@title:group speed of a clip", "Speed");
    m_speed = addPart(layout, speed, form, header);
    form->addRow(speed, createField(m_speed, Setting::Speed, speed, 100, 1, 10, 400, percent, true));
    auto *moreSpeed = new QPushButton(i18nc("@action:button speed of a clip", "More Settings…"), m_speed);
    moreSpeed->setToolTip(i18n("Set the exact duration, play backwards or keep the pitch of the sound"));
    connect(moreSpeed, &QPushButton::clicked, this, []() { pCore->window()->actionCollection()->action(QStringLiteral("edit_item_speed"))->trigger(); });
    form->addRow(QString(), moreSpeed);

    layout->addStretch();
    alignParts();
    connect(m_selection, &ClipSelection::changed, this, &ClipPanel::refresh);
}

QWidget *ClipPanel::addPart(QVBoxLayout *layout, const QString &title, QFormLayout *&form, QHBoxLayout *&header)
{
    auto *part = new QWidget(this);
    auto *partLayout = new QVBoxLayout(part);
    partLayout->setContentsMargins(0, 0, 0, 0);
    partLayout->setSpacing(8);

    header = new QHBoxLayout;
    header->setSpacing(2);
    auto *label = new QLabel(title, part);
    QFont titleFont = label->font();
    titleFont.setBold(true);
    label->setFont(titleFont);
    header->addWidget(label, 1);
    partLayout->addLayout(header);

    form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    partLayout->addLayout(form);

    layout->addWidget(part);
    return part;
}

void ClipPanel::addKeyframeButtons(QHBoxLayout *header, Section section)
{
    KeyframeButtons buttons;
    buttons.reset = addButton(header, this, QIcon::fromTheme(QStringLiteral("edit-reset")), i18n("Undo all changes of this section"));
    buttons.previous = addButton(header, this, QIcon::fromTheme(QStringLiteral("go-previous")), i18n("Go to previous keyframe"));
    buttons.toggle = addButton(header, this, QIcon(), QString());
    buttons.next = addButton(header, this, QIcon::fromTheme(QStringLiteral("go-next")), i18n("Go to next keyframe"));
    connect(buttons.reset, &QToolButton::clicked, this, [this, section]() { m_selection->reset(section); });
    connect(buttons.toggle, &QToolButton::clicked, this, [this, section]() { m_selection->toggleKeyframe(section); });
    for (bool next : {false, true}) {
        connect(next ? buttons.next : buttons.previous, &QToolButton::clicked, this, [this, section, next]() {
            const int clip = m_selection->shownClip(section);
            if (const auto position = clip == -1 ? std::nullopt : m_selection->settings(clip).neighbourKeyframe(section, next)) {
                m_monitor->requestSeek(*position);
            }
        });
    }
    m_keyframeButtons[section] = buttons;
}

DragValue *ClipPanel::createField(QWidget *parent, Setting setting, const QString &label, double defaultValue, int decimals, double minimum, double maximum,
                                  const QString &suffix, bool slider)
{
    auto *field = new DragValue(label, defaultValue, decimals, minimum, maximum, -1, suffix, slider, false, parent, !slider);
    if (!slider && decimals > 0) {
        field->setStep(1);
    }
    // The panel scrolls with the mouse wheel
    field->blockWheel(true);
    connect(field, &DragValue::customValueChanged, this, [this, setting, field, decimals](double value, bool, bool createUndoEntry) {
        if (setting == Setting::Speed && !createUndoEntry) {
            // Changes the length of the clip, so wait until the value is final
            m_draggedField = field;
            return;
        }
        m_draggedField = createUndoEntry ? nullptr : field;
        m_selection->setValue(setting, value, decimals, createUndoEntry);
        if (createUndoEntry) {
            // Show the value that is really used
            refresh();
        }
    });
    m_fields[setting] = field;
    return field;
}

QWidget *ClipPanel::joinFields(QWidget *parent, const QList<DragValue *> &fields)
{
    auto *widget = new QWidget(parent);
    auto *layout = new QGridLayout(widget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(6);
    layout->setVerticalSpacing(8);
    for (int i = 0; i < fields.size(); i++) {
        const int row = i / 2;
        // The empty column 2 separates both fields
        const int column = i % 2 * 3;
        layout->addWidget(fields.at(i)->createLabel(), row, column);
        layout->addWidget(fields.at(i), row, column + 1);
        layout->setColumnStretch(column + 1, 1);
    }
    return widget;
}

void ClipPanel::alignParts()
{
    int labelWidth = 0;
    const QList<QWidget *> parts{m_picture, m_sound, m_speed};
    const auto forEachLabel = [&parts](const std::function<void(QWidget *)> &function) {
        for (const QWidget *part : parts) {
            const auto *form = part->findChild<QFormLayout *>();
            for (int row = 0; row < form->rowCount(); row++) {
                if (QLayoutItem *label = form->itemAt(row, QFormLayout::LabelRole)) {
                    function(label->widget());
                }
            }
        }
    };
    forEachLabel([&labelWidth](QWidget *label) { labelWidth = qMax(labelWidth, label->sizeHint().width()); });
    forEachLabel([&labelWidth](QWidget *label) { label->setMinimumWidth(labelWidth); });

    const QList<Setting> sliders{Setting::Scale, Setting::Rotation, Setting::Opacity, Setting::Volume, Setting::Speed};
    int numberWidth = 0;
    for (Setting setting : sliders) {
        numberWidth = qMax(numberWidth, m_fields.at(setting)->spinSize());
    }
    for (Setting setting : sliders) {
        m_fields.at(setting)->setSpinSize(numberWidth);
    }
}

void ClipPanel::setMonitor(Monitor *monitor)
{
    m_monitor = monitor;
    m_frame->setMonitor(monitor);
    connect(monitor, &Monitor::seekPosition, this, [this]() {
        if (isVisible()) {
            // Text, styling, speed and selection do not depend on the frame.
            refreshSection(Section::Picture, m_picture, true);
            refreshSection(Section::Sound, m_sound, true);
        }
    });
}

ClipSelection *ClipPanel::selection() const
{
    return m_selection;
}

ClipFrame *ClipPanel::frame() const
{
    return m_frame;
}

TitlePanel *ClipPanel::title() const
{
    return m_title;
}

ClipPanel::Section ClipPanel::keyframeSection() const
{
    return m_selection->shownClip(Section::Picture) == -1 ? Section::Sound : Section::Picture;
}

void ClipPanel::toggleKeyframe()
{
    m_selection->toggleKeyframe(keyframeSection());
}

void ClipPanel::seekToKeyframe(bool next)
{
    const KeyframeButtons &buttons = m_keyframeButtons.at(keyframeSection());
    (next ? buttons.next : buttons.previous)->click();
}

void ClipPanel::refresh()
{
    if (!isVisible()) {
        // Happens when the panel is shown
        return;
    }
    const QList<int> clips = m_selection->clips();
    const int count = clips.size();
    if (m_shownClips != clips) {
        // What is typed or dragged belongs to the clips shown before
        m_shownClips = clips;
        m_draggedField = nullptr;
        m_showAllValues = true;
    }
    // A clip with picture and sound consists of two linked clips
    const int visibleCount = qMax(m_selection->clips(Section::Picture).size(), m_selection->clips(Section::Sound).size());
    m_severalClips->setText(i18np("Changes apply to the selected clip.", "Changes apply to all %1 selected clips.", visibleCount));
    m_severalClips->setVisible(visibleCount > 1);

    m_title->refresh();
    refreshSection(Section::Picture, m_picture);
    refreshSection(Section::Sound, m_sound);
    m_speed->setVisible(count > 0 && m_selection->canChangeSpeed());
    if (m_speed->isVisibleTo(this)) {
        showValue(Setting::Speed, m_selection->settings(clips.first()).value(Setting::Speed));
    }
    m_showAllValues = false;
}

void ClipPanel::refreshSection(Section section, QWidget *part, bool positionOnly)
{
    const int clip = m_selection->shownClip(section);
    part->setVisible(clip != -1);
    if (clip == -1) {
        return;
    }
    const ClipAdjustments settings = m_selection->settings(clip);
    auto &buttons = m_keyframeButtons.at(section);
    const bool animated = settings.isAnimated(section);
    if (positionOnly && !animated) {
        buttons.toggle->setEnabled(settings.isUnderPlayhead());
        return;
    }
    if (section == Section::Sound) {
        showValue(Setting::Volume, settings.value(Setting::Volume));
    } else {
        for (Setting setting : {Setting::PositionX, Setting::PositionY, Setting::Scale, Setting::Rotation, Setting::Opacity, Setting::CropLeft,
                                Setting::CropTop, Setting::CropRight, Setting::CropBottom}) {
            showValue(setting, settings.value(setting));
        }
        for (const auto &[orientation, button] : m_flipButtons) {
            button->setChecked(settings.isFlipped(orientation));
        }
    }

    const bool onKeyframe = settings.isOnKeyframe(section);
    if (!positionOnly || buttons.onKeyframe != onKeyframe) {
        buttons.onKeyframe = onKeyframe;
        buttons.toggle->setIcon(QIcon(new KeyframeIcon(onKeyframe)));
        buttons.toggle->setToolTip(onKeyframe ? i18n("Remove the keyframe at the playhead") : i18n("Add a keyframe at the playhead, to change the values over time"));
    }
    buttons.toggle->setEnabled(settings.canToggleKeyframe(section));
    buttons.previous->setVisible(animated);
    buttons.next->setVisible(animated);
    if (animated) {
        buttons.previous->setEnabled(settings.neighbourKeyframe(section, false).has_value());
        buttons.next->setEnabled(settings.neighbourKeyframe(section, true).has_value());
    }
    buttons.reset->setVisible(settings.isChanged(section));
}

void ClipPanel::showValue(Setting setting, double value)
{
    DragValue *field = m_fields.at(setting);
    if (field == m_draggedField || (!m_showAllValues && field->hasEditFocus() && m_monitor && m_monitor->isPlaying())) {
        return;
    }
    const QSignalBlocker blocker(field);
    // Effects allow more than what makes sense here
    if (value < field->minimum() || value > field->maximum()) {
        field->setRange(qMin(value, field->minimum()), qMax(value, field->maximum()));
    }
    field->setValue(value);
}

void ClipPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refresh();
}

void ClipPanel::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(EffectMimeType)) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void ClipPanel::dropEvent(QDropEvent *event)
{
    event->accept();
    Q_EMIT effectDropped(QString::fromUtf8(event->mimeData()->data(EffectMimeType)));
}
