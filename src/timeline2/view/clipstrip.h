/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QAbstractScrollArea>
#include <QHash>
#include <QPixmap>
#include <QPointer>
#include <QThreadPool>
#include <QTimer>

class Monitor;
class TimelineController;
class TimelineItemModel;

/** @class ClipStrip
    @brief The clips of the timeline as a row of small pictures, in the order in which they are played.

    It takes less space than the timeline and is used where clips are only selected, not arranged. Clicking a clip does the
    same as in the timeline: it's selected, and the playhead moves there unless it is already inside.
 */
class ClipStrip : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit ClipStrip(Monitor *monitor, QWidget *parent = nullptr);
    ~ClipStrip() override;

public Q_SLOTS:
    /** @brief The current timeline or something in it changed. */
    void refresh();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    bool viewportEvent(QEvent *event) override;

private:
    struct Item
    {
        int clip;
        QString name;
        QString track;
        /** The uppermost track is 0 */
        int level;
        int start;
        int end;
        /** Address of the picture, empty if there is none */
        QString thumbnail;
        /** Shown instead of a picture, for color clips */
        QColor color;
    };

    Monitor *m_monitor;
    QPointer<TimelineItemModel> m_model;
    QList<Item> m_items;
    /** Item at the playhead, or -1 */
    int m_current{-1};
    /** The last clip that was clicked, where a range of clips begins */
    int m_anchor{-1};
    QHash<QString, QPixmap> m_thumbnails;
    /** Clips change in many small steps, wait for the last one */
    QTimer m_refreshTimer;
    /** Pictures are loaded one after another */
    QThreadPool m_loader;

    TimelineController *controller() const;
    QSize thumbnailSize() const;
    QRect itemRect(int index) const;
    int itemAt(const QPoint &position) const;
    void rebuild();
    void updateScrollBar();
    void updatePlayhead(int position);
    void loadThumbnail(const QString &address);
};
