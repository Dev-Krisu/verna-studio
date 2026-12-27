/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "tilegallery.h"
#include "style/vernastyle.h"

#include <KAcceleratorManager>
#include <QAbstractButton>
#include <QApplication>
#include <QDrag>
#include <QEvent>
#include <QImageReader>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QMovie>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <algorithm>
#include <memory>

namespace {
constexpr int Margin = 10;
constexpr int Gap = 8;
constexpr int SmallestTile = 92;
constexpr int TextGap = 4;
constexpr int RowPadding = 7;
constexpr int PlusSize = 20;
} // namespace

class GalleryTile : public QAbstractButton
{
public:
    GalleryTile(const TileGallery::Tile &tile, QWidget *parent)
        : QAbstractButton(parent)
        , m_tile(tile)
    {
        // This custom painter displays plain text, without Qt mnemonic processing.
        KAcceleratorManager::setNoAccel(this);
        setAccessibleName(tile.name);
        setAccessibleDescription(tile.description);
        setToolTip(tile.description);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::TabFocus);
    }

    bool isRow() const { return m_tile.picture.isEmpty() && !m_tile.draw; }

    int heightForWidth(int width) const override
    {
        return isRow() ? 2 * fontMetrics().height() + 2 * RowPadding : width * 9 / 16 + TextGap + fontMetrics().height();
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QAbstractButton::enterEvent(event);
        if (m_tile.picture.isEmpty()) {
            return;
        }
        auto movie = std::make_unique<QMovie>(m_tile.picture);
        if (movie->isValid() && movie->frameCount() > 1) {
            m_movie = std::move(movie);
            connect(m_movie.get(), &QMovie::frameChanged, this, qOverload<>(&QWidget::update));
            m_movie->start();
        }
    }

    void leaveEvent(QEvent *event) override
    {
        QAbstractButton::leaveEvent(event);
        stopMovie();
    }

    void hideEvent(QHideEvent *event) override
    {
        QAbstractButton::hideEvent(event);
        stopMovie();
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        m_pressed = event->position().toPoint();
        QAbstractButton::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!isDown() || m_tile.mimeType.isEmpty() || !(event->buttons() & Qt::LeftButton) ||
            (event->position().toPoint() - m_pressed).manhattanLength() < QApplication::startDragDistance()) {
            QAbstractButton::mouseMoveEvent(event);
            return;
        }
        // The end of a drag is not a click
        setDown(false);
        auto *content = new QMimeData;
        content->setData(m_tile.mimeType, m_tile.id.toUtf8());
        auto *drag = new QDrag(this);
        drag->setMimeData(content);
        const QPixmap ghost = dragPicture();
        drag->setPixmap(ghost);
        // Next to the cursor, so that the place in the timeline can be seen
        drag->setHotSpot(QPoint(-10, -6));
        stopMovie();
        drag->exec(Qt::CopyAction);
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const bool marked = underMouse() || hasFocus();
        const QColor accent = palette().color(QPalette::Highlight);
        if (isRow()) {
            painter.setPen(hasFocus() ? QPen(accent, 1) : QPen(Qt::NoPen));
            painter.setBrush(underMouse() ? VernaStyle::hoverColor(palette()) : VernaStyle::fieldColor(palette()));
            painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), VernaStyle::ControlRadius, VernaStyle::ControlRadius);
            const int lineHeight = fontMetrics().height();
            const QRect name(RowPadding + 2, RowPadding, width() - 2 * RowPadding - 4 - (marked ? PlusSize + 4 : 0), lineHeight);
            painter.setPen(palette().color(QPalette::WindowText));
            painter.drawText(name, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(m_tile.name, Qt::ElideRight, name.width()));
            painter.setPen(VernaStyle::dimmedTextColor(palette()));
            painter.drawText(name.translated(0, lineHeight), Qt::AlignLeft | Qt::AlignVCenter,
                             fontMetrics().elidedText(m_tile.description.simplified(), Qt::ElideRight, name.width()));
            if (marked) {
                drawPlus(painter, QRectF(width() - PlusSize - RowPadding, (height() - PlusSize) / 2., PlusSize, PlusSize));
            }
            return;
        }
        const QRectF frame(0, 0, width(), width() * 9 / 16);
        QPainterPath shape;
        shape.addRoundedRect(frame, VernaStyle::ControlRadius, VernaStyle::ControlRadius);
        painter.save();
        painter.setClipPath(shape);
        painter.fillRect(frame, VernaStyle::fieldColor(palette()));
        const QPixmap picture = m_movie ? m_movie->currentPixmap() : still();
        if (!picture.isNull()) {
            painter.drawPixmap(frame, picture, QRectF(picture.rect()));
        }
        painter.restore();
        if (marked) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(accent, 2));
            painter.drawRoundedRect(frame.adjusted(1, 1, -1, -1), VernaStyle::ControlRadius - 1, VernaStyle::ControlRadius - 1);
            drawPlus(painter, QRectF(frame.right() - PlusSize - 5, frame.bottom() - PlusSize - 5, PlusSize, PlusSize));
        }
        const QRect name(0, int(frame.bottom()) + TextGap, width(), fontMetrics().height());
        painter.setPen(marked ? palette().color(QPalette::WindowText) : VernaStyle::dimmedTextColor(palette()));
        painter.drawText(name, Qt::AlignHCenter | Qt::AlignTop, fontMetrics().elidedText(m_tile.name, Qt::ElideRight, name.width()));
    }

