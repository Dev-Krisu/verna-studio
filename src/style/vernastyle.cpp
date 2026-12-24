/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

// The plugin is part of the application, this has to be known before its meta object is included below
#ifndef QT_STATICPLUGIN
#define QT_STATICPLUGIN
#endif

#include "style/vernastyle.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QMainWindow>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSlider>
#include <QStyleOption>
#include <QTabBar>
#include <QToolButton>

#include <KConfigGroup>
#include <KSharedConfig>

namespace {

/** Space between the border of a field and its text */
constexpr int FieldPadding = 5;

QColor mix(const QColor &from, const QColor &to, double amount)
{
    auto channel = [amount](int a, int b) { return qRound(a + (b - a) * amount); };
    return QColor(channel(from.red(), to.red()), channel(from.green(), to.green()), channel(from.blue(), to.blue()));
}

QColor withAlpha(QColor color, double alpha)
{
    color.setAlphaF(float(alpha));
    return color;
}

/** Shade of grey between the window and its text */
QColor shade(const QPalette &palette, double amount)
{
    return mix(palette.color(QPalette::Window), palette.color(QPalette::WindowText), amount);
}

/** Readable color for text and symbols on the accent color */
QColor onAccent(const QPalette &palette)
{
    return qGray(palette.color(QPalette::Highlight).rgb()) > 128 ? QColor(20, 20, 20) : QColor(Qt::white);
}

bool isEnabled(const QStyleOption *option)
{
    return option->state & QStyle::State_Enabled;
}

bool isHovered(const QStyleOption *option)
{
    return isEnabled(option) && (option->state & QStyle::State_MouseOver);
}

/** Focus reached with the keyboard, showing it after each click is only noise */
bool hasKeyboardFocus(const QStyleOption *option)
{
    return (option->state & QStyle::State_HasFocus) && (option->state & QStyle::State_KeyboardFocusChange);
}

bool isSwitch(const QWidget *widget)
{
    return widget && widget->property("switch").toBool();
}

bool isAccented(const QWidget *widget)
{
    return widget && widget->property("accent").toBool();
}

class PainterSaver
{
public:
    explicit PainterSaver(QPainter *painter)
        : m_painter(painter)
    {
        m_painter->save();
        m_painter->setRenderHint(QPainter::Antialiasing);
    }
    ~PainterSaver() { m_painter->restore(); }
    Q_DISABLE_COPY_MOVE(PainterSaver)

private:
    QPainter *m_painter;
};

void fillRounded(QPainter *painter, const QRectF &rect, double radius, const QColor &color)
{
    PainterSaver saver(painter);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    radius = qMin(radius, qMin(rect.width(), rect.height()) / 2);
    painter->drawRoundedRect(rect, radius, radius);
}

void strokeRounded(QPainter *painter, const QRectF &rect, double radius, const QColor &color, double width = 1.)
{
    PainterSaver saver(painter);
    painter->setPen(QPen(color, width));
    painter->setBrush(Qt::NoBrush);
    const double half = width / 2;
    painter->drawRoundedRect(rect.adjusted(half, half, -half, -half), radius, radius);
}

void drawChevron(QPainter *painter, const QRect &rect, Qt::ArrowType direction, const QColor &color, double size = 4.)
{
    PainterSaver saver(painter);
    painter->translate(QRectF(rect).center());
    switch (direction) {
    case Qt::UpArrow:
        painter->rotate(180);
        break;
    case Qt::LeftArrow:
        painter->rotate(90);
        break;
    case Qt::RightArrow:
        painter->rotate(-90);
        break;
    default:
        break;
    }
    painter->setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawPolyline(QPolygonF{QPointF(-size, -size / 2), QPointF(0, size / 2), QPointF(size, -size / 2)});
}

/** Background shared by all fields that contain a value */
void drawField(QPainter *painter, const QStyleOption *option, const QRect &rect)
{
    const QPalette &palette = option->palette;
    QColor background = isHovered(option) ? VernaStyle::hoverColor(palette) : VernaStyle::fieldColor(palette);
    if (!isEnabled(option)) {
        background = withAlpha(background, 0.5);
    }
    fillRounded(painter, rect, VernaStyle::ControlRadius, background);
    if (isEnabled(option) && (option->state & QStyle::State_HasFocus)) {
        strokeRounded(painter, rect, VernaStyle::ControlRadius, palette.color(QPalette::Highlight), 1.5);
    }
}

/** Text of selected items is drawn on a transparent accent color, where the normal text color is more readable */
void adaptSelection(QWidget *view)
{
    QPalette palette = view->palette();
    const QPalette application = QApplication::palette(view);
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        palette.setColor(group, QPalette::HighlightedText, application.color(group, QPalette::Text));
    }
    view->setPalette(palette);
}

} // namespace

VernaStyle::VernaStyle()
    : QProxyStyle(QStringLiteral("Fusion"))
{
}

void VernaStyle::apply()
{
    if (!qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE")) {
        return;
    }
    // Only a style chosen in this application, not the one of the desktop
    const KConfigGroup group(KSharedConfig::openConfig(QString(), KConfig::NoGlobals), QStringLiteral("KDE"));
    if (group.readEntry("widgetStyle", QString()).isEmpty()) {
        QApplication::setStyle(QStringLiteral("Verna"));
    }
}

