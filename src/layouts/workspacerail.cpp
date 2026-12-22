/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "layouts/workspacerail.h"

#include <KLocalizedString>

#include <QMenu>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
constexpr int RailWidth = 68;
constexpr int CompactRailWidth = 40;
constexpr int IconSize = 22;

/** Flat button whose checked state is a tinted background and an accent line on the window edge. */
class RailButton : public QToolButton
{
public:
    RailButton(Qt::Edge edge, QWidget *parent)
        : QToolButton(parent)
        , m_edge(edge)
    {
        setFocusPolicy(Qt::TabFocus);
        setIconSize(QSize(IconSize, IconSize));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        QFont f = font();
        if (f.pointSizeF() > 0) {
            f.setPointSizeF(qMax(7.0, f.pointSizeF() * 0.8));
        }
        setFont(f);
    }

    void setCompact(bool compact)
    {
        m_compact = compact;
        updateGeometry();
        update();
    }

    QSize sizeHint() const override
    {
        return m_compact ? QSize(CompactRailWidth, 40) : QSize(RailWidth, IconSize + fontMetrics().height() + 18);
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor accent = palette().color(QPalette::Highlight);
        const bool active = isChecked();
        if (active || underMouse() || isDown() || hasFocus()) {
            QColor background = active ? accent : palette().color(QPalette::WindowText);
            background.setAlphaF(active ? 0.18 : 0.08);
            p.setPen(Qt::NoPen);
            p.setBrush(background);
            p.drawRoundedRect(QRectF(rect()).adjusted(4, 2, -4, -2), 5, 5);
        }
        if (active) {
            const int x = m_edge == Qt::LeftEdge ? 0 : width() - 3;
            p.setPen(Qt::NoPen);
            p.setBrush(accent);
            p.drawRoundedRect(QRectF(x, 8, 3, height() - 16), 1.5, 1.5);
        }
        const int top = m_compact ? (height() - IconSize) / 2 : 7;
        icon().paint(&p, QRect((width() - IconSize) / 2, top, IconSize, IconSize), Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
        if (!m_compact) {
            QColor textColor = palette().color(QPalette::WindowText);
            textColor.setAlphaF(active ? 1. : 0.75);
            p.setPen(textColor);
            const QRect textRect(2, top + IconSize + 3, width() - 4, fontMetrics().height());
            p.drawText(textRect, Qt::AlignCenter, fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
        }
    }

private:
    Qt::Edge m_edge;
    bool m_compact{false};
};
} // namespace

WorkspaceRail::WorkspaceRail(Qt::Edge edge, QWidget *parent)
    : QWidget(parent)
    , m_edge(edge)
    , m_buttons(new QVBoxLayout)
    , m_footer(new QVBoxLayout)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 4);
    layout->setSpacing(0);
    m_buttons->setSpacing(2);
    m_footer->setSpacing(2);
    layout->addLayout(m_buttons);
    layout->addStretch();
    layout->addLayout(m_footer);
    setFixedWidth(RailWidth);
}

QToolButton *WorkspaceRail::createButton(const QString &label, const QString &toolTip, const QIcon &icon)
{
    auto *button = new RailButton(m_edge, this);
    button->setText(label);
    button->setToolTip(toolTip);
    button->setAccessibleName(toolTip);
    button->setIcon(icon);
    button->setCompact(m_compact);
    return button;
}

QToolButton *WorkspaceRail::addFooterButton()
{
    QToolButton *button = createButton(QString(), QString(), QIcon());
    m_footer->addWidget(button);
    return button;
}

void WorkspaceRail::setItems(const QList<Item> &items, const QList<Item> &others, const QString &current)
{
    while (QLayoutItem *item = m_buttons->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            // We might be called from the click handler of this very button
            w->hide();
            w->deleteLater();
        }
        delete item;
    }
    for (const Item &item : items) {
        QToolButton *button = createButton(item.label, item.toolTip, item.icon);
        button->setObjectName(QStringLiteral("rail_") + item.id);
        button->setCheckable(true);
        button->setChecked(item.id == current);
        connect(button, &QToolButton::clicked, this, [this, id = item.id]() { Q_EMIT clicked(id); });
        m_buttons->addWidget(button);
        button->show();
    }
    if (!others.isEmpty()) {
        const QString label = i18nc("@action:button Opens the list of less used panels", "More");
        QToolButton *button = createButton(label, i18nc("@info:tooltip", "More panels"), QIcon::fromTheme(QStringLiteral("view-more-symbolic")));
        auto *menu = new QMenu(button);
        for (const Item &item : others) {
            connect(menu->addAction(item.icon, item.toolTip), &QAction::triggered, this, [this, id = item.id]() { Q_EMIT clicked(id); });
        }
        connect(button, &QToolButton::clicked, menu, [this, button, menu]() {
            const int x = m_edge == Qt::LeftEdge ? button->width() : -menu->sizeHint().width();
            menu->popup(button->mapToGlobal(QPoint(x, 0)));
        });
        m_buttons->addWidget(button);
        button->show();
    }
}

void WorkspaceRail::setCompact(bool compact)
{
    m_compact = compact;
    setFixedWidth(compact ? CompactRailWidth : RailWidth);
    const auto buttons = findChildren<QToolButton *>(Qt::FindDirectChildrenOnly);
    for (QToolButton *button : buttons) {
        static_cast<RailButton *>(button)->setCompact(compact);
    }
}

void WorkspaceRail::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), palette().color(QPalette::Window));
    // Separate the rail from the panel next to it
    QColor line = palette().color(QPalette::WindowText);
    line.setAlphaF(0.12);
    p.fillRect(QRect(m_edge == Qt::LeftEdge ? width() - 1 : 0, 0, 1, height()), line);
}
