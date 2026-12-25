/*
    SPDX-FileCopyrightText: 2015-2016 Meltytech LLC
    SPDX-FileCopyrightText: 2019 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "timelineplayhead.h"
#include <QPainter>
#include <QPainterPath>

TimelinePlayhead::TimelinePlayhead(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    connect(this, &TimelinePlayhead::colorChanged, this, [&](const QColor &) { update(); });
}

void TimelinePlayhead::paint(QPainter *painter)
{
    painter->setRenderHint(QPainter::Antialiasing);
    const qreal w = width();
    const qreal h = height();
    const qreal corner = qMin(2.0, h * 0.18);
    const qreal tip = qMin(2.5, h * 0.22);
    QPainterPath path;
    path.moveTo(corner, 0);
    path.lineTo(w - corner, 0);
    path.quadTo(QPointF(w, 0), QPointF(w - corner * 1.5, corner * 1.5));
    path.lineTo(w / 2.0 + tip, h - tip);
    path.quadTo(QPointF(w / 2.0, h), QPointF(w / 2.0 - tip, h - tip));
    path.lineTo(corner * 1.5, corner * 1.5);
    path.quadTo(QPointF(0, 0), QPointF(corner, 0));
    painter->fillPath(path, m_color);
}
