/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clipstrip.h"
#include "core.h"
#include "mainwindow.h"
#include "monitor/monitor.h"
#include "style/vernastyle.h"
#include "timeline2/model/clipadjustments.hpp"
#include "timeline2/model/timelineitemmodel.hpp"
#include "timeline2/view/timelinecontroller.h"
#include "timeline2/view/timelinewidget.h"
#include "utils/qcolorutils.h"

#include <KLocalizedString>
#include <QFontDatabase>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QScrollBar>
#include <QToolTip>
#include <QtConcurrentRun>
#include <algorithm>

namespace {
constexpr int ThumbnailHeight = 44;
constexpr int Margin = 10;
constexpr int Spacing = 6;
constexpr int CornerRadius = 4;
constexpr int HandleWidth = 8;
} // namespace

ClipStrip::ClipStrip(Monitor *monitor, QWidget *parent)
    : QAbstractScrollArea(parent)
    , m_monitor(monitor)
{
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    setAccessibleName(i18n("Clips of the timeline"));
    viewport()->setAutoFillBackground(false);
    // There is always enough space for the scroll bar, so that nothing below moves
    setFixedHeight(Margin / 2 + ThumbnailHeight + 2 + fontMetrics().height() + horizontalScrollBar()->sizeHint().height() + 2);

    m_loader.setMaxThreadCount(1);
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(50);
    connect(&m_refreshTimer, &QTimer::timeout, this, &ClipStrip::rebuild);
    connect(m_monitor, &Monitor::seekPosition, this, &ClipStrip::updatePlayhead);
}

ClipStrip::~ClipStrip()
{
    m_loader.clear();
}

TimelineController *ClipStrip::controller() const
{
    TimelineWidget *timeline = pCore->window()->getCurrentTimeline();
    return timeline ? timeline->controller() : nullptr;
}

QSize ClipStrip::thumbnailSize() const
{
    // Very wide or tall projects are cropped
    const double proportions = qBound(0.8, pCore->getCurrentDar(), 1.9);
    return QSize(qRound(ThumbnailHeight * proportions), ThumbnailHeight);
}

QRect ClipStrip::itemRect(int index) const
{
    const QSize size = thumbnailSize();
    return QRect(Margin + index * (size.width() + Spacing) - horizontalScrollBar()->value(), Margin / 2, size.width(),
                 size.height() + 2 + fontMetrics().height());
}

int ClipStrip::itemAt(const QPoint &position) const
{
    for (int i = 0; i < m_items.size(); i++) {
        if (itemRect(i).contains(position)) {
            return i;
        }
    }
    return -1;
}

QList<std::pair<int, int>> ClipStrip::edges() const
{
    QList<std::pair<int, int>> result;
    int end = 0;
    for (int i = 0; i < m_items.size(); i++) {
        // Between two pictures
        result.append({itemRect(i).left() - Spacing / 2, m_items.at(i).start});
        end = qMax(end, m_items.at(i).end);
    }
    if (!result.isEmpty()) {
        // Sound can be longer than the picture, and there can be nothing at the beginning
        result.first().second = 0;
        result.append({itemRect(int(m_items.size()) - 1).right() + 1 + Spacing / 2, qMax(end, m_model ? m_model->duration() : 0)});
    }
    return result;
}

int ClipStrip::xAt(int frame) const
{
    const QList<std::pair<int, int>> all = edges();
    for (int i = 1; i < all.size(); i++) {
        const auto &[left, start] = all.at(i - 1);
        const auto &[right, end] = all.at(i);
        if (frame <= start) {
            return left;
        }
        if (frame < end) {
            return left + qRound(double(right - left) * (frame - start) / (end - start));
        }
    }
    return all.isEmpty() ? 0 : all.last().first;
}

int ClipStrip::frameAt(int x) const
{
    // It is easier to hit the start or end of a clip
    constexpr int SnapDistance = 6;
    const QList<std::pair<int, int>> all = edges();
    for (int i = 0; i < all.size(); i++) {
        if (x <= all.at(i).first + SnapDistance) {
            if (i == 0 || x >= all.at(i).first - SnapDistance) {
                return all.at(i).second;
            }
            const auto &[left, start] = all.at(i - 1);
            const auto &[right, end] = all.at(i);
            return start + qRound(double(end - start) * (x - left) / (right - left));
        }
    }
    return all.isEmpty() ? 0 : all.last().second;
}

QRect ClipStrip::handleRect(Handle handle) const
{
    const int x = xAt(handle == Handle::Start ? m_range.x() : m_range.y());
    return QRect(x - HandleWidth / 2, Margin / 2 - 2, HandleWidth, ThumbnailHeight + 4);
}

