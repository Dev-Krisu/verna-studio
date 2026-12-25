/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "tilegallery.h"

#include <QWidget>

class AssetListWidget;
class QLineEdit;
class QStackedWidget;
class QToolButton;

/** @class AssetGallery
    @brief The Effects and Transitions panels: a selection of tiles with pictures, and the complete list behind a button.

    The search looks through everything: matching tiles come first, then all other effects or transitions.
 */
class AssetGallery : public QWidget
{
    Q_OBJECT
public:
    enum class Kind { Effects, Transitions };

    /** @param list the complete list, this widget becomes its parent */
    AssetGallery(Kind kind, AssetListWidget *list, QWidget *parent = nullptr);

    QLineEdit *searchLine() const { return m_search; }

    /** @brief Show the effects for sound instead of those for pictures */
    void setSoundOnly(bool sound);

    /** @brief The type of the data of a dragged transition. Such a transition always goes between two clips */
    static QString transitionMimeType();

Q_SIGNALS:
    void chosen(const QString &id);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Kind m_kind;
    AssetListWidget *m_list;
    QLineEdit *m_search;
    QToolButton *m_all;
    QStackedWidget *m_pages;
    TileGallery *m_gallery;
    /** The tiles with pictures, only what is available on this computer */
    QVector<TileGallery::Section> m_selection;
    bool m_soundOnly{false};

    void refresh();
    /** @brief All assets that contain this text and are not in the selection */
    QVector<TileGallery::Tile> otherAssets(const QString &text) const;
};
