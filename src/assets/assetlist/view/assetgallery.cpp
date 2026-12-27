/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "assetgallery.h"
#include "assetlistwidget.hpp"
#include "effects/effectsrepository.hpp"
#include "transitions/transitionsrepository.hpp"

#include <KLocalizedString>

#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <array>

namespace {

/** Our own effects and transitions: with good values and only a few settings, see looks.xml in data/effects and data/transitions */
const QString OwnPrefix = QStringLiteral("verna.");

struct Selection
{
    QString title;
    QStringList names;
};

QVector<Selection> effectSelection()
{
    return {
        {i18nc("@title:group", "Blur"), {"blur", "motionblur", "pixels", "hide", "dream", "sides"}},
        {i18nc("@title:group", "Style"), {"blackwhite", "sepia",  "technicolor", "twocolors", "onecolor", "oldfilm", "dust",   "grain", "vhs",      "glitch",
                                          "colorshift", "cartoon", "drawing",    "neon",      "poster",   "negative", "xpro",  "vignette", "bars",  "frame"}},
        {i18nc("@title:group", "Motion"), {"zoomin", "zoomout", "moveleft", "shake", "flip", "mirror", "wave", "kaleidoscope", "trails", "strobe"}},
        {i18nc("@title:group", "Repair"), {"denoise", "sharpen", "skin", "lens", "spot", "crop"}},
        {i18nc("@title:group", "Cut Out"), {"greenscreen", "despill", "circle", "roundcorners", "softmask", "shadow"}},
    };
}

QVector<Selection> transitionSelection()
{
    return {
        {i18nc("@title:group", "Basic"), {"dissolve", "wiperight", "wipedown", "diagonal", "curtain", "gates"}},
        {i18nc("@title:group", "Motion"),
         {"pushleft", "pushright", "pushup", "pushdown", "slideleft", "slideright", "slideup", "slidedown", "zoom", "spin", "closer"}},
        {i18nc("@title:group", "Shapes"), {"circle", "box", "clock"}},
    };
}

/** Name first, then a word of the description. The id contains the usual English name */
int matchQuality(const TileGallery::Tile &tile, const QString &text)
{
    if (tile.name.startsWith(text, Qt::CaseInsensitive)) {
        return 0;
    }
    if (tile.name.contains(text, Qt::CaseInsensitive)) {
        return 1;
    }
    return QFileInfo(tile.id).fileName().contains(text, Qt::CaseInsensitive) || tile.description.contains(text, Qt::CaseInsensitive) ? 2 : -1;
}

QVector<TileGallery::Tile> bestMatches(const QVector<TileGallery::Tile> &tiles, const QString &text)
{
    std::array<QVector<TileGallery::Tile>, 3> matches;
    for (const auto &tile : tiles) {
        const int quality = matchQuality(tile, text);
        if (quality >= 0) {
            matches[quality].append(tile);
        }
    }
    matches[0] += matches[1];
    matches[0] += matches[2];
    return matches[0];
}

} // namespace

AssetGallery::AssetGallery(Kind kind, AssetListWidget *list, QWidget *parent)
    : QWidget(parent)
    , m_kind(kind)
    , m_list(list)
    , m_search(new QLineEdit(this))
    , m_all(new QToolButton(this))
    , m_pages(new QStackedWidget(this))
    , m_gallery(new TileGallery(this))
{
    const bool isEffects = kind == Kind::Effects;
    m_search->setPlaceholderText(i18n("Search…"));
    m_search->setClearButtonEnabled(true);
    m_search->setFocusPolicy(Qt::ClickFocus);
    m_search->installEventFilter(this);
    m_all->setText(i18nc("@action:button Show all effects or transitions", "All"));
    m_all->setCheckable(true);
    m_all->setAutoRaise(true);
    m_all->setToolTip(isEffects ? i18n("Complete list of effects") : i18n("Complete list of transitions"));

    auto *header = new QHBoxLayout;
    header->setContentsMargins(10, 8, 10, 2);
    header->setSpacing(6);
    header->addWidget(m_search, 1);
    header->addWidget(m_all);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(header);
    layout->addWidget(m_pages, 1);
    m_pages->addWidget(m_gallery);
    m_pages->addWidget(m_list);
    // One field is enough
    m_list->searchLine()->hide();
    setFocusProxy(m_search);

    const QVector<Selection> selection = isEffects ? effectSelection() : transitionSelection();
    const QString folder = isEffects ? QStringLiteral("effects/previews/") : QStringLiteral("transitions/previews/");
    for (const Selection &group : selection) {
        TileGallery::Section section{group.title, {}};
        for (const QString &name : group.names) {
            TileGallery::Tile tile;
            tile.id = OwnPrefix + name;
            if (!isEffects && name == QLatin1String("dissolve")) {
                tile.id = name;
            }
            // Some of them need a library that is not installed everywhere
            if (isEffects ? !EffectsRepository::get()->exists(tile.id) : !TransitionsRepository::get()->exists(tile.id)) {
                continue;
            }
            tile.name = isEffects ? EffectsRepository::get()->getName(tile.id) : TransitionsRepository::get()->getName(tile.id);
            tile.description = isEffects ? EffectsRepository::get()->getDescription(tile.id) : TransitionsRepository::get()->getDescription(tile.id);
            tile.picture = QStandardPaths::locate(QStandardPaths::AppDataLocation, folder + (isEffects ? name : tile.id) + QLatin1String(".webp"));
            tile.mimeType = isEffects ? QStringLiteral("kdenlive/effect") : transitionMimeType();
            section.tiles << tile;
        }
        m_selection << section;
    }

    connect(m_search, &QLineEdit::textChanged, this, &AssetGallery::refresh);
    connect(m_all, &QToolButton::toggled, this, &AssetGallery::refresh);
    connect(m_gallery, &TileGallery::chosen, this, &AssetGallery::chosen);
    refresh();
}

