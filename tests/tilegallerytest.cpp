/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"
#include "assets/assetlist/view/tilegallery.h"

#include <QAbstractButton>
#include <QApplication>

TEST_CASE("Search rows stay below previews and retain their own asset IDs", "[TileGallery]")
{
    TileGallery gallery;
    gallery.resize(420, 300);
    const auto preview = [](const QSize &size) {
        QImage image(size, QImage::Format_RGB32);
        image.fill(Qt::black);
        return image;
    };
    const TileGallery::Tile image{QStringLiteral("verna.circle"), QStringLiteral("A & B"), {}, {}, {}, preview};
    const TileGallery::Tile row{QStringLiteral("other"), QStringLiteral("A & B"), {}, {}, {}};
    gallery.setSections({{QString(), {image, row}}});
    gallery.show();
    QApplication::processEvents();

    const auto buttons = gallery.widget()->findChildren<QAbstractButton *>();
    REQUIRE(buttons.size() == 2);
    REQUIRE(buttons[0]->geometry().bottom() < buttons[1]->geometry().top());
    QString chosen;
    QObject::connect(&gallery, &TileGallery::chosen, [&chosen](const QString &id) { chosen = id; });
    for (auto *button : buttons) {
        REQUIRE(button->accessibleName() == image.name);
        REQUIRE(button->shortcut().isEmpty());
    }
    buttons[0]->click();
    REQUIRE(chosen == image.id);
    gallery.setSections({{QString(), {row}}});
    buttons[1]->click();
    REQUIRE(chosen == row.id);
}