QColor VernaStyle::canvasColor(const QPalette &palette)
{
    const QColor window = palette.color(QPalette::Window);
    return window.lightness() < 128 ? window.darker(175) : window.darker(108);
}

QColor VernaStyle::fieldColor(const QPalette &palette)
{
    return shade(palette, 0.09);
}

QColor VernaStyle::hoverColor(const QPalette &palette)
{
    return shade(palette, 0.15);
}

QColor VernaStyle::pressedColor(const QPalette &palette)
{
    return shade(palette, 0.21);
}

QColor VernaStyle::lineColor(const QPalette &palette)
{
    return shade(palette, 0.11);
}

QColor VernaStyle::raisedColor(const QPalette &palette)
{
    return shade(palette, 0.045);
}

QColor VernaStyle::selectionColor(const QPalette &palette)
{
    return withAlpha(palette.color(QPalette::WindowText), 0.13);
}

QColor VernaStyle::dimmedTextColor(const QPalette &palette)
{
    return shade(palette, 0.62);
}

void VernaStyle::polish(QWidget *widget)
{
    QProxyStyle::polish(widget);
    if (qobject_cast<QAbstractButton *>(widget) || qobject_cast<QComboBox *>(widget) || qobject_cast<QAbstractSpinBox *>(widget) ||
        qobject_cast<QAbstractSlider *>(widget) || qobject_cast<QTabBar *>(widget) || qobject_cast<QHeaderView *>(widget)) {
        widget->setAttribute(Qt::WA_Hover, true);
    }
    if (qobject_cast<QAbstractItemView *>(widget) && !qobject_cast<QHeaderView *>(widget)) {
        adaptSelection(widget);
        widget->installEventFilter(this);
    }
}

void VernaStyle::unpolish(QWidget *widget)
{
    if (qobject_cast<QAbstractItemView *>(widget)) {
        widget->removeEventFilter(this);
    }
    QProxyStyle::unpolish(widget);
}

bool VernaStyle::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange) {
        if (auto *view = qobject_cast<QAbstractItemView *>(watched)) {
            adaptSelection(view);
        }
    }
    return QProxyStyle::eventFilter(watched, event);
}

