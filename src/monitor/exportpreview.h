/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "render/exportsettings.h"

#include <QImage>
#include <QWidget>

class Monitor;
class SharedFrame;

/** @class ExportPreview
    @brief Shows the picture of the project monitor in the format of the export.

    It covers the picture of the monitor, but only while the format is another one than that of the project.
 */
class ExportPreview : public QWidget
{
    Q_OBJECT

public:
    explicit ExportPreview(Monitor *monitor);

    void setSettings(const ExportSettings &settings);
    /** @brief The preview is only wanted in the Export workspace. */
    void setActive(bool active);
    /** @brief The format of the project can be another one now. */
    void refresh();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Monitor *m_monitor;
    ExportSettings m_settings;
    bool m_active{false};
    QImage m_image;
    /** The same picture, very small. Enlarging it again blurs it. */
    QImage m_blurred;

    void showFrame(const SharedFrame &frame);
};
