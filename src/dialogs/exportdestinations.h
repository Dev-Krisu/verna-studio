/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "render/exportsettings.h"

#include <QScrollArea>

class DestinationTile;
class QLabel;
class QVBoxLayout;

/** @class ExportDestinations
    @brief The places where a video can be published, as tiles. A click on a tile sets everything for the export at once.

    The user can add own tiles with other settings, they are shown below the ones that are always there.
 */
class ExportDestinations : public QScrollArea
{
    Q_OBJECT

public:
    explicit ExportDestinations(QWidget *parent = nullptr);

    /** @brief Mark the tile that has these settings, if there is one. */
    void setCurrent(const ExportSettings &settings);
    /** @brief Add an own tile, or replace the one with this name. */
    void saveTile(const QString &name, const ExportSettings &settings);

Q_SIGNALS:
    void chosen(const ExportSettings &settings);

private:
    QVBoxLayout *m_layout;
    QLabel *m_ownTitle;
    QVBoxLayout *m_ownLayout;
    QList<DestinationTile *> m_tiles;
    ExportSettings m_current;

    DestinationTile *addTile(QVBoxLayout *layout, const QString &id, const QString &title, const QString &description, const ExportSettings &settings);
    void loadOwnTiles();
    void removeTile(const QString &name);
};