void VernaStyle::drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const QPalette &palette = option->palette;
    const QRect &rect = option->rect;
    const QColor accent = palette.color(QPalette::Highlight);
    switch (element) {
    case PE_PanelButtonCommand: {
        const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
        const bool filled = isAccented(widget) || (button && (button->features & QStyleOptionButton::DefaultButton) && isEnabled(option));
        const bool pressed = option->state & State_Sunken;
        const bool checked = option->state & State_On;
        QColor background;
        if (filled) {
            background = pressed ? accent.darker(115) : isHovered(option) ? accent.lighter(110) : accent;
        } else if (checked || pressed) {
            background = pressedColor(palette);
        } else if (isHovered(option)) {
            background = hoverColor(palette);
        } else if (!button || !(button->features & QStyleOptionButton::Flat)) {
            background = isEnabled(option) ? fieldColor(palette) : withAlpha(fieldColor(palette), 0.5);
        }
        if (background.isValid()) {
            fillRounded(painter, rect, ControlRadius, background);
        }
        if (checked && !filled) {
            strokeRounded(painter, rect, ControlRadius, withAlpha(accent, isEnabled(option) ? 0.9 : 0.3));
        }
        if (hasKeyboardFocus(option)) {
            strokeRounded(painter, rect, ControlRadius, filled ? palette.color(QPalette::WindowText) : accent, 1.5);
        }
        return;
    }
    case PE_PanelButtonTool: {
        const bool pressed = option->state & State_Sunken;
        const bool checked = option->state & State_On;
        QColor background;
        if (isAccented(widget)) {
            background = pressed ? accent.darker(115) : isHovered(option) ? accent.lighter(110) : accent;
        } else if (checked || pressed) {
            background = checked ? hoverColor(palette) : pressedColor(palette);
        } else if (isHovered(option)) {
            background = hoverColor(palette);
        } else if (!(option->state & State_AutoRaise)) {
            background = fieldColor(palette);
        }
        if (background.isValid()) {
            fillRounded(painter, rect, ControlRadius, background);
        }
        if (checked && !isAccented(widget)) {
            // Marks the active tool without tinting its icon
            const double length = qMin(14., rect.width() * 0.5);
            fillRounded(painter, QRectF(QRectF(rect).center().x() - length / 2, rect.bottom() - 2, length, 2), 1, withAlpha(accent, isEnabled(option) ? 1. : 0.4));
        }
        if (hasKeyboardFocus(option)) {
            strokeRounded(painter, rect, ControlRadius, accent, 1.5);
        }
        return;
    }
    case PE_IndicatorButtonDropDown:
        // The arrow is drawn separately, both parts share the background of the button
        if (isHovered(option) && !isAccented(widget)) {
            fillRounded(painter, rect, ControlRadius, hoverColor(palette));
        }
        return;
    case PE_FrameDefaultButton:
    case PE_FrameFocusRect:
    case PE_FrameTabBarBase:
    case PE_FrameStatusBarItem:
    case PE_FrameButtonTool:
        return;
    case PE_PanelLineEdit: {
        const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option);
        // Fields that are part of another control have no frame
        if (frame && frame->lineWidth > 0) {
            drawField(painter, option, rect);
        }
        return;
    }
    case PE_FrameLineEdit:
        return;
    case PE_Frame:
        // Panels of the main window are already inside of a card
        if (!widget || !qobject_cast<const QMainWindow *>(widget->window())) {
            strokeRounded(painter, rect, 4, lineColor(palette));
        }
        return;
    case PE_FrameGroupBox:
    case PE_FrameTabWidget:
        strokeRounded(painter, rect, 8, lineColor(palette));
        return;
    case PE_IndicatorCheckBox: {
        const QRectF box = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
        const bool on = option->state & (State_On | State_NoChange);
        if (isSwitch(widget)) {
            const double radius = box.height() / 2;
            const QColor track = !on ? (isHovered(option) ? pressedColor(palette) : hoverColor(palette)) : isEnabled(option) ? accent : pressedColor(palette);
            fillRounded(painter, box, radius, track);
            if (hasKeyboardFocus(option)) {
                strokeRounded(painter, box, radius, on ? palette.color(QPalette::WindowText) : accent, 1.5);
            }
            QRectF knob(0, 0, box.height() - 6, box.height() - 6);
            const bool right = on != (option->direction == Qt::RightToLeft);
            knob.moveCenter(QPointF(right ? box.right() - radius : box.left() + radius, box.center().y()));
            QColor color = on ? onAccent(palette) : dimmedTextColor(palette);
            if (!isEnabled(option)) {
                color = withAlpha(color, 0.4);
            }
            fillRounded(painter, knob, radius, color);
            return;
        }
        if (on) {
            fillRounded(painter, box, 4, isEnabled(option) ? accent : pressedColor(palette));
            PainterSaver saver(painter);
            painter->setPen(QPen(onAccent(palette), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (option->state & State_NoChange) {
                painter->drawLine(QPointF(box.left() + box.width() * 0.28, box.center().y()), QPointF(box.right() - box.width() * 0.28, box.center().y()));
            } else {
                painter->drawPolyline(QPolygonF{QPointF(box.left() + box.width() * 0.25, box.top() + box.height() * 0.53),
                                                QPointF(box.left() + box.width() * 0.43, box.top() + box.height() * 0.70),
                                                QPointF(box.left() + box.width() * 0.75, box.top() + box.height() * 0.32)});
            }
        } else {
            fillRounded(painter, box, 4, isHovered(option) ? hoverColor(palette) : fieldColor(palette));
            strokeRounded(painter, box, 4, shade(palette, isEnabled(option) ? 0.36 : 0.18));
        }
        if (hasKeyboardFocus(option)) {
            strokeRounded(painter, box, 4, on ? palette.color(QPalette::WindowText) : accent, 1.5);
        }
        return;
    }
    case PE_IndicatorRadioButton: {
        const QRectF box = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
        const double radius = box.height() / 2;
        if (option->state & State_On) {
            fillRounded(painter, box, radius, isEnabled(option) ? accent : pressedColor(palette));
            const double dot = box.height() * 0.3;
            fillRounded(painter, box.adjusted(dot, dot, -dot, -dot), radius, onAccent(palette));
        } else {
            fillRounded(painter, box, radius, isHovered(option) ? hoverColor(palette) : fieldColor(palette));
            strokeRounded(painter, box, radius, hasKeyboardFocus(option) ? accent : shade(palette, isEnabled(option) ? 0.36 : 0.18));
        }
        return;
    }
    case PE_IndicatorArrowDown:
    case PE_IndicatorArrowUp:
    case PE_IndicatorArrowLeft:
    case PE_IndicatorArrowRight: {
        const Qt::ArrowType direction = element == PE_IndicatorArrowDown ? Qt::DownArrow
            : element == PE_IndicatorArrowUp                             ? Qt::UpArrow
            : element == PE_IndicatorArrowLeft                           ? Qt::LeftArrow
                                                                         : Qt::RightArrow;
        QColor color = isAccented(widget) ? onAccent(palette) : dimmedTextColor(palette);
        if (!isEnabled(option)) {
            color = withAlpha(color, 0.4);
        }
        drawChevron(painter, rect, direction, color, qBound(2., qMin(rect.width(), rect.height()) / 2. - 1, 4.));
        return;
    }
    case PE_IndicatorBranch:
        if (option->state & State_Children) {
            const Qt::ArrowType closed = option->direction == Qt::RightToLeft ? Qt::LeftArrow : Qt::RightArrow;
            drawChevron(painter, rect, (option->state & State_Open) ? Qt::DownArrow : closed,
                        isHovered(option) ? palette.color(QPalette::Text) : dimmedTextColor(palette), 3.5);
        }
        return;
    case PE_IndicatorHeaderArrow: {
        const auto *header = qstyleoption_cast<const QStyleOptionHeader *>(option);
        if (header && header->sortIndicator != QStyleOptionHeader::None) {
            drawChevron(painter, rect, header->sortIndicator == QStyleOptionHeader::SortUp ? Qt::UpArrow : Qt::DownArrow, dimmedTextColor(palette), 3);
        }
        return;
    }
    case PE_PanelItemViewItem: {
        const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(option);
        if (item && item->backgroundBrush.style() != Qt::NoBrush) {
            painter->fillRect(rect, item->backgroundBrush);
        }
        const bool selected = option->state & State_Selected;
        if (!selected && !isHovered(option)) {
            return;
        }
        const QColor background = selected ? selectionColor(palette) : withAlpha(palette.color(QPalette::Text), 0.06);
        // The columns of a row look like one rounded shape
        PainterSaver saver(painter);
        QRectF shape = QRectF(rect).adjusted(2, 1, -2, -1);
        if (item && item->viewItemPosition != QStyleOptionViewItem::OnlyOne && item->viewItemPosition != QStyleOptionViewItem::Invalid) {
            painter->setClipRect(rect, Qt::IntersectClip);
            const bool first = item->viewItemPosition == QStyleOptionViewItem::Beginning;
            const bool last = item->viewItemPosition == QStyleOptionViewItem::End;
            shape.adjust(first ? 0 : -12, 0, last ? 0 : 12, 0);
        }
        fillRounded(painter, shape, 5, background);
        return;
    }
    case PE_PanelItemViewRow: {
        const auto *item = qstyleoption_cast<const QStyleOptionViewItem *>(option);
        // Selection is drawn by the items
        if (item && (item->features & QStyleOptionViewItem::Alternate)) {
            painter->fillRect(rect, palette.color(QPalette::AlternateBase));
        }
        return;
    }
    case PE_PanelMenu:
        fillRounded(painter, rect, widget && widget->testAttribute(Qt::WA_TranslucentBackground) ? 8 : 0, raisedColor(palette));
        return;
    case PE_FrameMenu:
        strokeRounded(painter, rect, widget && widget->testAttribute(Qt::WA_TranslucentBackground) ? 8 : 0, shade(palette, 0.18));
        return;
    case PE_PanelTipLabel:
        painter->fillRect(rect, palette.color(QPalette::ToolTipBase));
        strokeRounded(painter, rect, 0, shade(palette, 0.22));
        return;
    case PE_PanelStatusBar:
    case PE_PanelMenuBar:
        painter->fillRect(rect, canvasColor(palette));
        return;
    case PE_IndicatorToolBarSeparator: {
        const QColor line = shade(palette, 0.16);
        if (option->state & State_Horizontal) {
            const int height = qMin(18, rect.height() - 4);
            painter->fillRect(QRect(rect.center().x(), rect.center().y() - height / 2, 1, height), line);
        } else {
            painter->fillRect(QRect(rect.left() + 4, rect.center().y(), rect.width() - 8, 1), line);
        }
        return;
    }
    case PE_IndicatorTabClose: {
        if (isHovered(option)) {
            fillRounded(painter, rect, 4, hoverColor(palette));
        }
        PainterSaver saver(painter);
        painter->setPen(QPen(isHovered(option) ? palette.color(QPalette::WindowText) : dimmedTextColor(palette), 1.5, Qt::SolidLine, Qt::RoundCap));
        const QPointF center = QRectF(rect).center();
        painter->drawLine(center + QPointF(-3, -3), center + QPointF(3, 3));
        painter->drawLine(center + QPointF(-3, 3), center + QPointF(3, -3));
        return;
    }
    default:
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
}

void VernaStyle::drawTab(const QStyleOptionTab *option, QPainter *painter) const
{
    const QRectF shape = QRectF(option->rect).adjusted(2, 2, -2, -2);
    if (option->state & State_Selected) {
        fillRounded(painter, shape, ControlRadius, hoverColor(option->palette));
    } else if (isHovered(option)) {
        fillRounded(painter, shape, ControlRadius, fieldColor(option->palette));
    }
    if (hasKeyboardFocus(option)) {
        strokeRounded(painter, shape, ControlRadius, option->palette.color(QPalette::Highlight), 1.5);
    }
}

void VernaStyle::drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const
{
    const QPalette &palette = option->palette;
    const QRect &rect = option->rect;
    switch (element) {
    case CE_PushButtonBevel: {
        proxy()->drawPrimitive(PE_PanelButtonCommand, option, painter, widget);
        const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
        if (button && (button->features & QStyleOptionButton::HasMenu)) {
            const int size = proxy()->pixelMetric(PM_MenuButtonIndicator, option, widget);
            const QRect arrow = visualRect(option->direction, rect, QRect(rect.right() - size - 4, rect.top(), size, rect.height()));
            drawChevron(painter, arrow, Qt::DownArrow, dimmedTextColor(palette), 3.5);
        }
        return;
    }
    case CE_PushButtonLabel:
        if (const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option)) {
            QStyleOptionButton copy(*button);
            if (isAccented(widget) || ((copy.features & QStyleOptionButton::DefaultButton) && isEnabled(option))) {
                copy.palette.setColor(QPalette::ButtonText, onAccent(palette));
            }
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_ComboBoxLabel:
        // Do not cut off a long text in the middle of a letter
        if (const auto *box = qstyleoption_cast<const QStyleOptionComboBox *>(option); box && !box->editable) {
            QStyleOptionComboBox copy(*box);
            const int width = subControlRect(CC_ComboBox, box, SC_ComboBoxEditField, widget).width() - (box->currentIcon.isNull() ? 2 : box->iconSize.width() + 6);
            copy.currentText = box->fontMetrics.elidedText(box->currentText, Qt::ElideRight, width);
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_ToolButtonLabel:
        if (const auto *button = qstyleoption_cast<const QStyleOptionToolButton *>(option); button && isAccented(widget)) {
            QStyleOptionToolButton copy(*button);
            copy.palette.setColor(QPalette::ButtonText, onAccent(palette));
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_TabBarTabShape:
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            drawTab(tab, painter);
            return;
        }
        break;
    case CE_TabBarTabLabel:
        if (const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option)) {
            QStyleOptionTab copy(*tab);
            if (!(copy.state & State_Selected)) {
                copy.palette.setColor(QPalette::WindowText, isHovered(option) ? palette.color(QPalette::WindowText) : dimmedTextColor(palette));
            }
            copy.state &= ~State_HasFocus;
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_ProgressBarGroove:
        fillRounded(painter, rect, ControlRadius, fieldColor(palette));
        return;
    case CE_ProgressBarContents:
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option); bar && bar->maximum > bar->minimum) {
            const double ratio = qBound(0., double(qint64(bar->progress) - bar->minimum) / (qint64(bar->maximum) - bar->minimum), 1.);
            if (ratio <= 0) {
                return;
            }
            const bool horizontal = bar->state & State_Horizontal;
            const bool reversed = horizontal ? (bar->direction == Qt::RightToLeft) != bar->invertedAppearance : !bar->invertedAppearance;
            QRectF filled(rect);
            if (horizontal) {
                filled.setWidth(rect.width() * ratio);
                if (reversed) {
                    filled.moveRight(QRectF(rect).right());
                }
            } else {
                filled.setHeight(rect.height() * ratio);
                if (reversed) {
                    filled.moveBottom(QRectF(rect).bottom());
                }
            }
            PainterSaver saver(painter);
            QPainterPath path;
            path.addRoundedRect(rect, ControlRadius, ControlRadius);
            painter->setClipPath(path);
            // Text has to stay readable on both parts of the bar
            const QColor accent = palette.color(QPalette::Highlight);
            painter->fillRect(filled, bar->textVisible ? withAlpha(accent, 0.45) : accent);
            return;
        }
        break;
    case CE_ProgressBarLabel:
        if (const auto *bar = qstyleoption_cast<const QStyleOptionProgressBar *>(option)) {
            if (bar->textVisible && (bar->state & State_Horizontal)) {
                proxy()->drawItemText(painter, rect, Qt::AlignCenter | Qt::TextSingleLine, palette, isEnabled(option), bar->text, QPalette::WindowText);
                return;
            }
        }
        break;
    case CE_MenuItem:
        if (const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option)) {
            if (item->menuItemType == QStyleOptionMenuItem::Separator && item->text.isEmpty()) {
                painter->fillRect(QRect(rect.left() + 8, rect.center().y(), rect.width() - 16, 1), shade(palette, 0.16));
                return;
            }
            QStyleOptionMenuItem copy(*item);
            if ((copy.state & State_Selected) && isEnabled(option)) {
                fillRounded(painter, QRectF(rect).adjusted(1, 0, -1, 0), 5, selectionColor(palette));
            }
            copy.state &= ~State_Selected;
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_MenuEmptyArea:
        return;
    case CE_MenuBarEmptyArea:
        painter->fillRect(rect, canvasColor(palette));
        return;
    case CE_MenuBarItem:
        if (const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option)) {
            painter->fillRect(rect, canvasColor(palette));
            if ((item->state & State_Selected) && isEnabled(option)) {
                fillRounded(painter, QRectF(rect).adjusted(1, 2, -1, -2), 5, (item->state & State_Sunken) ? pressedColor(palette) : hoverColor(palette));
            }
            int flags = Qt::AlignCenter | Qt::TextShowMnemonic | Qt::TextDontClip | Qt::TextSingleLine;
            if (!proxy()->styleHint(SH_UnderlineShortcut, option, widget)) {
                flags |= Qt::TextHideMnemonic;
            }
            proxy()->drawItemText(painter, rect, flags, palette, isEnabled(option), item->text, QPalette::WindowText);
            return;
        }
        break;
    case CE_HeaderSection:
        painter->fillRect(rect, palette.color(QPalette::Window));
        if (isHovered(option)) {
            painter->fillRect(rect, withAlpha(palette.color(QPalette::WindowText), 0.05));
        }
        painter->fillRect(QRect(rect.left(), rect.bottom(), rect.width(), 1), lineColor(palette));
        return;
    case CE_HeaderEmptyArea:
        painter->fillRect(rect, palette.color(QPalette::Window));
        painter->fillRect(QRect(rect.left(), rect.bottom(), rect.width(), 1), lineColor(palette));
        return;
    case CE_HeaderLabel:
        if (const auto *header = qstyleoption_cast<const QStyleOptionHeader *>(option)) {
            QStyleOptionHeaderV2 copy;
            if (const auto *extended = qstyleoption_cast<const QStyleOptionHeaderV2 *>(option)) {
                copy = *extended;
            } else {
                static_cast<QStyleOptionHeader &>(copy) = *header;
            }
            copy.palette.setColor(QPalette::ButtonText, dimmedTextColor(palette));
            copy.state &= ~State_On;
            QProxyStyle::drawControl(element, &copy, painter, widget);
            return;
        }
        break;
    case CE_ShapedFrame:
        if (const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option)) {
            switch (frame->frameShape) {
            case QFrame::HLine:
                painter->fillRect(QRect(rect.left(), rect.center().y(), rect.width(), 1), lineColor(palette));
                return;
            case QFrame::VLine:
                painter->fillRect(QRect(rect.center().x(), rect.top(), 1, rect.height()), lineColor(palette));
                return;
            case QFrame::StyledPanel:
            case QFrame::Panel:
            case QFrame::Box:
            case QFrame::WinPanel:
                proxy()->drawPrimitive(PE_Frame, option, painter, widget);
                return;
            default:
                return;
            }
        }
        break;
    case CE_ToolBar:
        // Tool bars inside of a panel have the color of the panel
        if (widget && widget->parentWidget() && widget->parentWidget()->isWindow() && qobject_cast<const QMainWindow *>(widget->parentWidget())) {
            painter->fillRect(rect, canvasColor(palette));
        }
        return;
    case CE_Splitter:
        if (isHovered(option) || (option->state & State_Sunken)) {
            QRectF grip(rect);
            const bool vertical = option->state & State_Horizontal;
            const double length = qMin(48., vertical ? grip.height() : grip.width());
            grip = vertical ? QRectF(grip.center().x() - 1.5, grip.center().y() - length / 2, 3, length)
                            : QRectF(grip.center().x() - length / 2, grip.center().y() - 1.5, length, 3);
            fillRounded(painter, grip, 1.5, palette.color(QPalette::Highlight));
        }
        return;
    default:
        break;
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

