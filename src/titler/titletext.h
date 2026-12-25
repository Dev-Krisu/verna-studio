/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QColor>
#include <QFont>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QString>
#include <optional>

class QPainter;

/** @class TitleText
    @brief A title that is only one text, with an outline, a shadow and a background.

    It is stored as an ordinary title clip, and the title editor can open it. All sizes are in pixels of the title, which is larger than the frame of the project:
    this way the text stays sharp when the clip is scaled up.
 */
class TitleText
{
public:
    /** @brief The size of a new title compared to the frame of the project */
    static constexpr int Oversize = 2;
    /** @brief The strongest shadow, compared to a text with the height 1 */
    static constexpr double LongestShadow = 0.2;

    struct Shadow
    {
        QColor color{Qt::black};
        /** Nothing is drawn if both are 0 */
        int blur{0};
        int distance{0};
    };

    QSize frame;
    /** The middle of the text, in the title */
    QPointF center;
    QString text;
    QString family;
    int size{100};
    int weight{QFont::Bold};
    bool italic{false};
    /** Matters for several lines: left, right or centered */
    Qt::Alignment alignment{Qt::AlignHCenter};
    int letterSpacing{0};
    int lineSpacing{0};
    QColor color{Qt::white};
    QColor outlineColor{Qt::black};
    int outline{0};
    Shadow shadow;
    QColor backgroundColor{Qt::transparent};
    int cornerRadius{0};

    /** @brief Read a title
     *  @return nothing if there is more in it than this class knows, like pictures, several texts or different fonts
     */
    static std::optional<TitleText> fromXml(const QString &xml);

    /** @param previous the title that is changed. What this class does not know, for example an animation of the letters, is kept */
    QString toXml(const QString &previous = QString()) const;

    /** @brief The text and its background, in the title */
    QRectF box() const;

    bool hasBackground() const { return backgroundColor.alpha() > 0; }
    /** @brief A name for the clip */
    QString name() const;

    /** @brief The text in the middle of a picture, as large as possible */
    QImage picture(const QSize &pictureSize) const;

private:
    QFont font() const;
    /** @brief The text with line breaks where it does not fit into the frame */
    QStringList lines() const;
    QSizeF textSize() const;
    /** @brief The free space between the text and the edge of its background */
    QSizeF padding() const;
    /** @brief The same as MLT does, with the text around the point (0,0) */
    void paint(QPainter &painter) const;
};