ClipStrip::Handle ClipStrip::handleAt(const QPoint &position) const
{
    if (!m_isRangeVisible || m_items.isEmpty()) {
        return Handle::None;
    }
    // The area for the mouse is larger. A very short range must still be possible to enlarge.
    const QRect start = handleRect(Handle::Start).adjusted(-6, -4, 2, 4);
    const QRect end = handleRect(Handle::End).adjusted(-2, -4, 6, 4);
    if (end.contains(position)) {
        return Handle::End;
    }
    return start.contains(position) ? Handle::Start : Handle::None;
}

void ClipStrip::setRangeVisible(bool visible)
{
    m_isRangeVisible = visible;
    m_dragged = Handle::None;
    viewport()->setMouseTracking(visible);
    viewport()->unsetCursor();
    viewport()->update();
}

void ClipStrip::setRange(const QPoint &range)
{
    if (range != m_range) {
        m_range = range;
        viewport()->update();
    }
}

void ClipStrip::refresh()
{
    if (isVisible()) {
        m_refreshTimer.start();
    }
}

void ClipStrip::rebuild()
{
    TimelineWidget *timeline = pCore->window()->getCurrentTimeline();
    const std::shared_ptr<TimelineItemModel> model = timeline ? timeline->model() : nullptr;
    if (m_model != model.get()) {
        if (m_model) {
            disconnect(m_model, nullptr, this, nullptr);
        }
        m_model = model.get();
        m_thumbnails.clear();
        m_anchor = -1;
        if (m_model) {
            connect(m_model, &QAbstractItemModel::rowsInserted, this, &ClipStrip::refresh);
            connect(m_model, &QAbstractItemModel::rowsRemoved, this, &ClipStrip::refresh);
            connect(m_model, &QAbstractItemModel::rowsMoved, this, &ClipStrip::refresh);
            connect(m_model, &QAbstractItemModel::modelReset, this, &ClipStrip::refresh);
            connect(m_model, &QAbstractItemModel::dataChanged, this, &ClipStrip::refresh);
        }
    }

    m_items.clear();
    if (m_model) {
        int level = 0;
        for (int track = m_model->getTopVideoTrackIndex(); m_model->isTrack(track) && !m_model->isAudioTrack(track);
             track = m_model->getPreviousVideoTrackIndex(track), level++) {
            const QString trackName = m_model->getTrackTagById(track);
            const std::unordered_set<int> clips = m_model->getItemsInRange(track, 0, -1, false);
            for (int clip : clips) {
                const QModelIndex index = m_model->makeClipIndexFromID(clip);
                const auto value = [&](int role) { return m_model->data(index, role); };
                const int start = m_model->getClipPosition(clip);
                Item item{clip, value(TimelineModel::NameRole).toString(), trackName, level, start, start + m_model->getClipPlaytime(clip), {}, {}};
                const auto type = value(TimelineModel::TypeRole).value<ClipType::ProducerType>();
                if (type == ClipType::Color) {
                    item.color = QColorUtils::stringToColor(value(TimelineModel::ResourceRole).toString());
                } else if (const QString path = value(TimelineModel::ClipThumbRole).toString(); !path.isEmpty()) {
                    int frame = 0;
                    if (type != ClipType::Image && type != ClipType::Text && type != ClipType::TextTemplate) {
                        const double speed = m_model->getClipSpeed(clip);
                        const int in = m_model->getClipIn(clip);
                        // A reversed clip starts at the end of its source
                        frame = speed < 0 ? qMax(0, qRound((value(TimelineModel::MaxDurationRole).toInt() - in) * -speed - 1)) : qRound(in * speed);
                    }
                    item.thumbnail = path + QString::number(frame);
                }
                m_items << item;
            }
        }
        // Clips on upper tracks come after the clips that they cover
        std::sort(m_items.begin(), m_items.end(),
                  [](const Item &first, const Item &second) { return std::pair(first.start, -first.level) < std::pair(second.start, -second.level); });
    }
    m_current = -1;
    updateScrollBar();
    updatePlayhead(m_monitor->position());
    viewport()->update();
}