void VernaStyle::drawScrollBar(const QStyleOptionSlider *option, QPainter *painter) const
{
    if (option->maximum <= option->minimum) {
        return;
    }
    const bool active = option->activeSubControls & SC_ScrollBarSlider;
    const bool pressed = active && (option->state & State_Sunken);
    // Thin until the mouse gets close
    const int margin = isHovered(option) || pressed ? 1 : 3;
    QRectF handle = proxy()->subControlRect(CC_ScrollBar, option, SC_ScrollBarSlider, nullptr);
    if (option->orientation == Qt::Horizontal) {
        handle.adjust(2, margin, -2, -margin);
    } else {
        handle.adjust(margin, 2, -margin, -2);
    }
    const double amount = pressed ? 0.5 : active && isHovered(option) ? 0.42 : 0.28;
    fillRounded(painter, handle, 5, shade(option->palette, amount));
}

void VernaStyle::drawSlider(const QStyleOptionSlider *option, QPainter *painter, const QWidget *widget) const
{
    if ((option->subControls & SC_SliderTickmarks) && option->tickPosition != QSlider::NoTicks) {
        QStyleOptionSlider ticks(*option);
        ticks.subControls = SC_SliderTickmarks;
        QProxyStyle::drawComplexControl(CC_Slider, &ticks, painter, widget);
    }
    const bool horizontal = option->orientation == Qt::Horizontal;
    const QRectF groove = proxy()->subControlRect(CC_Slider, option, SC_SliderGroove, widget);
    const QRectF handle = proxy()->subControlRect(CC_Slider, option, SC_SliderHandle, widget);
    const QPointF center = handle.center();
    if (option->subControls & SC_SliderGroove) {
        const QRectF track = horizontal ? QRectF(groove.left(), center.y() - 2, groove.width(), 4) : QRectF(center.x() - 2, groove.top(), 4, groove.height());
        fillRounded(painter, track, 2, pressedColor(option->palette));
        if (isEnabled(option)) {
            QRectF filled(track);
            if (horizontal && widget && widget->property("fillFromCenter").toBool()) {
                const double middle = track.center().x();
                filled.setLeft(qMin(middle, center.x()));
                filled.setRight(qMax(middle, center.x()));
            } else if (horizontal) {
                option->upsideDown ? filled.setLeft(center.x()) : filled.setRight(center.x());
            } else {
                option->upsideDown ? filled.setTop(center.y()) : filled.setBottom(center.y());
            }
            fillRounded(painter, filled, 2, option->palette.color(QPalette::Highlight));
        }
    }
    if (option->subControls & SC_SliderHandle) {
        const bool active = (option->activeSubControls & SC_SliderHandle) && (option->state & (State_Sunken | State_MouseOver));
        const double radius = active ? 7.5 : 6.5;
        const QColor color = isEnabled(option) ? shade(option->palette, active ? 1. : 0.9) : shade(option->palette, 0.35);
        fillRounded(painter, QRectF(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius), radius, color);
        if (hasKeyboardFocus(option)) {
            strokeRounded(painter, QRectF(center.x() - radius, center.y() - radius, 2 * radius, 2 * radius), radius, option->palette.color(QPalette::Highlight), 2);
        }
    }
}

