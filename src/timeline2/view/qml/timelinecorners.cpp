/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "timelinecorners.h"

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <QtMath>

namespace {
/** Number of straight parts in each quarter circle */
constexpr int Segments = 6;
/** A triangle to the corner and two for the soft edge, for each part */
constexpr int VerticesPerCorner = Segments * 9;
} // namespace

TimelineCorners::TimelineCorners(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void TimelineCorners::setColor(const QColor &color)
{
    if (m_color != color) {
        m_color = color;
        update();
        Q_EMIT colorChanged();
    }
}

void TimelineCorners::setRadius(qreal radius)
{
    if (!qFuzzyCompare(m_radius + 1, radius + 1)) {
        m_radius = radius;
        update();
        Q_EMIT radiusChanged();
    }
}

void TimelineCorners::setRoundLeft(bool round)
{
    if (m_roundLeft != round) {
        m_roundLeft = round;
        update();
        Q_EMIT roundLeftChanged();
    }
}

void TimelineCorners::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        update();
    }
}

QSGNode *TimelineCorners::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    const qreal radius = qMin(m_radius, qMin(width(), height()) / 2);
    if (radius < 1 || m_color.alpha() == 0) {
        delete oldNode;
        return nullptr;
    }
    const int corners = m_roundLeft ? 4 : 2;
    const int count = corners * VerticesPerCorner;
    auto *node = static_cast<QSGGeometryNode *>(oldNode);
    if (node == nullptr) {
        node = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), count);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        auto *material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial);
    } else if (node->geometry()->vertexCount() != count) {
        node->geometry()->allocate(count);
    }

    // Vertex colors use premultiplied alpha
    const uchar alpha = uchar(m_color.alpha());
    const uchar red = uchar(qRound(m_color.red() * m_color.alphaF()));
    const uchar green = uchar(qRound(m_color.green() * m_color.alphaF()));
    const uchar blue = uchar(qRound(m_color.blue() * m_color.alphaF()));
    QSGGeometry::ColoredPoint2D *vertex = node->geometry()->vertexDataAsColoredPoint2D();
    auto solid = [&](const QPointF &p) { (vertex++)->set(float(p.x()), float(p.y()), red, green, blue, alpha); };
    auto clear = [&](const QPointF &p) { (vertex++)->set(float(p.x()), float(p.y()), 0, 0, 0, 0); };

    for (int corner = 0; corner < corners; ++corner) {
        const bool right = corner < 2;
        const bool bottom = corner % 2 == 1;
        const QPointF edge(right ? width() : 0, bottom ? height() : 0);
        const QPointF center(right ? width() - radius : radius, bottom ? height() - radius : radius);
        const qreal sx = right ? 1 : -1;
        const qreal sy = bottom ? 1 : -1;
        auto arc = [&](int step, qreal r) {
            const qreal angle = M_PI_2 * step / Segments;
            // The soft edge must not leave the item
            return QPointF(center.x() + sx * qMin(radius, r * qCos(angle)), center.y() + sy * qMin(radius, r * qSin(angle)));
        };
        for (int i = 0; i < Segments; ++i) {
            const QPointF outer1 = arc(i, radius + 0.5);
            const QPointF outer2 = arc(i + 1, radius + 0.5);
            const QPointF inner1 = arc(i, radius - 0.5);
            const QPointF inner2 = arc(i + 1, radius - 0.5);
            solid(edge);
            solid(outer1);
            solid(outer2);
            solid(outer1);
            clear(inner1);
            solid(outer2);
            solid(outer2);
            clear(inner1);
            clear(inner2);
        }
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
