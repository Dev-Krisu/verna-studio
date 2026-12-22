/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "layouts/topbar.h"
#include "style/vernastyle.h"

#include <KAcceleratorManager>

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QResizeEvent>

namespace {
constexpr int BarHeight = 46;
}

TopBar::TopBar(QWidget *parent)
    : QWidget(parent)
    , m_left(new QHBoxLayout)
    , m_center(new QHBoxLayout)
    , m_right(new QHBoxLayout)
    , m_project(new QLabel(this))
{
    setFixedHeight(BarHeight);
    // The labels are painted as they are, without marks for keyboard accelerators
    KAcceleratorManager::setNoAccel(this);
    m_project->setTextFormat(Qt::RichText);
    // The label is elided by hand and must not push the tabs away from the middle
    m_project->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_left->setSpacing(2);
    m_left->addWidget(m_project, 1);
    m_right->setSpacing(6);
    m_right->addStretch(1);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->setSpacing(12);
    // Same stretch on both sides, so that the tabs are in the middle of the window
    layout->addLayout(m_left, 1);
    layout->addLayout(m_center);
    layout->addLayout(m_right, 1);
}

void TopBar::addLeft(QWidget *widget)
{
    m_left->insertWidget(m_left->count() - 1, widget, 0, Qt::AlignVCenter);
}

void TopBar::setCenter(QWidget *widget)
{
    m_center->addWidget(widget, 0, Qt::AlignVCenter);
}

void TopBar::addRight(QWidget *widget)
{
    m_right->addWidget(widget, 0, Qt::AlignVCenter);
}

void TopBar::setProject(const QString &windowTitle)
{
    // "project name / profile — application"
    QString title = windowTitle.section(QStringLiteral(" — "), 0, 0);
    title.remove(QLatin1String("[*]"));
    m_name = title.section(QStringLiteral(" / "), 0, 0).trimmed();
    m_details = title.section(QStringLiteral(" / "), 1).trimmed();
    updateProjectLabel();
}

void TopBar::updateProjectLabel()
{
    constexpr int Margin = 12;
    const int available = m_project->width() - Margin - 4;
    const QFontMetrics metrics = m_project->fontMetrics();
    const QString name = metrics.elidedText(m_name, Qt::ElideMiddle, qMax(0, available));
    QString text = QStringLiteral("<span>%1</span>").arg(name.toHtmlEscaped());
    const int left = available - metrics.horizontalAdvance(name) - 10;
    if (!m_details.isEmpty() && metrics.horizontalAdvance(m_details) <= left) {
        text += QStringLiteral("<span style=\"color:%1\">&nbsp;&nbsp;%2</span>").arg(VernaStyle::dimmedTextColor(palette()).name(), m_details.toHtmlEscaped());
    }
    m_project->setIndent(Margin);
    m_project->setText(text);
    m_project->setToolTip(m_details.isEmpty() ? m_name : QStringLiteral("%1\n%2").arg(m_name, m_details));
}

void TopBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    // The size of the label is only known once the layout is applied
    layout()->activate();
    updateProjectLabel();
}

void TopBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), VernaStyle::canvasColor(palette()));
}
