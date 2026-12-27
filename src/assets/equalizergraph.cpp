/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "equalizergraph.h"
#include "monitor/scopes/sharedframe.h"
#include "style/vernastyle.h"

#include <KLocalizedString>
#include <QEvent>
#include <QFontDatabase>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>

namespace {

constexpr double LowestFrequency = 20;
constexpr double HighestFrequency = 20000;
/** The highest point that can be reached, and what is visible */
constexpr double HighestGain = 12;
constexpr double VisibleGain = 15;
/** Points keep their order, the next one always has at least that many times its frequency */
constexpr double SmallestDistance = 1.25;

constexpr double PointRadius = 7;
/** Points are easy to hit */
constexpr double GripRadius = 18;

/** The shape of the effects in data/effects/soundtools.xml */
constexpr double PeakWidth = 1.4;
constexpr double ShelfSteepness = 0.7;
constexpr double ResponseSampleRate = 48000;

/** 85 ms, enough to tell low tones apart */
constexpr int SpectrumWindow = 4096;
constexpr float SilentLevel = -100;
constexpr float QuietLevel = -85;
constexpr float LoudLevel = -15;
/** How fast the spectrum goes down after a loud moment, in decibels per frame */
constexpr float Release = 3;

/** What a single band does to a tone. That is the formula of the audio effects in FFmpeg. */
double bandResponse(const EqualizerGraph::Band &band, int index, double frequency)
{
    const double amplitude = std::pow(10, band.gain / 40);
    const double omega = 2 * std::numbers::pi * band.frequency / ResponseSampleRate;
    const double sine = std::sin(omega);
    const double cosine = std::cos(omega);
    std::array<double, 3> b;
    std::array<double, 3> a;
    if (index == 0 || index == ClipAdjustments::BandCount - 1) {
        const double alpha = sine / (2 * ShelfSteepness);
        const double beta = 2 * std::sqrt(amplitude) * alpha;
        const double low = index == 0 ? 1 : -1;
        const double sum = amplitude + 1;
        const double difference = low * (amplitude - 1);
        b = {amplitude * (sum - difference * cosine + beta), 2 * amplitude * (difference - sum * cosine),
             amplitude * (sum - difference * cosine - beta)};
        a = {sum + difference * cosine + beta, -2 * (difference + sum * cosine), sum + difference * cosine - beta};
    } else {
        const double alpha = sine * std::sinh(std::numbers::ln2 / 2 * PeakWidth * omega / sine);
        b = {1 + alpha * amplitude, -2 * cosine, 1 - alpha * amplitude};
        a = {1 + alpha / amplitude, -2 * cosine, 1 - alpha / amplitude};
    }
    const std::complex<double> z = std::polar(1., -2 * std::numbers::pi * frequency / ResponseSampleRate);
    const auto value = [&z](const std::array<double, 3> &factors) { return std::abs(factors[0] + z * (factors[1] + z * factors[2])); };
    return 20 * std::log10(value(b) / value(a));
}

QString frequencyText(double frequency)
{
    return frequency < 1000 ? i18nc("@info frequency of a tone in hertz", "%1 Hz", qRound(frequency))
                            : i18nc("@info frequency of a tone in kilohertz", "%1 kHz", QString::number(frequency / 1000, 'f', 1));
}

QString gainText(double gain)
{
    return i18nc("@info how much louder a tone gets in decibels, %1 has a sign", "%1 dB", (gain > 0 ? QStringLiteral("+") : QString()) + QString::number(gain, 'f', 1));
}

} // namespace

EqualizerGraph::EqualizerGraph(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
    setToolTip(i18n("Low tones are on the left and high tones on the right. Drag a point up to make its tones louder, or sideways to choose others. "
                    "Double-click a point to reset it."));
}

QSize EqualizerGraph::sizeHint() const
{
    return {480, 200};
}

QSize EqualizerGraph::minimumSizeHint() const
{
    return {240, 120};
}

