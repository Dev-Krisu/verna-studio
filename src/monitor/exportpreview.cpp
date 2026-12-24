/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "exportpreview.h"
#include "core.h"
#include "monitor.h"
#include "monitormanager.h"
#include "profiles/profilemodel.hpp"
#include "scopes/sharedframe.h"

#include <QPainter>

namespace {

/** The largest rectangle with these proportions in the middle of an area */
QRectF fitted(const QSizeF &proportions, const QRectF &area, Qt::AspectRatioMode mode = Qt::KeepAspectRatio)
{
    QRectF result(QPointF(), proportions.scaled(area.size(), mode));
    result.moveCenter(area.center());
    return result;
}

} // namespace

ExportPreview::ExportPreview(Monitor *monitor)
    : QWidget(monitor)
    , m_monitor(monitor)
{
    // A click still plays the video
    setAttribute(Qt::WA_TransparentForMouseEvents);
    hide();
    monitor->addOverlay(this);
}

void ExportPreview::setSettings(const ExportSettings &settings)
{
    m_settings = settings;
    refresh();
}

void ExportPreview::setActive(bool active)
{
    m_active = active;
    refresh();
}

void ExportPreview::refresh()
{
    const std::unique_ptr<ProfileModel> &profile = pCore->getCurrentProfile();
    const QSize film(qRound(profile->height() * profile->dar()), profile->height());
    const QSize frame = m_settings.frameSize(film);
    const bool isOtherShape = qAbs(double(frame.width()) / frame.height() - double(film.width()) / film.height()) > 0.02;
    const bool show = m_active && m_settings.hasPicture() && isOtherShape;
    if (show && m_image.isNull()) {
        connect(pCore->monitorManager(), &MonitorManager::frameDisplayed, this, &ExportPreview::showFrame, Qt::UniqueConnection);
        // Get the current picture
        m_monitor->refreshMonitor();
    } else if (!show) {
        disconnect(pCore->monitorManager(), &MonitorManager::frameDisplayed, this, &ExportPreview::showFrame);
        m_image = {};
        m_blurred = {};
    }
    setVisible(show && !m_image.isNull());
    update();
}

void ExportPreview::showFrame(const SharedFrame &frame)
{
    if (!m_monitor->isActive() || !frame.is_valid()) {
        return;
    }
    const uint8_t *pixels = frame.get_image(mlt_image_rgba);
    const int width = frame.get_image_width();
    const int height = frame.get_image_height();
    if (!pixels || width <= 0 || height <= 0) {
        return;
    }
    m_image = QImage(pixels, width, height, width * 4, QImage::Format_RGBA8888).copy();
    m_blurred = m_image.scaled(width / 4, height / 4).scaled(24, 24, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    show();
    update();
}

void ExportPreview::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QRectF screen(m_monitor->pictureRect());
    painter.fillRect(screen, palette().window());
    if (m_image.isNull()) {
        return;
    }
    const std::unique_ptr<ProfileModel> &profile = pCore->getCurrentProfile();
    const QSize film(qRound(profile->height() * profile->dar()), profile->height());
    const QRectF frame = fitted(m_settings.frameSize(film), screen);
    painter.setClipRect(frame);
    painter.fillRect(frame, Qt::black);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    if (m_settings.background == ExportSettings::Background::Crop) {
        painter.drawImage(fitted(film, frame, Qt::KeepAspectRatioByExpanding), m_image);
        return;
    }
    if (m_settings.background == ExportSettings::Background::Blur) {
        painter.drawImage(fitted(film, frame, Qt::KeepAspectRatioByExpanding), m_blurred);
    }
    painter.drawImage(fitted(film, frame), m_image);
}