void ClipStrip::updateScrollBar()
{
    const int width = m_items.isEmpty() ? 0 : itemRect(int(m_items.size()) - 1).right() + 1 + horizontalScrollBar()->value() + Margin;
    horizontalScrollBar()->setRange(0, qMax(0, width - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    horizontalScrollBar()->setSingleStep(thumbnailSize().width() + Spacing);
}

void ClipStrip::updatePlayhead(int position)
{
    if (!isVisible()) {
        return;
    }
    const auto isAtPlayhead = [position](const Item &item) { return item.start <= position && position < item.end; };
    int current = -1;
    for (int i = 0; i < m_items.size(); i++) {
        if (isAtPlayhead(m_items.at(i)) && (current == -1 || m_items.at(i).level < m_items.at(current).level)) {
            current = i;
        }
    }
    if (current == m_current) {
        return;
    }
    m_current = current;
    if (current != -1 && m_dragged == Handle::None) {
        const QRect rect = itemRect(current);
        const int hidden = rect.left() < Margin ? rect.left() - Margin : qMax(0, rect.right() + Margin - viewport()->width());
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + hidden);
    }
    viewport()->update();
}

void ClipStrip::loadThumbnail(const QString &address)
{
    // Only ask once, also if there is no picture
    m_thumbnails.insert(address, {});
    const QSize size = thumbnailSize() * devicePixelRatioF();
    auto *provider = static_cast<QQuickImageProvider *>(pCore->sharedQmlEngine()->imageProvider(QStringLiteral("thumbnail")));
    QtConcurrent::run(&m_loader,
                      [provider, address, size]() {
                          QSize originalSize;
                          const QImage image = provider->requestImage(address, &originalSize, QSize());
                          return image.isNull() ? image : image.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                      })
        .then(this, [this, address](const QImage &image) {
            if (!image.isNull() && m_thumbnails.contains(address)) {
                m_thumbnails.insert(address, QPixmap::fromImage(image));
                viewport()->update();
            }
        });
}

void ClipStrip::paintEvent(QPaintEvent *)
{
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QColor dimmed = VernaStyle::dimmedTextColor(palette());
    if (m_items.isEmpty() || !m_model) {
        painter.setPen(dimmed);
        painter.drawText(viewport()->rect(), Qt::AlignCenter, i18n("There are no clips in the timeline"));
        return;
    }
    const std::unordered_set<int> selection = m_model->getCurrentSelection();
    const QRect visible = viewport()->rect();
    for (int i = 0; i < m_items.size(); i++) {
        const QRect rect = itemRect(i);
        const Item &item = m_items.at(i);
        if (!rect.intersects(visible) || !m_model->isClip(item.clip)) {
            continue;
        }
        const QRect picture(rect.topLeft(), thumbnailSize());
        const bool isSelected = selection.count(item.clip) > 0;
        QPainterPath shape;
        shape.addRoundedRect(picture, CornerRadius, CornerRadius);
        painter.save();
        painter.setClipPath(shape);
        painter.fillRect(picture, item.color.isValid() ? item.color : VernaStyle::fieldColor(palette()));
        if (!item.thumbnail.isEmpty()) {
            if (!m_thumbnails.contains(item.thumbnail)) {
                loadThumbnail(item.thumbnail);
            }
            const QPixmap thumbnail = m_thumbnails.value(item.thumbnail);
            if (!thumbnail.isNull()) {
                QRect source(QPoint(), picture.size() * devicePixelRatioF());
                source.moveCenter(thumbnail.rect().center());
                painter.drawPixmap(picture, thumbnail, source);
            }
        }
        painter.restore();

        if (ClipAdjustments(std::static_pointer_cast<TimelineItemModel>(m_model->shared_from_this()), item.clip, item.start).hasColors()) {
            // Red, green and blue like the curves
            const double size = 5;
            QPointF center(picture.right() - 5, picture.top() + 6);
            for (const QColor &color : {QColor(0x5a, 0x9b, 0xff), QColor(0x4c, 0xd1, 0x64), QColor(0xff, 0x5c, 0x5c)}) {
                painter.setPen(QPen(QColor(0, 0, 0, 160), 1));
                painter.setBrush(color);
                painter.drawEllipse(center, size / 2, size / 2);
                center.rx() -= size;
            }
        }
        if (isSelected || i == m_current) {
            painter.setPen(QPen(isSelected ? palette().color(QPalette::Highlight) : dimmed, isSelected ? 2 : 1));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(picture).adjusted(0.5, 0.5, -0.5, -0.5), CornerRadius, CornerRadius);
        }
        painter.setPen(isSelected || i == m_current ? palette().color(QPalette::WindowText) : dimmed);
        const QRect label(picture.left(), picture.bottom() + 3, picture.width(), fontMetrics().height());
        painter.drawText(label, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(item.name, Qt::ElideRight, label.width()));
    }
    if (m_isRangeVisible) {
        drawRange(painter);
    }
}

void ClipStrip::drawRange(QPainter &painter) const
{
    const QRect start = handleRect(Handle::Start);
    const QRect end = handleRect(Handle::End);
    const int left = start.center().x();
    const int right = end.center().x();
    // What is not exported
    QColor cover = palette().color(QPalette::Window);
    cover.setAlpha(190);
    painter.fillRect(QRect(QPoint(0, 0), QPoint(left, viewport()->height())), cover);
    painter.fillRect(QRect(QPoint(right, 0), QPoint(viewport()->width(), viewport()->height())), cover);

    const QColor accent = palette().color(QPalette::Highlight);
    painter.setPen(QPen(accent, 2));
    painter.drawLine(left, start.top() + 1, right, start.top() + 1);
    painter.drawLine(left, start.bottom(), right, start.bottom());
    for (const QRect &handle : {start, end}) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(accent);
        painter.drawRoundedRect(handle, 3, 3);
        painter.setPen(QPen(palette().color(QPalette::HighlightedText), 1.5, Qt::SolidLine, Qt::RoundCap));
        const QPointF center = QRectF(handle).center();
        painter.drawLine(center - QPointF(0, 6), center + QPointF(0, 6));
    }
}

