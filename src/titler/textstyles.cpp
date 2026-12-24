/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "textstyles.h"

#include <KLazyLocalizedString>
#include <KLocalizedString>
#include <algorithm>

namespace {

enum class Place { Middle, Bottom, BottomLeft };
enum class Kind { Title, Caption, Colorful };

/** All sizes are for a picture where the shorter side has 1080 pixels. The fonts are in data/fonts */
struct Definition
{
    const char *id;
    KLazyLocalizedString name;
    Kind kind;
    Place place;
    const char *family;
    int size;
    int weight;
    QRgb color;
    QRgb outlineColor;
    int outline;
    QRgb shadowColor;
    int blur;
    int distance;
    QRgb background;
    int cornerRadius;
    int letterSpacing;
};

constexpr QRgb Black = 0xff000000;
constexpr QRgb White = 0xffffffff;
constexpr QRgb SoftShadow = 0xa0000000;
constexpr QRgb None = 0x00000000;

const QVector<Definition> &definitions()
{
    static const QVector<Definition> all{
        {"simple", kli18nc("style of a title", "Simple"), Kind::Title, Place::Middle, "Poppins", 110, 700, White, Black, 0, SoftShadow, 6, 4, None, 0, 0},
        {"headline", kli18nc("style of a title", "Headline"), Kind::Title, Place::Middle, "Anton", 170, 400, White, Black, 0, SoftShadow, 5, 7, None, 0, 2},
        {"elegant", kli18nc("style of a title", "Elegant"), Kind::Title, Place::Middle, "Abril Fatface", 140, 400, 0xfffff4dc, Black, 0, SoftShadow, 6, 4, None, 0, 0},
        {"cinema", kli18nc("style of a title", "Cinema"), Kind::Title, Place::Middle, "Bebas Neue", 140, 400, White, Black, 0, None, 0, 0, None, 0, 26},
        {"handwriting", kli18nc("style of a title", "Handwriting"), Kind::Title, Place::Middle, "Pacifico", 140, 400, White, Black, 0, SoftShadow, 5, 5, None, 0, 0},
        {"typewriter", kli18nc("style of a title", "Typewriter"), Kind::Title, Place::Middle, "Courier Prime", 96, 700, 0xff2b2622, Black, 0, None, 0, 0, 0xfff3ead7,
         0, 0},

        {"caption", kli18nc("style of a title", "With Outline"), Kind::Caption, Place::Bottom, "Poppins", 64, 700, White, Black, 9, None, 0, 0, None, 0, 0},
        {"captiondark", kli18nc("style of a title", "On Black"), Kind::Caption, Place::Bottom, "Poppins", 56, 400, White, Black, 0, None, 0, 0, 0xb0000000, 12, 0},
        {"captionlight", kli18nc("style of a title", "On White"), Kind::Caption, Place::Bottom, "Poppins", 56, 700, 0xff16181d, Black, 0, None, 0, 0, White, 18, 0},
        {"captionyellow", kli18nc("style of a title", "Yellow"), Kind::Caption, Place::Bottom, "Poppins", 76, 900, 0xffffe500, Black, 11, SoftShadow, 4, 5, None, 0, 0},
        {"nametag", kli18nc("style of a title", "Name Tag"), Kind::Caption, Place::BottomLeft, "Poppins", 58, 700, 0xff1d1408, Black, 0, None, 0, 0, 0xffe8a33d, 10,
         0},
        {"news", kli18nc("style of a title", "News"), Kind::Caption, Place::BottomLeft, "Bebas Neue", 84, 400, White, Black, 0, None, 0, 0, 0xffc81e2b, 0, 3},

        {"comic", kli18nc("style of a title", "Comic"), Kind::Colorful, Place::Middle, "Bangers", 170, 400, 0xffffdd1f, Black, 16, Black, 0, 10, None, 0, 5},
        {"bubble", kli18nc("style of a title", "Bubble"), Kind::Colorful, Place::Middle, "Titan One", 150, 400, White, 0xfff0438a, 24, 0x80000000, 5, 6, None, 0, 2},
        {"neon", kli18nc("style of a title", "Neon"), Kind::Colorful, Place::Middle, "Righteous", 150, 400, 0xffffe9fb, 0xffff39c8, 6, 0xffff1fbd, 12, 0, None, 0, 4},
        {"sticker", kli18nc("style of a title", "Sticker"), Kind::Colorful, Place::Middle, "Poppins", 130, 900, 0xff20242c, White, 28, 0x90000000, 6, 6, None, 0, 0},
        {"retro", kli18nc("style of a title", "Retro"), Kind::Colorful, Place::Middle, "Righteous", 150, 400, 0xffffcf4a, Black, 0, 0xffe5396b, 0, 9, None, 0, 2},
        {"game", kli18nc("style of a title", "Game"), Kind::Colorful, Place::Middle, "Press Start 2P", 84, 400, 0xff8dff5a, Black, 0, 0xff0f5a2a, 0, 8, None, 0, 0},
        {"pop", kli18nc("style of a title", "Pop"), Kind::Colorful, Place::Middle, "Titan One", 120, 400, White, Black, 0, None, 0, 0, 0xff7a3ff2, 60, 0},
    };
    return all;
}

const Definition *find(const QString &id)
{
    const auto &all = definitions();
    const auto found = std::find_if(all.cbegin(), all.cend(), [&id](const Definition &definition) { return id == QLatin1String(definition.id); });
    return found == all.cend() ? nullptr : &*found;
}

} // namespace

