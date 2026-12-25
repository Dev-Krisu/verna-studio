/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "textpanel.h"
#include "assets/assetlist/view/tilegallery.h"
#include "style/vernastyle.h"
#include "textstyles.h"

#include <KLocalizedString>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QVBoxLayout>

TextPanel::TextPanel(QWidget *subtitles, QWidget *parent)
    : QWidget(parent)
    , m_tabs(new QTabBar(this))
{
    m_tabs->setDrawBase(false);
    m_tabs->addTab(i18nc("@title:tab styles for text", "Titles"));
    m_tabs->addTab(i18nc("@title:tab subtitles made from the sound", "From Speech"));
    m_tabs->setExpanding(true);
    auto *pages = new QStackedWidget(this);
    connect(m_tabs, &QTabBar::currentChanged, pages, &QStackedWidget::setCurrentIndex);

    auto *gallery = new TileGallery(this);
    QVector<TileGallery::Section> sections;
    const QString example = i18nc("example for a style of a title, should be short", "Your text");
    for (const TextStyles::Group &group : TextStyles::groups()) {
        TileGallery::Section section{group.name, {}};
        for (const TextStyles::Style &style : group.styles) {
            TileGallery::Tile tile{style.id, style.name, i18n("Click to add this text at the playhead"), {}, {}};
            tile.draw = [id = style.id, example](const QSize &size) {
                const auto title = TextStyles::create(id, example, QSize(1920, 1080));
                return title ? title->picture(size) : QImage();
            };
            section.tiles << tile;
        }
        sections << section;
    }
    gallery->setSections(sections);
    connect(gallery, &TileGallery::chosen, this, &TextPanel::styleChosen);
    pages->addWidget(gallery);

    auto *speech = new QWidget(this);
    auto *speechLayout = new QVBoxLayout(speech);
    speechLayout->setContentsMargins(0, 8, 0, 0);
    speechLayout->setSpacing(8);
    auto *head = new QVBoxLayout;
    head->setContentsMargins(10, 0, 10, 0);
    head->setSpacing(8);
    auto *hint = new QLabel(i18n("The program listens to the film and writes the subtitles. You can correct them here."), speech);
    hint->setWordWrap(true);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    hint->setPalette(hintColors);
    head->addWidget(hint);
    auto *buttons = new QHBoxLayout;
    auto *create = new QPushButton(QIcon::fromTheme(QStringLiteral("audio-input-microphone")), i18nc("@action:button", "Create from Speech…"), speech);
    auto *add = new QPushButton(QIcon::fromTheme(QStringLiteral("list-add-symbolic"), QIcon::fromTheme(QStringLiteral("list-add"))), QString(), speech);
    add->setToolTip(i18n("Add an empty subtitle at the playhead"));
    connect(create, &QPushButton::clicked, this, &TextPanel::speechRecognitionRequested);
    connect(add, &QPushButton::clicked, this, &TextPanel::subtitleRequested);
    buttons->addWidget(create, 1);
    buttons->addWidget(add);
    head->addLayout(buttons);
    speechLayout->addLayout(head);
    speechLayout->addWidget(subtitles, 1);
    pages->addWidget(speech);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(10, 8, 10, 2);
    header->addWidget(m_tabs, 1);
    layout->addLayout(header);
    layout->addWidget(pages, 1);
}

void TextPanel::showSubtitles()
{
    m_tabs->setCurrentIndex(1);
}