QString AssetGallery::transitionMimeType()
{
    return QStringLiteral("verna/transition");
}

void AssetGallery::setSoundOnly(bool sound)
{
    if (sound == m_soundOnly) {
        return;
    }
    m_soundOnly = sound;
    m_search->clear();
    m_all->setVisible(!sound);
    refresh();
}

void AssetGallery::refresh()
{
    const QString text = m_search->text().trimmed();
    if (m_all->isChecked() && !m_soundOnly) {
        m_list->setFilterName(text);
        m_pages->setCurrentWidget(m_list);
        return;
    }
    m_pages->setCurrentWidget(m_gallery);
    if (m_soundOnly) {
        m_gallery->setSections({{QString(), otherAssets(text)}}, i18n("Nothing found"));
        return;
    }
    if (text.isEmpty()) {
        m_gallery->setSections(m_selection);
        return;
    }
    QVector<TileGallery::Tile> tiles;
    for (const TileGallery::Section &section : std::as_const(m_selection)) {
        tiles << section.tiles;
    }
    m_gallery->setSections({{QString(), bestMatches(tiles, text)},
                            {m_kind == Kind::Effects ? i18nc("@title:group", "More Effects") : i18nc("@title:group", "More Transitions"), otherAssets(text)}},
                           i18n("Nothing found"));
}

QVector<TileGallery::Tile> AssetGallery::otherAssets(const QString &text) const
{
    using Type = AssetListType::AssetType;
    QVector<TileGallery::Tile> tiles;
    if (m_kind == Kind::Effects) {
        const auto names = EffectsRepository::get()->getNames();
        for (const auto &asset : names) {
            if (asset.first.startsWith(OwnPrefix) || EffectsRepository::get()->getType(asset.first) == Type::Hidden ||
                (m_soundOnly && !EffectsRepository::get()->isAudioEffect(asset.first))) {
                continue;
            }
            tiles << TileGallery::Tile{asset.first, asset.second, EffectsRepository::get()->getDescription(asset.first), QString(),
                                       QStringLiteral("kdenlive/effect")};
        }
    } else {
        const auto names = TransitionsRepository::get()->getNames();
        for (const auto &asset : names) {
            const Type type = TransitionsRepository::get()->getType(asset.first);
            const bool isSelected = std::any_of(m_selection.cbegin(), m_selection.cend(), [&asset](const TileGallery::Section &section) {
                return std::any_of(section.tiles.cbegin(), section.tiles.cend(), [&asset](const TileGallery::Tile &tile) { return tile.id == asset.first; });
            });
            if (isSelected || (type != Type::VideoTransition && type != Type::LumaTransition)) {
                continue;
            }
            const QString picture = QStringLiteral("transitions/previews/%1.webp")
                                        .arg(type == Type::LumaTransition ? QFileInfo(asset.first).completeBaseName() : asset.first);
            tiles << TileGallery::Tile{asset.first, asset.second, TransitionsRepository::get()->getDescription(asset.first),
                                       QStandardPaths::locate(QStandardPaths::AppDataLocation, picture), transitionMimeType()};
        }
        // Pictures first, the rows would leave holes between them
        std::stable_partition(tiles.begin(), tiles.end(), [](const TileGallery::Tile &tile) { return !tile.picture.isEmpty(); });
    }
    return text.isEmpty() ? tiles : bestMatches(tiles, text);
}

bool AssetGallery::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        // Escape first clears the field, then it leaves it
        event->accept();
        return true;
    }
    if (watched == m_search && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        m_search->text().isEmpty() ? m_search->clearFocus() : m_search->clear();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
