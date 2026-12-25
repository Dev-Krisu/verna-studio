/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "titletext.h"

#include <KLocalizedString>
#include <QDomDocument>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>
#include <cmath>

namespace {

/** The text as it was typed. The title itself contains the line breaks that were added */
const QString TypedText = QStringLiteral("verna-text");
const QString BackgroundMark = QStringLiteral("verna-background");
/** The part of the frame that a line can use */
constexpr double WidestLine = 0.92;

QString toString(const QColor &color)
{
    return QStringLiteral("%1,%2,%3,%4").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
}

QColor toColor(const QString &text)
{
    const QStringList values = text.split(QLatin1Char(','));
    if (values.size() < 4) {
        return {};
    }
    return {values.at(0).toInt(), values.at(1).toInt(), values.at(2).toInt(), values.at(3).toInt()};
}

/** Different formats inside of the text can't be shown in simple settings */
bool isUniform(const QDomElement &content)
{
    const QDomElement richText = content.firstChildElement(QStringLiteral("richtext"));
    if (richText.isNull()) {
        return true;
    }
    QTextDocument document;
    document.setHtml(richText.text());
    std::optional<QTextCharFormat> first;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            if (!first) {
                first = it.fragment().charFormat();
            } else if (it.fragment().charFormat() != *first) {
                return false;
            }
        }
    }
    return true;
}

bool isMoved(const QDomElement &item)
{
    const QString transform = item.firstChildElement(QStringLiteral("position")).firstChildElement(QStringLiteral("transform")).text();
    return !transform.isEmpty() && transform != QLatin1String("1,0,0,0,1,0,0,0,1");
}

struct Items
{
    QDomElement text;
    QDomElement background;
};

/** Find the text and what is behind it. The text is null if there is something else in the title */
Items findItems(const QDomElement &title)
{
    Items items;
    for (QDomElement item = title.firstChildElement(QStringLiteral("item")); !item.isNull(); item = item.nextSiblingElement(QStringLiteral("item"))) {
        const QString type = item.attribute(QStringLiteral("type"));
        if (isMoved(item)) {
            return {};
        }
        if (type == QLatin1String("QGraphicsTextItem") && items.text.isNull()) {
            items.text = item;
        } else if (type == QLatin1String("QGraphicsRectItem") && items.background.isNull()) {
            items.background = item;
        } else {
            return {};
        }
    }
    if (!items.background.isNull() && items.background.attribute(QStringLiteral("z-index")).toInt() > items.text.attribute(QStringLiteral("z-index")).toInt()) {
        return {};
    }
    return items;
}

QDomElement addItem(QDomDocument &document, QDomElement &title, const QString &type, const QDomElement &before = {})
{
    QDomElement item = document.createElement(QStringLiteral("item"));
    item.setAttribute(QStringLiteral("type"), type);
    QDomElement position = document.createElement(QStringLiteral("position"));
    QDomElement transform = document.createElement(QStringLiteral("transform"));
    transform.appendChild(document.createTextNode(QStringLiteral("1,0,0,0,1,0,0,0,1")));
    position.appendChild(transform);
    item.appendChild(position);
    item.appendChild(document.createElement(QStringLiteral("content")));
    title.insertBefore(item, before.isNull() ? title.firstChild() : QDomNode(before));
    return item;
}

void setPosition(QDomElement item, const QPointF &position)
{
    QDomElement element = item.firstChildElement(QStringLiteral("position"));
    element.setAttribute(QStringLiteral("x"), QString::number(position.x()));
    element.setAttribute(QStringLiteral("y"), QString::number(position.y()));
}

QString newTitle(const QSize &frame)
{
    const QString rect = QStringLiteral("0,0,%1,%2").arg(frame.width()).arg(frame.height());
    return QStringLiteral("<kdenlivetitle LC_NUMERIC=\"C\" width=\"%1\" height=\"%2\"><startviewport rect=\"%3\"/><endviewport rect=\"%3\"/>"
                          "<background color=\"0,0,0,0\"/></kdenlivetitle>")
        .arg(frame.width())
        .arg(frame.height())
        .arg(rect);
}