private:
    TileGallery::Tile m_tile;
    QPixmap m_still;
    bool m_isLoaded{false};
    std::unique_ptr<QMovie> m_movie;
    QPoint m_pressed;

    /** The first frame. Only read when the tile becomes visible */
    const QPixmap &still()
    {
        if (m_tile.draw) {
            const QSize size = (QSizeF(width(), width() * 9 / 16) * devicePixelRatioF()).toSize();
            if (m_still.size() != size) {
                m_still = QPixmap::fromImage(m_tile.draw(size));
            }
        } else if (!m_isLoaded) {
            m_isLoaded = true;
            m_still = QPixmap::fromImageReader(std::make_unique<QImageReader>(m_tile.picture).get());
        }
        return m_still;
    }

    void stopMovie()
    {
        if (m_movie) {
            m_movie.reset();
            update();
        }
    }

    QPixmap dragPicture()
    {
        if (!isRow() && !still().isNull()) {
            return still().scaledToWidth(int(96 * devicePixelRatioF()), Qt::SmoothTransformation);
        }
        const QSize size(fontMetrics().horizontalAdvance(m_tile.name) + 2 * RowPadding, fontMetrics().height() + RowPadding);
        QPixmap label(size * devicePixelRatioF());
        label.setDevicePixelRatio(devicePixelRatioF());
        label.fill(palette().color(QPalette::Highlight));
        QPainter painter(&label);
        painter.setFont(font());
        painter.setPen(palette().color(QPalette::HighlightedText));
        painter.drawText(QRect(QPoint(), size), Qt::AlignCenter, m_tile.name);
        return label;
    }

    /** A click adds something */
    void drawPlus(QPainter &painter, const QRectF &circle) const
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().color(QPalette::Highlight));
        painter.drawEllipse(circle);
        painter.setPen(QPen(palette().color(QPalette::HighlightedText), 1.8, Qt::SolidLine, Qt::RoundCap));
        const QPointF center = circle.center();
        const double half = circle.width() * 0.24;
        painter.drawLine(center - QPointF(half, 0), center + QPointF(half, 0));
        painter.drawLine(center - QPointF(0, half), center + QPointF(0, half));
    }
};

TileGallery::TileGallery(QWidget *parent)
    : QScrollArea(parent)
    , m_content(new QWidget(this))
    , m_empty(new QLabel(m_content))
{
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_empty->setWordWrap(true);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setEnabled(false);
    setWidget(m_content);
}

void TileGallery::setSections(const QVector<Section> &sections, const QString &emptyText)
{
    for (const Group &group : std::as_const(m_groups)) {
        delete group.title;
        for (GalleryTile *tile : group.tiles) {
            tile->hide();
        }
    }
    m_groups.clear();
    for (const Section &section : sections) {
        if (section.tiles.isEmpty()) {
            continue;
        }
        Group group{nullptr, {}};
        if (!section.title.isEmpty()) {
            group.title = new QLabel(section.title, m_content);
            QFont font = group.title->font();
            font.setBold(true);
            group.title->setFont(font);
            group.title->show();
        }
        for (const Tile &item : section.tiles) {
            const QString key = item.picture.isEmpty() && !item.draw ? QLatin1Char('-') + item.id : item.id;
            GalleryTile *&tile = m_tiles[key];
            if (!tile) {
                tile = new GalleryTile(item, m_content);
                connect(tile, &QAbstractButton::clicked, this, [this, id = item.id]() { Q_EMIT chosen(id); });
            }
            if (!group.tiles.isEmpty()) {
                setTabOrder(group.tiles.constLast(), tile);
            } else if (!m_groups.isEmpty()) {
                setTabOrder(m_groups.constLast().tiles.constLast(), tile);
            }
            tile->show();
            group.tiles << tile;
        }
        m_groups << group;
    }
    m_empty->setText(emptyText);
    m_empty->setVisible(m_groups.isEmpty());
    arrange();
    verticalScrollBar()->setValue(0);
}

void TileGallery::resizeEvent(QResizeEvent *event)
{
    QScrollArea::resizeEvent(event);
    arrange();
}

bool TileGallery::event(QEvent *event)
{
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        QMetaObject::invokeMethod(this, &TileGallery::arrange, Qt::QueuedConnection);
    }
    return QScrollArea::event(event);
}

void TileGallery::arrange()
{
    const int width = viewport()->width();
    const int available = std::max(SmallestTile, width - 2 * Margin);
    const int columns = std::max(1, (available + Gap) / (SmallestTile + Gap));
    const double tileWidth = double(available - (columns - 1) * Gap) / columns;
    int y = Margin;
    if (m_groups.isEmpty()) {
        const int height = m_empty->heightForWidth(available);
        m_empty->setGeometry(Margin, 3 * Margin, available, height);
        y += 2 * Margin + height;
    }
    for (const Group &group : std::as_const(m_groups)) {
        if (group.title) {
            const int height = group.title->sizeHint().height();
            group.title->setGeometry(Margin, y, available, height);
            y += height + Gap - 2;
        }
        int column = 0;
        int lineHeight = 0;
        for (GalleryTile *tile : group.tiles) {
            // Finish a partial row of pictures before a full-width search result.
            if (tile->isRow() && column > 0) {
                column = 0;
                y += lineHeight + Gap;
            }
            const int left = tile->isRow() ? 0 : qRound(column * (tileWidth + Gap));
            const int right = tile->isRow() ? available : qRound(column * (tileWidth + Gap) + tileWidth);
            const int height = tile->heightForWidth(right - left);
            lineHeight = column == 0 ? height : std::max(lineHeight, height);
            tile->setGeometry(Margin + left, y, right - left, height);
            if (tile->isRow() || ++column == columns) {
                column = 0;
                y += lineHeight + (tile->isRow() ? Gap / 2 : Gap);
            }
        }
        if (column > 0) {
            y += lineHeight + Gap;
        }
        y += Gap;
    }
    m_content->resize(width, std::max(y, viewport()->height()));
}