void VernaStyle::drawComboBox(const QStyleOptionComboBox *option, QPainter *painter, const QWidget *widget) const
{
    if (option->frame) {
        drawField(painter, option, option->rect);
    } else if (isHovered(option)) {
        fillRounded(painter, option->rect, ControlRadius, hoverColor(option->palette));
    }
    if (option->subControls & SC_ComboBoxArrow) {
        const QRect arrow = proxy()->subControlRect(CC_ComboBox, option, SC_ComboBoxArrow, widget);
        QColor color = dimmedTextColor(option->palette);
        if (!isEnabled(option)) {
            color = withAlpha(color, 0.4);
        }
        drawChevron(painter, arrow, Qt::DownArrow, color, 3.5);
    }
}

void VernaStyle::drawSpinBox(const QStyleOptionSpinBox *option, QPainter *painter, const QWidget *widget) const
{
    if (option->frame) {
        drawField(painter, option, option->rect);
    }
    if (option->buttonSymbols == QAbstractSpinBox::NoButtons) {
        return;
    }
    for (const SubControl button : {SC_SpinBoxUp, SC_SpinBoxDown}) {
        if (!(option->subControls & button)) {
            continue;
        }
        const bool up = button == SC_SpinBoxUp;
        const QRect area = proxy()->subControlRect(CC_SpinBox, option, button, widget);
        const bool usable = isEnabled(option) && (option->stepEnabled & (up ? QAbstractSpinBox::StepUpEnabled : QAbstractSpinBox::StepDownEnabled));
        const bool active = usable && (option->activeSubControls & button) && (option->state & (State_MouseOver | State_Sunken));
        QColor color = active ? option->palette.color(QPalette::WindowText) : dimmedTextColor(option->palette);
        if (!usable) {
            color = withAlpha(color, 0.35);
        }
        drawChevron(painter, area, up ? Qt::UpArrow : Qt::DownArrow, color, 3);
    }
}

void VernaStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget) const
{
    switch (control) {
    case CC_ScrollBar:
        if (const auto *slider = qstyleoption_cast<const QStyleOptionSlider *>(option)) {
            drawScrollBar(slider, painter);
            return;
        }
        break;
    case CC_Slider:
        if (const auto *slider = qstyleoption_cast<const QStyleOptionSlider *>(option)) {
            drawSlider(slider, painter, widget);
            return;
        }
        break;
    case CC_ComboBox:
        if (const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(option)) {
            drawComboBox(combo, painter, widget);
            return;
        }
        break;
    case CC_SpinBox:
        if (const auto *spin = qstyleoption_cast<const QStyleOptionSpinBox *>(option)) {
            drawSpinBox(spin, painter, widget);
            return;
        }
        break;
    case CC_ToolButton:
        if (const auto *button = qstyleoption_cast<const QStyleOptionToolButton *>(option);
            button && button->toolButtonStyle == Qt::ToolButtonIconOnly && !(button->features & QStyleOptionToolButton::MenuButtonPopup) &&
            (button->features & QStyleOptionToolButton::HasMenu)) {
            // The arrow would be on top of the icon
            QStyleOptionToolButton plain(*button);
            plain.features &= ~QStyleOptionToolButton::HasMenu;
            drawComplexControl(control, &plain, painter, widget);
            return;
        }
        if (isAccented(widget) && (option->state & State_AutoRaise)) {
            // Flat buttons only get a background under the mouse, this one is always filled
            QStyleOptionComplex background(*option);
            background.state &= ~State_AutoRaise;
            proxy()->drawPrimitive(PE_PanelButtonTool, &background, painter, widget);
        }
        break;
    default:
        break;
    }
    QProxyStyle::drawComplexControl(control, option, painter, widget);
}