void ClipStrip::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateScrollBar();
}

void ClipStrip::showEvent(QShowEvent *event)
{
    QAbstractScrollArea::showEvent(event);
    rebuild();
}

void ClipStrip::mousePressEvent(QMouseEvent *event)
{
    if (const Handle handle = event->button() == Qt::LeftButton ? handleAt(event->position().toPoint()) : Handle::None; handle != Handle::None) {
        m_dragged = handle;
        m_dragOffset = event->position().toPoint().x() - handleRect(handle).center().x();
        return;
    }
    const int index = itemAt(event->position().toPoint());
    TimelineController *timeline = controller();
    if (event->button() != Qt::LeftButton || index == -1 || !timeline || !m_model || !m_model->isClip(m_items.at(index).clip)) {
        return;
    }
    const Item item = m_items.at(index);
    const auto anchor = std::find_if(m_items.cbegin(), m_items.cend(), [this](const Item &other) { return other.clip == m_anchor; });
    if (event->modifiers() & Qt::ControlModifier) {
        if (m_model->getCurrentSelection().count(item.clip) > 0) {
            m_model->requestRemoveFromSelection(item.clip);
            return;
        }
        m_model->requestAddToSelection(item.clip);
    } else if (event->modifiers() & Qt::ShiftModifier && anchor != m_items.cend()) {
        const int first = int(std::distance(m_items.cbegin(), anchor));
        std::unordered_set<int> range;
        for (int i = qMin(first, index); i <= qMax(first, index); i++) {
            range.insert(m_items.at(i).clip);
        }
        m_model->requestSetSelection(range);
    } else {
        m_model->requestAddToSelection(item.clip, true);
        m_anchor = item.clip;
    }
    viewport()->update();
    timeline->showAsset(item.clip);
    const int position = m_monitor->position();
    if (position < item.start || position >= item.end) {
        m_monitor->requestSeek(item.start);
    }
}

void ClipStrip::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint position = event->position().toPoint();
    if (m_dragged == Handle::None) {
        if (handleAt(position) == Handle::None) {
            viewport()->unsetCursor();
        } else {
            viewport()->setCursor(Qt::SizeHorCursor);
        }
        return;
    }
    // Reach the clips outside of the visible area
    QScrollBar *bar = horizontalScrollBar();
    bar->setValue(bar->value() + qMin(0, position.x() - Margin) / 2 + qMax(0, position.x() - viewport()->width() + Margin) / 2);
    // At least one frame
    const int frame = frameAt(position.x() - m_dragOffset);
    QPoint range = m_range;
    if (m_dragged == Handle::Start) {
        range.setX(qBound(0, frame, m_range.y() - 1));
    } else {
        range.setY(qMax(m_range.x() + 1, frame));
    }
    if (range == m_range) {
        return;
    }
    setRange(range);
    // Show where the video starts or ends
    const int shown = m_dragged == Handle::Start ? range.x() : range.y() - 1;
    m_monitor->requestSeek(shown);
    QToolTip::showText(event->globalPosition().toPoint(), pCore->timecode().getDisplayTimecodeFromFrames(shown, false), viewport());
    Q_EMIT rangeMoved(range, false);
}

void ClipStrip::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dragged != Handle::None) {
        m_dragged = Handle::None;
        QToolTip::hideText();
        Q_EMIT rangeMoved(m_range, true);
    }
}

void ClipStrip::wheelEvent(QWheelEvent *event)
{
    // Also scroll with a mouse that only has a normal wheel
    const QPoint delta = event->pixelDelta().isNull() ? event->angleDelta() : event->pixelDelta();
    horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (delta.x() != 0 ? delta.x() : delta.y()));
    event->accept();
}

bool ClipStrip::viewportEvent(QEvent *event)
{
    if (event->type() == QEvent::ToolTip && m_dragged == Handle::None) {
        auto *help = static_cast<QHelpEvent *>(event);
        const int index = itemAt(help->pos());
        if (index == -1) {
            QToolTip::hideText();
        } else {
            const Item &item = m_items.at(index);
            QToolTip::showText(help->globalPos(), i18nc("@info:tooltip name of a clip, track and position", "%1 (%2, %3)", item.name, item.track,
                                                        pCore->timecode().getDisplayTimecodeFromFrames(item.start, false)),
                               viewport(), itemRect(index));
        }
        return true;
    }
    return QAbstractScrollArea::viewportEvent(event);
}