double EqualizerGraph::response(const Bands &bands, double frequency)
{
    double gain = 0;
    for (int index = 0; index < ClipAdjustments::BandCount; index++) {
        if (!qFuzzyIsNull(bands[index].gain)) {
            gain += bandResponse(bands[index], index, frequency);
        }
    }
    return gain;
}

void EqualizerGraph::setBands(const Bands &bands)
{
    if (m_dragged == -1 && m_bands != bands) {
        m_bands = bands;
        m_response.clear();
        update();
    }
}

QRectF EqualizerGraph::plot() const
{
    const int text = fontMetrics().height() + 4;
    return QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5 - text);
}

double EqualizerGraph::xOf(double frequency) const
{
    const QRectF area = plot();
    return area.left() + area.width() * std::log(frequency / LowestFrequency) / std::log(HighestFrequency / LowestFrequency);
}

double EqualizerGraph::frequencyAt(double x) const
{
    const QRectF area = plot();
    return LowestFrequency * std::pow(HighestFrequency / LowestFrequency, (x - area.left()) / area.width());
}

double EqualizerGraph::yOf(double gain) const
{
    const QRectF area = plot();
    return area.center().y() - area.height() / 2 * gain / VisibleGain;
}

double EqualizerGraph::gainAt(double y) const
{
    const QRectF area = plot();
    return (area.center().y() - y) * 2 / area.height() * VisibleGain;
}

QPointF EqualizerGraph::pointOf(int index) const
{
    return {xOf(m_bands[index].frequency), yOf(m_bands[index].gain)};
}

int EqualizerGraph::pointAt(const QPointF &position) const
{
    int closest = -1;
    double smallest = GripRadius;
    for (int index = 0; index < ClipAdjustments::BandCount; index++) {
        const QPointF distance = pointOf(index) - position;
        const double length = std::hypot(distance.x(), distance.y());
        if (length < smallest) {
            smallest = length;
            closest = index;
        }
    }
    return closest;
}

void EqualizerGraph::setHovered(int index)
{
    if (m_hovered != index) {
        m_hovered = index;
        setCursor(index == -1 ? Qt::ArrowCursor : Qt::SizeAllCursor);
        update();
    }
}

void EqualizerGraph::moveBand(int index, const Band &band, bool finished)
{
    m_bands[index] = band;
    m_response.clear();
    update();
    Q_EMIT bandChanged(index, band.frequency, band.gain, finished);
}

void EqualizerGraph::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_dragged = pointAt(event->position());
    m_moved = false;
    if (m_dragged != -1) {
        m_grip = pointOf(m_dragged) - event->position();
        update();
    }
}

void EqualizerGraph::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragged == -1) {
        setHovered(pointAt(event->position()));
        return;
    }
    const QPointF position = event->position() + m_grip;
    const double lowest = m_dragged == 0 ? LowestFrequency : m_bands[m_dragged - 1].frequency * SmallestDistance;
    const double highest = m_dragged == ClipAdjustments::BandCount - 1 ? HighestFrequency / SmallestDistance : m_bands[m_dragged + 1].frequency / SmallestDistance;
    double gain = std::round(10 * qBound(-HighestGain, gainAt(position.y()), HighestGain)) / 10;
    if (qAbs(gain) < 0.4) {
        // It is easy to find the middle again
        gain = 0;
    }
    const Band band{std::round(qBound(std::ceil(lowest), frequencyAt(position.x()), std::floor(highest))), gain};
    if (band != m_bands[m_dragged]) {
        m_moved = true;
        moveBand(m_dragged, band, false);
    }
}

void EqualizerGraph::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || m_dragged == -1) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    const int index = std::exchange(m_dragged, -1);
    setHovered(pointAt(event->position()));
    update();
    if (m_moved) {
        moveBand(index, m_bands[index], true);
    }
}

