/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "definitions.h"
#include "lib/audio/fftTools.h"
#include "timeline2/model/clipadjustments.hpp"

#include <QPolygonF>
#include <QWidget>

class SharedFrame;

/** @class EqualizerGraph
    @brief Shows how the equalizer changes low and high tones, with a point to drag for each of its bands.

    The sound that is being played is visible in the background, so the user can see where a tone is.
 */
class EqualizerGraph : public QWidget
{
    Q_OBJECT

public:
    using Band = ClipAdjustments::Band;
    using Bands = ClipAdjustments::Bands;

    explicit EqualizerGraph(QWidget *parent = nullptr);

    /** @brief Does nothing while the user is dragging a point. */
    void setBands(const Bands &bands);
    /** @brief What all bands together do to a tone, in decibels. */
    static double response(const Bands &bands, double frequency);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public Q_SLOTS:
    /** @brief Show the sound of a frame. */
    void showSound(const SharedFrame &frame);
    void clearSound();

Q_SIGNALS:
    /** @brief The user moved a point.
     *  @param finished false while the user is still dragging it */
    void bandChanged(int index, double frequency, double gain, bool finished);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    Bands m_bands{ClipAdjustments::neutralBands()};
    /** @brief The point below the mouse and the one that is being dragged, or -1. */
    int m_hovered{-1};
    int m_dragged{-1};
    /** @brief From the mouse to the center of the dragged point. */
    QPointF m_grip;
    bool m_moved{false};
    /** @brief The last sound that was played, mixed to one channel. */
    audioShortVector m_samples;
    int m_sampleRate{48000};
    /** @brief The loudness of all tones up to half of the sample rate, in decibels below the maximum. */
    QVector<float> m_spectrum;
    QVector<float> m_levels;
    FFTTools m_fft;
    // The response changes only with the controls or plot geometry.
    QRectF m_responseArea;
    QPolygonF m_response;
    QPolygonF m_fill;

    /** @brief The area of the curve, without the texts around it. */
    QRectF plot() const;
    double xOf(double frequency) const;
    double yOf(double gain) const;
    double frequencyAt(double x) const;
    double gainAt(double y) const;
    QPointF pointOf(int index) const;
    int pointAt(const QPointF &position) const;
    void setHovered(int index);
    void moveBand(int index, const Band &band, bool finished);
};
