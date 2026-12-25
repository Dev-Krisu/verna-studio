/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QHash>
#include <QImage>
#include <QScrollArea>
#include <QVector>
#include <functional>

class GalleryTile;
class QLabel;

/** @class TileGallery
    @brief Tiles with pictures in groups. A click chooses one, and they can be dragged to the timeline.

    Pictures with several frames move while the mouse is over them. Items without a picture are shown as rows with their description.
 */
class TileGallery : public QScrollArea
{
    Q_OBJECT
public:
    struct Tile
    {
        QString id;
        QString name;
        QString description;
        /** An image file, or nothing for a row */
        QString picture;
        /** What is dragged, with the id as content */
        QString mimeType;
        /** Draws the picture instead of an image file. The size is in pixels of the screen */
        std::function<QImage(const QSize &size)> draw{};
    };
    struct Section
    {
        QString title;
        QVector<Tile> tiles;
    };

    explicit TileGallery(QWidget *parent = nullptr);

    /** @brief Replace the content.
     *  @param emptyText shown if there is nothing in the sections
     */
    void setSections(const QVector<Section> &sections, const QString &emptyText = QString());

Q_SIGNALS:
    void chosen(const QString &id);

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool event(QEvent *event) override;

private:
    struct Group
    {
        QLabel *title;
        QVector<GalleryTile *> tiles;
    };
    QWidget *m_content;
    QLabel *m_empty;
    QVector<Group> m_groups;
    /** Tiles are kept when they are hidden, a search is quicker this way */
    QHash<QString, GalleryTile *> m_tiles;

    void arrange();
};