void EqualizerGraph::mouseDoubleClickEvent(QMouseEvent *event)
{
    const int index = pointAt(event->position());
    if (event->button() != Qt::LeftButton || index == -1) {
        QWidget::mouseDoubleClickEvent(event);
        return;
    }
    Band band = ClipAdjustments::neutralBands()[index];
    // The neighbors can be where the point was in the beginning
    if (index > 0) {
        band.frequency = qMax(band.frequency, std::ceil(m_bands[index - 1].frequency * SmallestDistance));
    }
    if (index < ClipAdjustments::BandCount - 1) {
        band.frequency = qMin(band.frequency, std::floor(m_bands[index + 1].frequency / SmallestDistance));
    }
    if (band != m_bands[index]) {
        moveBand(index, band, true);
    }
}

void EqualizerGraph::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    if (m_dragged == -1) {
        setHovered(-1);
    }
}

void EqualizerGraph::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
        m_dragged = -1;
        update();
    }
}

void EqualizerGraph::showSound(const SharedFrame &frame)
{
    if (!isVisible() || !frame.is_valid() || frame.get_audio_samples() <= 0) {
        return;
    }
    // Conversions need a copy
    Mlt::Frame copy = frame.clone(true, false, false);
    mlt_audio_format format = mlt_audio_s16;
    int frequency = frame.get_audio_frequency();
    int channels = frame.get_audio_channels();
    int count = frame.get_audio_samples();
    const auto *samples = static_cast<const qint16 *>(copy.get_audio(format, frequency, channels, count));
    if (!samples || format != mlt_audio_s16 || channels <= 0 || count <= 0 || frequency <= 0) {
        return;
    }
    if (m_sampleRate != frequency) {
        clearSound();
        m_sampleRate = frequency;
    }
    // Downmix only the samples that will actually enter the FFT.
    const int added = std::min(count, SpectrumWindow);
    const int keep = SpectrumWindow - added;
    if (m_samples.size() > keep) {
        m_samples.remove(0, m_samples.size() - keep);
    }
    m_samples.reserve(SpectrumWindow);
    for (qsizetype i = count - added; i < count; i++) {
        qint64 sum = 0;
        for (int channel = 0; channel < channels; channel++) {
            sum += samples[i * channels + channel];
        }
        m_samples << qint16(sum / channels);
    }
    m_levels.resize(SpectrumWindow / 2);
    m_fft.fftNormalized(m_samples, 0, 1, m_levels.data(), FFTTools::Window_Hamming, SpectrumWindow);
    m_spectrum.resize(m_levels.size(), SilentLevel);
    for (qsizetype i = 0; i < m_levels.size(); i++) {
        const float level = std::isfinite(m_levels.at(i)) ? m_levels.at(i) : SilentLevel;
        m_spectrum[i] = qMax(level, m_spectrum.at(i) - Release);
    }
    update();
}

void EqualizerGraph::clearSound()
{
    m_samples.clear();
    if (!m_spectrum.isEmpty()) {
        m_spectrum.clear();
        update();
    }
}