QImage blurred(const QImage &image, int radius)
{
    const int factor = std::max(1, radius);
    return image.scaled(image.size() / factor, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

} // namespace

std::optional<TitleText> TitleText::fromXml(const QString &xml)
{
    QDomDocument document;
    if (xml.isEmpty() || !document.setContent(xml)) {
        return {};
    }
    const QDomElement title = document.documentElement();
    TitleText result;
    result.frame = QSize(title.attribute(QStringLiteral("width")).toInt(), title.attribute(QStringLiteral("height")).toInt());
    // A visible background fills the frame, and different viewports are an animation
    const QColor fill = toColor(title.firstChildElement(QStringLiteral("background")).attribute(QStringLiteral("color")));
    const QString start = title.firstChildElement(QStringLiteral("startviewport")).attribute(QStringLiteral("rect"));
    const QString end = title.firstChildElement(QStringLiteral("endviewport")).attribute(QStringLiteral("rect"));
    if (title.tagName() != QLatin1String("kdenlivetitle") || result.frame.isEmpty() || (fill.isValid() && fill.alpha() > 0) || start != end) {
        return {};
    }
    const Items items = findItems(title);
    const QDomElement content = items.text.firstChildElement(QStringLiteral("content"));
    if (content.isNull() || !isUniform(content)) {
        return {};
    }

    const auto number = [&content](const char *name) { return content.attribute(QLatin1String(name)).toDouble(); };
    result.text = content.attribute(TypedText, content.firstChild().nodeValue());
    result.family = content.attribute(QStringLiteral("font"));
    result.size = std::max(1, int(number("font-pixel-size")));
    result.weight = content.hasAttribute(QStringLiteral("font-weight")) ? int(number("font-weight")) : int(QFont::Normal);
    result.italic = int(number("font-italic")) != 0;
    result.alignment = Qt::Alignment(content.attribute(QStringLiteral("alignment"), QStringLiteral("1")).toInt()) & Qt::AlignHorizontal_Mask;
    result.letterSpacing = int(number("letter-spacing"));
    result.lineSpacing = int(number("line-spacing"));
    result.color = toColor(content.attribute(QStringLiteral("font-color")));
    result.outline = qRound(number("font-outline"));
    if (const QColor color = toColor(content.attribute(QStringLiteral("font-outline-color"))); color.isValid()) {
        result.outlineColor = color;
    }
    const QStringList shadow = content.attribute(QStringLiteral("shadow")).split(QLatin1Char(';'));
    if (shadow.size() >= 5) {
        result.shadow.color = QColor(shadow.at(1));
        if (shadow.at(0).toInt() != 0) {
            result.shadow.blur = shadow.at(2).toInt();
            result.shadow.distance = std::max(shadow.at(3).toInt(), shadow.at(4).toInt());
        }
    }

    const auto position = [](const QDomElement &item) {
        const QDomElement element = item.firstChildElement(QStringLiteral("position"));
        return QPointF(element.attribute(QStringLiteral("x")).toDouble(), element.attribute(QStringLiteral("y")).toDouble());
    };
    result.center = position(items.text) + QPointF(number("box-width"), number("box-height")) / 2;
    if (!items.background.isNull()) {
        const QDomElement background = items.background.firstChildElement(QStringLiteral("content"));
        if (background.attribute(QStringLiteral("penwidth")).toDouble() > 0 || background.hasAttribute(QStringLiteral("gradient"))) {
            return {};
        }
        result.backgroundColor = toColor(background.attribute(QStringLiteral("brushcolor")));
        result.cornerRadius = background.attribute(QStringLiteral("cornerRadius")).toInt();
        const QStringList values = background.attribute(QStringLiteral("rect")).split(QLatin1Char(','));
        if (values.size() < 4) {
            return {};
        }
        const QRectF rect(values.at(0).toDouble(), values.at(1).toDouble(), values.at(2).toDouble(), values.at(3).toDouble());
        if (!background.hasAttribute(BackgroundMark) && !rect.translated(position(items.background)).contains(result.center)) {
            // Not behind the text
            return {};
        }
    }
    return result;
}

QString TitleText::toXml(const QString &previous) const
{
    QDomDocument document;
    if (previous.isEmpty() || !document.setContent(previous) || findItems(document.documentElement()).text.isNull()) {
        document.setContent(newTitle(frame));
    }
    QDomElement title = document.documentElement();
    Items items = findItems(title);
    if (items.text.isNull()) {
        items.text = addItem(document, title, QStringLiteral("QGraphicsTextItem"));
    }
    items.text.setAttribute(QStringLiteral("z-index"), 1);
    const QSizeF area = textSize();
    setPosition(items.text, center - QPointF(area.width(), area.height()) / 2);

    QDomElement content = items.text.firstChildElement(QStringLiteral("content"));
    // Formats of single letters would be preferred by the title editor
    while (content.hasChildNodes()) {
        content.removeChild(content.firstChild());
    }
    content.appendChild(document.createTextNode(lines().join(QLatin1Char('\n'))));
    content.setAttribute(TypedText, text);
    content.setAttribute(QStringLiteral("font"), family);
    content.setAttribute(QStringLiteral("font-pixel-size"), size);
    content.setAttribute(QStringLiteral("font-weight"), weight);
    content.removeAttribute(QStringLiteral("font-bold"));
    content.setAttribute(QStringLiteral("font-italic"), int(italic));
    if (!content.hasAttribute(QStringLiteral("font-underline"))) {
        content.setAttribute(QStringLiteral("font-underline"), 0);
    }
    content.setAttribute(QStringLiteral("letter-spacing"), letterSpacing);
    content.setAttribute(QStringLiteral("line-spacing"), lineSpacing);
    content.setAttribute(QStringLiteral("alignment"), int(alignment));
    content.setAttribute(QStringLiteral("tab-width"), 80);
    if (toColor(content.attribute(QStringLiteral("font-color"))) != color) {
        content.removeAttribute(QStringLiteral("gradient"));
    }
    content.setAttribute(QStringLiteral("font-color"), toString(color));
    content.setAttribute(QStringLiteral("font-outline"), outline);
    content.setAttribute(QStringLiteral("font-outline-color"), toString(outlineColor));
    content.setAttribute(QStringLiteral("shadow"), QStringLiteral("%1;%2;%3;%4;%4")
                                                       .arg(int(shadow.blur > 0 || shadow.distance > 0))
                                                       .arg(shadow.color.name(QColor::HexArgb))
                                                       .arg(shadow.blur)
                                                       .arg(shadow.distance));
    content.setAttribute(QStringLiteral("box-width"), QString::number(area.width()));
    content.setAttribute(QStringLiteral("box-height"), QString::number(area.height()));

    if (hasBackground()) {
        if (items.background.isNull()) {
            items.background = addItem(document, title, QStringLiteral("QGraphicsRectItem"), items.text);
        }
        items.background.setAttribute(QStringLiteral("z-index"), 0);
        const QRectF rect = box();
        setPosition(items.background, rect.topLeft());
        QDomElement background = items.background.firstChildElement(QStringLiteral("content"));
        background.setAttribute(BackgroundMark, 1);
        background.setAttribute(QStringLiteral("rect"), QStringLiteral("0,0,%1,%2").arg(rect.width()).arg(rect.height()));
        background.setAttribute(QStringLiteral("brushcolor"), toString(backgroundColor));
        background.setAttribute(QStringLiteral("pencolor"), toString(Qt::black));
        background.setAttribute(QStringLiteral("penwidth"), 0);
        background.setAttribute(QStringLiteral("cornerRadius"), cornerRadius);
    } else if (!items.background.isNull()) {
        title.removeChild(items.background);
    }
    return document.toString(-1);
}

QFont TitleText::font() const
{
    QFont result(family);
    result.setPixelSize(size);
    result.setWeight(QFont::Weight(std::clamp(weight, 1, 1000)));
    result.setItalic(italic);
    if (letterSpacing != 0) {
        result.setLetterSpacing(QFont::AbsoluteSpacing, letterSpacing);
    }
    return result;
}

QStringList TitleText::lines() const
{
    const QFontMetrics metrics(font());
    const int available = std::max(size, int(frame.width() * WidestLine - 2 * (hasBackground() ? padding().width() : outline)));
    QStringList result;
    const QStringList typed = text.split(QLatin1Char('\n'));
    for (const QString &paragraph : typed) {
        QString line;
        const QStringList words = paragraph.split(QLatin1Char(' '));
        for (const QString &word : words) {
            const QString longer = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
            if (!line.isEmpty() && metrics.horizontalAdvance(longer) > available) {
                result << line;
                line = word;
            } else {
                line = longer;
            }
        }
        result << line;
    }
    return result;
}

QSizeF TitleText::textSize() const
{
    // The title clip measures the text with whole pixels too
    const QFontMetrics metrics(font());
    const QStringList all = lines();
    int width = 1;
    for (const QString &line : all) {
        width = std::max(width, metrics.horizontalAdvance(line));
    }
    return QSizeF(width, std::max(1., double(all.size()) * (metrics.lineSpacing() + lineSpacing) - lineSpacing));
}

QSizeF TitleText::padding() const
{
    return {size * 0.4 + outline / 2., size * 0.12 + outline / 2.};
}

QRectF TitleText::box() const
{
    QSizeF result = textSize();
    if (hasBackground()) {
        result += 2 * padding();
    }
    return {center - QPointF(result.width(), result.height()) / 2, result};
}

QString TitleText::name() const
{
    constexpr int Longest = 30;
    const QString line = text.simplified();
    if (line.isEmpty()) {
        return i18nc("name of a title without words", "Text");
    }
    return line.size() > Longest ? line.left(Longest - 1).trimmed() + QChar(0x2026) : line;
}

void TitleText::paint(QPainter &painter) const
{
    const QFont textFont = font();
    const QFontMetrics metrics(textFont);
    const QSizeF all = textSize();
    const QPointF corner(-all.width() / 2, -all.height() / 2);
    QPainterPath path;
    double y = corner.y() + metrics.ascent();
    const QStringList texts = lines();
    for (const QString &line : texts) {
        const double space = all.width() - metrics.horizontalAdvance(line);
        const double x = corner.x() + (alignment & Qt::AlignHCenter ? space / 2 : alignment & Qt::AlignRight ? space : 0);
        path.addText(x, y, textFont, line);
        y += metrics.lineSpacing() + lineSpacing;
    }
    path.setFillRule(Qt::WindingFill);
    if (hasBackground()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(backgroundColor);
        painter.drawRoundedRect(box().translated(-center), cornerRadius, cornerRadius);
    }
    const QPen pen(outlineColor, outline, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    if (shadow.blur > 0 || shadow.distance > 0) {
        const int margin = 3 * shadow.blur + outline + 1;
        const QRectF area = path.boundingRect().adjusted(-margin, -margin, margin, margin);
        const double scale = std::hypot(painter.transform().m11(), painter.transform().m12());
        QImage image((area.size() * scale).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter shadowPainter(&image);
        shadowPainter.setRenderHint(QPainter::Antialiasing);
        shadowPainter.scale(scale, scale);
        shadowPainter.translate(-area.topLeft());
        if (outline > 0) {
            shadowPainter.strokePath(path, QPen(shadow.color, outline, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }
        shadowPainter.fillPath(path, shadow.color);
        shadowPainter.end();
        painter.drawImage(area.translated(shadow.distance, shadow.distance), blurred(image, qRound(shadow.blur * scale)));
    }
    if (outline > 0) {
        painter.strokePath(path.simplified(), pen);
    }
    painter.fillPath(path, color);
}

QImage TitleText::picture(const QSize &pictureSize) const
{
    QImage image(pictureSize, QImage::Format_ARGB32_Premultiplied);
    QLinearGradient back(0, 0, 0, pictureSize.height());
    back.setColorAt(0, QColor(0x4b, 0x5a, 0x70));
    back.setColorAt(1, QColor(0x2c, 0x35, 0x44));
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.fillRect(image.rect(), back);
    const QSizeF all = box().size() + QSizeF(outline, outline);
    const double scale = std::min({pictureSize.width() * 0.84 / all.width(), pictureSize.height() * 0.6 / all.height()});
    painter.translate(pictureSize.width() / 2., pictureSize.height() / 2.);
    painter.scale(scale, scale);
    paint(painter);
    return image;
}
