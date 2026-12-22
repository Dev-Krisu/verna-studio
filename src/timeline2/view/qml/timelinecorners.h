/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#pragma once

#include <QColor>
#include <QQuickItem>

/** @class TimelineCorners
    @brief Makes the item below look rounded, by painting its corners in the color of the background.

    Masking the thumbnails and waveforms of each clip would need one offscreen texture per clip. These corners are a few
    triangles instead, which the scene graph draws together for all clips.
 */
class TimelineCorners : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QColor color MEMBER m_color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qreal radius MEMBER m_radius WRITE setRadius NOTIFY radiusChanged)
    /** Set to false to keep the left corners square */
    Q_PROPERTY(bool roundLeft MEMBER m_roundLeft WRITE setRoundLeft NOTIFY roundLeftChanged)

public:
    explicit TimelineCorners(QQuickItem *parent = nullptr);
    void setColor(const QColor &color);
    void setRadius(qreal radius);
    void setRoundLeft(bool round);

protected:
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    QColor m_color;
    qreal m_radius{6};
    bool m_roundLeft{true};

Q_SIGNALS:
    void colorChanged();
    void radiusChanged();
    void roundLeftChanged();
};
