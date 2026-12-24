/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"

#include "titler/textstyles.h"
#include "titler/titletext.h"

TEST_CASE("Simple titles", "[TitleText]")
{
    const QSize frame(1920, 1080);

    SECTION("Every style is stored completely")
    {
        int count = 0;
        for (const TextStyles::Group &group : TextStyles::groups()) {
            REQUIRE_FALSE(group.name.isEmpty());
            for (const TextStyles::Style &style : group.styles) {
                const auto title = TextStyles::create(style.id, QStringLiteral("First <line> & more\nsecond"), frame);
                REQUIRE(title);
                const QString xml = title->toXml();
                const auto read = TitleText::fromXml(xml);
                REQUIRE(read);
                CHECK(read->text == title->text);
                CHECK(read->family == title->family);
                CHECK(read->alignment == title->alignment);
                CHECK(read->hasBackground() == title->hasBackground());
                CHECK((read->center - title->center).manhattanLength() < 0.1);
                CHECK(read->box().size() == title->box().size());
                CHECK(read->toXml(xml) == xml);
                ++count;
            }
        }
        CHECK(count > 10);
        CHECK_FALSE(TextStyles::create(QStringLiteral("unknown"), QStringLiteral("Text"), frame));
    }

    SECTION("Captions stay in the picture")
    {
        for (const QSize &shape : {QSize(1920, 1080), QSize(1080, 1920), QSize(1080, 1080)}) {
            for (const char *id : {"simple", "caption", "nametag"}) {
                const auto title = TextStyles::create(QLatin1String(id), QStringLiteral("Your text"), shape);
                REQUIRE(title);
                QRectF box(QPointF(), title->box().size() / TitleText::Oversize);
                box.moveCenter(QRectF(QPointF(), shape).center() + TextStyles::offset(QLatin1String(id), *title));
                CHECK(QRectF(QPointF(), shape).contains(box));
            }
        }
    }

    SECTION("Long lines are broken, the typed text is kept")
    {
        TitleText title = *TextStyles::create(QStringLiteral("simple"), QString(), frame);
        const double height = title.box().height();
        title.text = QStringLiteral("many words ").repeated(30).trimmed();
        CHECK(title.box().width() <= title.frame.width());
        CHECK(title.box().height() > 2 * height);
        CHECK(TitleText::fromXml(title.toXml())->text == title.text);
        CHECK(title.name().size() <= 30);
    }

    SECTION("A change keeps what is not known")
    {
        TitleText title = *TextStyles::create(QStringLiteral("nametag"), QStringLiteral("Text"), frame);
        QString xml = title.toXml();
        xml.replace(QStringLiteral("<content "), QStringLiteral("<content typewriter=\"1;2;1;0;0\" "));
        title.text = QStringLiteral("Another text");
        CHECK(title.toXml(xml).contains(QStringLiteral("typewriter=\"1;2;1;0;0\"")));
        title.backgroundColor = Qt::transparent;
        CHECK_FALSE(title.toXml(xml).contains(QStringLiteral("QGraphicsRectItem")));
        CHECK(TitleText::fromXml(title.toXml(xml))->text == title.text);
    }

    SECTION("Other titles are left alone")
    {
        const QString xml = TextStyles::create(QStringLiteral("simple"), QStringLiteral("Text"), frame)->toXml();
        const int start = xml.indexOf(QStringLiteral("<item"));
        const int end = xml.indexOf(QStringLiteral("</item>")) + 7;
        const QString item = xml.mid(start, end - start);
        CHECK(TitleText::fromXml(xml));
        CHECK_FALSE(TitleText::fromXml(QString(xml).insert(end, item)));
        CHECK_FALSE(TitleText::fromXml(QString(xml).remove(start, end - start)));
        CHECK_FALSE(TitleText::fromXml(QString(xml).replace(QStringLiteral("QGraphicsTextItem"), QStringLiteral("QGraphicsPixmapItem"))));
        CHECK_FALSE(TitleText::fromXml(QStringLiteral("no title")));
        CHECK_FALSE(TitleText::fromXml(QString()));
    }
}