QRect VernaStyle::subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl, const QWidget *widget) const
{
    if (control == CC_ScrollBar) {
        const auto *bar = qstyleoption_cast<const QStyleOptionSlider *>(option);
        if (!bar) {
            return QRect();
        }
        // No arrow buttons, only a handle
        const QRect &rect = bar->rect;
        const bool horizontal = bar->orientation == Qt::Horizontal;
        const int length = horizontal ? rect.width() : rect.height();
        const qint64 range = qint64(bar->maximum) - bar->minimum;
        int handle = length;
        if (range > 0) {
            handle = int(qint64(length) * bar->pageStep / (range + bar->pageStep));
            handle = qBound(qMin(length, proxy()->pixelMetric(PM_ScrollBarSliderMin, option, widget)), handle, length);
        }
        const int position = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition, length - handle, bar->upsideDown);
        QRect result;
        switch (subControl) {
        case SC_ScrollBarSlider:
            result = horizontal ? QRect(position, 0, handle, rect.height()) : QRect(0, position, rect.width(), handle);
            break;
        case SC_ScrollBarGroove:
            result = QRect(QPoint(0, 0), rect.size());
            break;
        case SC_ScrollBarSubPage:
            result = horizontal ? QRect(0, 0, position, rect.height()) : QRect(0, 0, rect.width(), position);
            break;
        case SC_ScrollBarAddPage:
            result = horizontal ? QRect(position + handle, 0, length - position - handle, rect.height())
                                : QRect(0, position + handle, rect.width(), length - position - handle);
            break;
        default:
            return QRect();
        }
        return visualRect(bar->direction, rect, result.translated(rect.topLeft()));
    }
    QRect result = QProxyStyle::subControlRect(control, option, subControl, widget);
    const auto *combo = qstyleoption_cast<const QStyleOptionComboBox *>(option);
    const auto *spin = qstyleoption_cast<const QStyleOptionSpinBox *>(option);
    if ((combo && combo->frame && subControl == SC_ComboBoxEditField) || (spin && spin->frame && subControl == SC_SpinBoxEditField)) {
        // Keep the text away from the rounded border
        option->direction == Qt::RightToLeft ? result.adjust(0, 0, -FieldPadding, 0) : result.adjust(FieldPadding, 0, 0, 0);
    }
    return result;
}