void EqualizerGraph::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF area = plot();
    if (area.isEmpty()) {
        return;
    }
    const QColor accent = palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::Highlight);
    const QColor dimmed = VernaStyle::dimmedTextColor(palette());
    const QColor line = VernaStyle::lineColor(palette());

    QPainterPath frame;
    frame.addRoundedRect(area, VernaStyle::ControlRadius, VernaStyle::ControlRadius);
    painter.fillPath(frame, VernaStyle::fieldColor(palette()));
    painter.save();
    painter.setClipPath(frame);

    // Louder tones reach higher
    if (!m_spectrum.isEmpty()) {
        QPolygonF sound;
        sound << area.bottomLeft();
        const double binWidth = m_sampleRate / 2. / double(m_spectrum.size());
        for (double x = area.left(); x <= area.right(); x += 2) {
            const double first = frequencyAt(x) / binWidth;
            const double last = frequencyAt(x + 2) / binWidth;
            const int lower = int(first);
            float level = SilentLevel;
            if (lower + 1 < m_spectrum.size()) {
                // Low tones are less than one value apart
                const float part = float(first - lower);
                level = m_spectrum.at(lower) * (1 - part) + m_spectrum.at(lower + 1) * part;
                for (int bin = lower + 1; bin <= last && bin < m_spectrum.size(); bin++) {
                    level = qMax(level, m_spectrum.at(bin));
                }
            }
            const float height = qBound(0.f, (level - QuietLevel) / (LoudLevel - QuietLevel), 1.f);
            sound << QPointF(x, area.bottom() - area.height() * height);
        }
        sound << area.bottomRight();
        QColor color = dimmed;
        color.setAlphaF(0.28f);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawPolygon(sound);
    }

    painter.setPen(QPen(line, 1));
    for (double frequency : {100., 1000., 10000.}) {
        painter.drawLine(QPointF(xOf(frequency), area.top()), QPointF(xOf(frequency), area.bottom()));
    }
    for (double gain : {-10., 0., 10.}) {
        painter.drawLine(QPointF(area.left(), yOf(gain)), QPointF(area.right(), yOf(gain)));
    }

    if (m_response.isEmpty() || m_responseArea != area) {
        m_responseArea = area;
        m_response.clear();
        for (double x = area.left(); x < area.right() + 2; x += 2) {
            m_response << QPointF(x, yOf(response(m_bands, frequencyAt(x))));
        }
        m_fill = m_response;
        m_fill << QPointF(m_response.last().x(), yOf(0)) << QPointF(area.left(), yOf(0));
    }
    QColor light = accent;
    light.setAlphaF(0.18f);
    painter.setPen(Qt::NoPen);
    painter.setBrush(light);
    painter.drawPolygon(m_fill);
    painter.setPen(QPen(accent, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(m_response);
    painter.restore();

    // The names stay where the points are in the beginning, only moved to the left when the next name needs the room
    static const QStringList names{i18nc("@label very low tones of an equalizer", "Bass"), i18nc("@label low tones of an equalizer", "Warmth"),
                                   i18nc("@label middle tones of an equalizer", "Voice"), i18nc("@label high tones of an equalizer", "Clarity"),
                                   i18nc("@label very high tones of an equalizer", "Air")};
    const ClipAdjustments::Bands neutral = ClipAdjustments::neutralBands();
    painter.setPen(dimmed);
    double right = area.right();
    for (int index = ClipAdjustments::BandCount - 1; index >= 0; index--) {
        const double width = fontMetrics().horizontalAdvance(names.at(index)) + 2;
        const double x = qBound(area.left(), xOf(neutral[index].frequency) - width / 2, qMax(area.left(), right - width));
        painter.drawText(QRectF(x, area.bottom(), width, height() - area.bottom()), Qt::AlignCenter, names.at(index));
        right = x - 4;
    }

    const int active = !isEnabled() ? -1 : m_dragged != -1 ? m_dragged : m_hovered;
    for (int index = 0; index < ClipAdjustments::BandCount; index++) {
        painter.setPen(QPen(index == active ? palette().color(QPalette::Text) : VernaStyle::fieldColor(palette()), 2));
        painter.setBrush(accent);
        painter.drawEllipse(pointOf(index), PointRadius, PointRadius);
    }
    if (active != -1) {
        const QString text = frequencyText(m_bands[active].frequency) + QStringLiteral("  ") + gainText(m_bands[active].gain);
        const QPointF point = pointOf(active);
        QRectF bubble(0, 0, fontMetrics().horizontalAdvance(text) + 12, fontMetrics().height() + 6);
        bubble.moveCenter(QPointF(point.x(), point.y() - PointRadius - 6 - bubble.height() / 2));
        if (bubble.top() < area.top() + 2) {
            bubble.moveTop(point.y() + PointRadius + 6);
        }
        bubble.moveLeft(qBound(area.left() + 2, bubble.left(), area.right() - 2 - bubble.width()));
        painter.setPen(QPen(line, 1));
        painter.setBrush(VernaStyle::raisedColor(palette()));
        painter.drawRoundedRect(bubble, 4, 4);
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(bubble, Qt::AlignCenter, text);
    }
}
