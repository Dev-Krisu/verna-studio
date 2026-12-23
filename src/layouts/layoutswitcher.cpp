/*
SPDX-FileCopyrightText: 2012 Jean-Baptiste Mardelle <jb@kdenlive.org>
SPDX-FileCopyrightText: 2014 Till Theato <root@ttill.de>
SPDX-FileCopyrightText: 2020 Julius Künzel <julius.kuenzel@kde.org>
SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlive_debug.h"
#include "layouts/layoutswitcher.h"
#include "style/vernastyle.h"

#include <QObject>
#include <QPainter>

namespace {
/** @brief One tab of the switcher, the selected one is a raised pill. */
class SegmentButton : public QAbstractButton
{
public:
    explicit SegmentButton(const QString &label, QWidget *parent)
        : QAbstractButton(parent)
    {
        setText(label);
        setAccessibleName(label);
        setCheckable(true);
        // Only reached with the Tab key, so the focus is always worth showing
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(fontMetrics().horizontalAdvance(text()) + 32, fontMetrics().height() + 10); }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF shape = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        if (isChecked()) {
            p.setPen(Qt::NoPen);
            p.setBrush(VernaStyle::pressedColor(palette()));
            p.drawRoundedRect(shape, 6, 6);
        }
        if (hasFocus()) {
            p.setPen(palette().color(QPalette::Highlight));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(shape, 6, 6);
        }
        p.setPen(isChecked() || underMouse() ? palette().color(QPalette::WindowText) : VernaStyle::dimmedTextColor(palette()));
        p.drawText(rect(), Qt::AlignCenter, text());
    }
};
} // namespace

LayoutSwitcher::LayoutSwitcher(QWidget *parent)
    : QWidget(parent)
    , m_buttonGroup(new QButtonGroup(this))
    , m_layout(new QHBoxLayout)
{
    m_layout->setSpacing(2);
    m_layout->setContentsMargins(3, 3, 3, 3);
    setLayout(m_layout);
    m_buttonGroup->setExclusive(true);
    connect(m_buttonGroup, QOverload<QAbstractButton *>::of(&QButtonGroup::buttonClicked), this, &LayoutSwitcher::buttonClicked);
}

void LayoutSwitcher::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(palette().color(QPalette::Window));
    p.drawRoundedRect(rect(), 9, 9);
}

void LayoutSwitcher::buttonClicked(QAbstractButton *button)
{
    if (button) {
        m_currentLayoutId = button->property("layoutid").toString();
        qCDebug(KDENLIVE_LOG) << "LAYOUT BUTTON CLICKES: " << m_currentLayoutId;
        Q_EMIT layoutSelected(m_currentLayoutId);
    }
}

void LayoutSwitcher::setLayouts(const QList<QPair<QString, QString>> &layouts, const QString &currentLayout)
{
    // Remove old buttons
    while (QLayoutItem *item = m_layout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            m_buttonGroup->removeButton(qobject_cast<QAbstractButton *>(w));
            delete w;
        }
        delete item;
    }
    // Add new buttons
    for (const auto &pair : layouts) {
        const QString &internalId = pair.first;
        const QString &label = pair.second;
        auto *btn = new SegmentButton(label, this);
        btn->setProperty("layoutid", internalId);
        m_buttonGroup->addButton(btn);
        m_layout->addWidget(btn);
        if (!currentLayout.isEmpty() && internalId == currentLayout) {
            btn->setChecked(true);
            m_currentLayoutId = internalId;
        }
    }
}

QString LayoutSwitcher::currentLayout() const
{
    QAbstractButton *checked = m_buttonGroup->checkedButton();
    if (checked) {
        return checked->property("layoutid").toString();
    }
    return QString();
}

void LayoutSwitcher::setCurrentLayout(const QString &layoutId)
{
    const QList<QAbstractButton *> buttons = m_buttonGroup->buttons();
    for (QAbstractButton *btn : buttons) {
        if (btn->property("layoutid").toString() == layoutId) {
            QSignalBlocker blocker(m_buttonGroup);
            btn->setChecked(true);
            m_currentLayoutId = layoutId;
            break;
        }
    }
}