QRect VernaStyle::subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget) const
{
    QRect result = QProxyStyle::subElementRect(element, option, widget);
    if (element == SE_LineEditContents) {
        const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option);
        if (frame && frame->lineWidth > 0) {
            result.adjust(FieldPadding, 0, -FieldPadding, 0);
        }
    }
    return result;
}

QSize VernaStyle::sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size, const QWidget *widget) const
{
    QSize result = QProxyStyle::sizeFromContents(type, option, size, widget);
    constexpr int ControlHeight = 28;
    switch (type) {
    case CT_PushButton: {
        const auto *button = qstyleoption_cast<const QStyleOptionButton *>(option);
        if (button && !button->text.isEmpty()) {
            result.rwidth() += 8;
        }
        result.setHeight(qMax(result.height(), ControlHeight));
        break;
    }
    case CT_ComboBox:
    case CT_SpinBox:
        result.rwidth() += FieldPadding;
        result.setHeight(qMax(result.height(), ControlHeight));
        break;
    case CT_LineEdit:
        if (const auto *frame = qstyleoption_cast<const QStyleOptionFrame *>(option); frame && frame->lineWidth > 0) {
            result.rwidth() += 2 * FieldPadding;
            result.setHeight(qMax(result.height(), ControlHeight));
        }
        break;
    case CT_ItemViewItem:
        result.setHeight(qMax(result.height(), 24));
        break;
    case CT_MenuItem:
        if (const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option)) {
            if (item->menuItemType == QStyleOptionMenuItem::Separator) {
                if (item->text.isEmpty()) {
                    result.setHeight(9);
                }
            } else {
                result.setHeight(qMax(result.height() + 2, 26));
                result.rwidth() += 8;
            }
        }
        break;
    case CT_MenuBarItem:
        result += QSize(4, 6);
        break;
    case CT_HeaderSection:
        result.setHeight(qMax(result.height(), 26));
        break;
    default:
        break;
    }
    return result;
}

int VernaStyle::pixelMetric(PixelMetric metric, const QStyleOption *option, const QWidget *widget) const
{
    switch (metric) {
    case PM_ScrollBarExtent:
        return 12;
    case PM_ScrollBarSliderMin:
        return 32;
    case PM_ScrollView_ScrollBarSpacing:
    case PM_ScrollView_ScrollBarOverlap:
        return 0;
    case PM_SliderThickness:
    case PM_SliderControlThickness:
    case PM_SliderLength:
        return 16;
    case PM_IndicatorWidth:
        return isSwitch(widget) ? 36 : 16;
    case PM_IndicatorHeight:
        return isSwitch(widget) ? 20 : 16;
    case PM_ExclusiveIndicatorWidth:
    case PM_ExclusiveIndicatorHeight:
        return 16;
    case PM_CheckBoxLabelSpacing:
    case PM_RadioButtonLabelSpacing:
        return 8;
    case PM_MenuHMargin:
    case PM_MenuVMargin:
        return 4;
    case PM_MenuPanelWidth:
        return 1;
    case PM_ToolBarItemSpacing:
        return 2;
    case PM_ToolBarItemMargin:
        return 3;
    case PM_ToolBarFrameWidth:
        return 0;
    case PM_ToolBarSeparatorExtent:
        return 11;
    case PM_SplitterWidth:
        return 6;
    case PM_TabBarTabHSpace:
        return 24;
    case PM_TabBarTabVSpace:
        return 14;
    case PM_TabBarTabOverlap:
    case PM_TabBarBaseOverlap:
    case PM_TabBarBaseHeight:
    case PM_TabBarTabShiftHorizontal:
    case PM_TabBarTabShiftVertical:
        return 0;
    case PM_ButtonShiftHorizontal:
    case PM_ButtonShiftVertical:
        return 0;
    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

int VernaStyle::styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *returnData) const
{
    switch (hint) {
    case SH_UnderlineShortcut:
    case SH_EtchDisabledText:
    case SH_DitherDisabledText:
    case SH_ComboBox_Popup:
    case SH_DialogButtonBox_ButtonsHaveIcons:
    case SH_ScrollView_FrameOnlyAroundContents:
        return 0;
    case SH_ItemView_ShowDecorationSelected:
        return 1;
    case SH_Slider_AbsoluteSetButtons:
        return Qt::LeftButton;
    case SH_Slider_PageSetButtons:
        return Qt::NoButton;
    default:
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }
}

QStyle *VernaStylePlugin::create(const QString &key)
{
    return key.compare(QLatin1String("Verna"), Qt::CaseInsensitive) == 0 ? new VernaStyle : nullptr;
}

#include "moc_vernastyle.cpp"