QVector<TextStyles::Group> TextStyles::groups()
{
    const std::initializer_list<std::pair<Kind, QString>> kinds{{Kind::Title, i18nc("@title:group styles for text", "Titles")},
                                                                {Kind::Caption, i18nc("@title:group styles for text", "Captions")},
                                                                {Kind::Colorful, i18nc("@title:group styles for text", "Colorful")}};
    QVector<Group> result;
    for (const auto &kind : kinds) {
        Group group{kind.second, {}};
        for (const Definition &definition : definitions()) {
            if (definition.kind == kind.first) {
                group.styles << Style{QString::fromLatin1(definition.id), definition.name.toString()};
            }
        }
        result << group;
    }
    return result;
}

std::optional<TitleText> TextStyles::create(const QString &id, const QString &text, const QSize &frame)
{
    const Definition *definition = find(id);
    if (!definition || frame.isEmpty()) {
        return {};
    }
    TitleText title;
    title.frame = frame * TitleText::Oversize;
    title.center = QPointF(title.frame.width(), title.frame.height()) / 2;
    const auto scaled = [scale = std::min(title.frame.width(), title.frame.height()) / 1080.](int length) { return qRound(length * scale); };
    title.text = text;
    title.family = QString::fromLatin1(definition->family);
    title.size = std::max(1, scaled(definition->size));
    title.weight = definition->weight;
    title.letterSpacing = scaled(definition->letterSpacing);
    title.color = QColor::fromRgba(definition->color);
    title.outline = scaled(definition->outline);
    title.outlineColor = QColor::fromRgba(definition->outlineColor);
    title.shadow = {QColor::fromRgba(definition->shadowColor), scaled(definition->blur), scaled(definition->distance)};
    if (title.shadow.color.alpha() == 0) {
        title.shadow.color = QColor::fromRgba(SoftShadow);
    }
    title.backgroundColor = QColor::fromRgba(definition->background);
    title.cornerRadius = scaled(definition->cornerRadius);
    if (definition->place == Place::BottomLeft) {
        title.alignment = Qt::AlignLeft;
    }
    return title;
}

QPointF TextStyles::offset(const QString &id, const TitleText &title)
{
    const Definition *definition = find(id);
    if (!definition || definition->place == Place::Middle) {
        return {};
    }
    // Vertical films have buttons and the description of the app over the lower part
    const bool isVertical = title.frame.height() > title.frame.width();
    const QSizeF frame = QSizeF(title.frame) / TitleText::Oversize;
    const QSizeF box = title.box().size() / TitleText::Oversize;
    QPointF result(0, frame.height() * (isVertical ? 0.28 : 0.43) - box.height() / 2);
    if (definition->place == Place::BottomLeft) {
        result.setX(-frame.width() * 0.44 + box.width() / 2);
    }
    return result;
}
