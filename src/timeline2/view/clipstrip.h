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

    It can also show a range of the timeline between two handles, see setRange().
 */
class ClipStrip : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit ClipStrip(Monitor *monitor, QWidget *parent = nullptr);
    ~ClipStrip() override;

    /** @brief Show the handles for a range of the timeline. */
    void setRangeVisible(bool visible);

public Q_SLOTS:
    /** @param range first frame, and the first one that is not part of it any more */
    void setRange(const QPoint &range);
    /** @brief The current timeline or something in it changed. */
    void refresh();

Q_SIGNALS:
    /** @brief The user moves a handle.
        @param finished false until the mouse button is released */
    void rangeMoved(const QPoint &range, bool finished);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    bool viewportEvent(QEvent *event) override;

private:
    enum class Handle { None, Start, End };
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
    bool m_isRangeVisible{false};
    QPoint m_range;
    Handle m_dragged{Handle::None};
    /** Distance between the mouse and the middle of the handle */
    int m_dragOffset{0};
    /** Pictures are loaded one after another */
    QThreadPool m_loader;

    TimelineController *controller() const;
    QSize thumbnailSize() const;
    QRect itemRect(int index) const;
    int itemAt(const QPoint &position) const;
    /** @brief Clips have the same width, long and short ones. Inside of a clip, time passes evenly. */
    int xAt(int frame) const;
    int frameAt(int x) const;
    /** @brief The left edges of the clips and their start, and the right edge of the last clip. */
    QList<std::pair<int, int>> edges() const;
    QRect handleRect(Handle handle) const;
    Handle handleAt(const QPoint &position) const;
    void drawRange(QPainter &painter) const;
    void rebuild();
    void updateScrollBar();
    void updatePlayhead(int position);
    void loadThumbnail(const QString &address);
};
