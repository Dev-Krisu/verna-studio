/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clipadjustments.hpp"
#include "assets/keyframes/model/keyframemodellist.hpp"
#include "bin/projectclip.h"
#include "bin/projectitemmodel.h"
#include "clipmodel.hpp"
#include "core.h"
#include "effects/effectsrepository.hpp"
#include "effects/effectstack/model/effectitemmodel.hpp"
#include "effects/effectstack/model/effectstackmodel.hpp"
#include "macros.hpp"
#include "timelineitemmodel.hpp"
#include "trackmodel.hpp"

#include <QTransform>
#include <algorithm>

namespace {

const QString TransformEffect = QStringLiteral("qtblend");
const QString CropEffect = QStringLiteral("qtcrop");
const QString VolumeEffect = QStringLiteral("volume");
const QString RectParameter = QStringLiteral("rect");
const QString RotationParameter = QStringLiteral("rotation");
const QString VolumeParameter = QStringLiteral("level");

// The colors, in the order in which EffectStackModel::builtInOrder() applies them
const QString BalanceEffect = QStringLiteral("avfilter.colorcorrect");
const QString ExposureEffect = QStringLiteral("avfilter.exposure");
const QString LevelsEffect = QStringLiteral("avfilter.colorlevels");
const QString VibranceEffect = QStringLiteral("avfilter.vibrance");
const QString WheelsEffect = QStringLiteral("lift_gamma_gain");
const QString CurvesEffect = QStringLiteral("avfilter.curves");

const QString ExposureParameter = QStringLiteral("av.exposure");
const QString SaturationParameter = QStringLiteral("av.saturation");
const QString RedBalanceParameter = QStringLiteral("av.rh");
const QString BlueBalanceParameter = QStringLiteral("av.bh");
const QString VibranceParameter = QStringLiteral("av.intensity");

// The sound tools from data/effects/soundtools.xml, EffectStackModel::builtInOrder() applies them in this order
const QString NoiseEffect = QStringLiteral("verna.noise");
const QString RumbleEffect = QStringLiteral("verna.lowcut");
const QString WarmthEffect = QStringLiteral("verna.warmth");
const QString PresenceEffect = QStringLiteral("verna.presence");
const QString HissingEffect = QStringLiteral("verna.hissing");
const QString LevelingEffect = QStringLiteral("verna.leveling");
const QString SidesEffect = QStringLiteral("verna.balance");

const QString FrequencyParameter = QStringLiteral("av.f");
const QString GainParameter = QStringLiteral("av.g");

/** Decibels that a full setting for clear voices adds to the tones that make words clear, and takes away from the dull ones */
constexpr double PresenceGain = 6;
constexpr double WarmthGain = -4;

/** Quiet parts are raised by up to that many decibels with the full setting, and loud ones lowered */
constexpr double LevelingGain = 15;

/** The part of the high tones that the full setting takes away from sharp sounds. Together with the sensitivity that is about -12 dB,
    and other sounds stay as they are. */
constexpr double HissingReduction = 0.45;
constexpr double LowestHissingSensitivity = 0.3;
constexpr double HighestHissingSensitivity = 0.8;

QString bandEffect(int index)
{
    return QStringLiteral("verna.equalizer%1").arg(index + 1);
}

/** What a full temperature and tint add to the color differences of white. Warm is more red and less blue, magenta is more of both.
    That is close to what a camera does for another white balance, but the picture keeps its brightness. */
constexpr double WarmRed = 0.16;
constexpr double WarmBlue = -0.18;
constexpr double MagentaRed = 0.16;
constexpr double MagentaBlue = 0.14;

/** Aperture stops of a full exposure, each of them doubles the light */
constexpr double ExposureRange = 2;

/** Part of the brightness range that a full contrast cuts off, or leaves unused, at each end */
constexpr double ContrastRange = 0.25;

/** Set when the user asked for an animation that has a single keyframe so far */
constexpr const char *AnimatedProperty = "kdenlive:animated";

const QMap<QString, QString> BuiltIn{{QStringLiteral("kdenlive:builtin"), QStringLiteral("1")}};
const QMap<QString, QString> HiddenBuiltIn{{QStringLiteral("kdenlive:builtin"), QStringLiteral("1")},
                                           {QStringLiteral("kdenlive:hiddenbuiltin"), QStringLiteral("1")}};

/** At least this part of the picture stays visible, in percent */
constexpr double MinimumPicture = 1;

QString flipEffect(Qt::Orientation orientation)
{
    return orientation == Qt::Horizontal ? QStringLiteral("avfilter.hflip") : QStringLiteral("avfilter.vflip");
}

QString toneParameter(ClipAdjustments::Tone tone, int channel)
{
    static const QStringList tones{QStringLiteral("lift_"), QStringLiteral("gamma_"), QStringLiteral("gain_")};
    static const QStringList channels{QStringLiteral("r"), QStringLiteral("g"), QStringLiteral("b")};
    return tones.at(int(tone)) + channels.at(channel);
}

QString curveParameter(ClipAdjustments::Channel channel)
{
    static const QStringList names{QStringLiteral("av.master"), QStringLiteral("av.r"), QStringLiteral("av.g"), QStringLiteral("av.b")};
    return names.at(int(channel));
}

struct Picture
{
    QRectF rect;
    double opacity;
};

/** Reads "x y width height opacity" */
Picture parsePicture(const QString &value)
{
    const QStringList numbers = value.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (numbers.size() < 4) {
        return {QRectF(QPointF(0, 0), pCore->getCurrentFrameSize()), 1};
    }
    return {QRectF(numbers.at(0).toDouble(), numbers.at(1).toDouble(), numbers.at(2).toDouble(), numbers.at(3).toDouble()),
            numbers.size() > 4 ? numbers.at(4).toDouble() : 1};
}

QString formatRect(const QRectF &rect)
{
    return QStringLiteral("%1 %2 %3 %4").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
}

/** Closest length that can be centered in the frame without half pixels */
double centeredLength(double length, int frameLength)
{
    const int remainder = frameLength % 2;
    return qMax(1, 2 * qRound((length - remainder) / 2) + remainder);
}

} // namespace

ClipAdjustments::ClipAdjustments(std::shared_ptr<TimelineItemModel> timeline, int item, int playhead)
    : m_timeline(std::move(timeline))
    , m_item(item)
    , m_isTrack(m_timeline->isTrack(item))
    , m_playhead(playhead)
{
    Q_ASSERT(m_isTrack || m_timeline->isClip(item));
}

QList<int> ClipAdjustments::clipsAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead)
{
    QList<int> clips;
    for (int track = timeline->getTopVideoTrackIndex(); timeline->isTrack(track) && !timeline->isAudioTrack(track);
         track = timeline->getPreviousVideoTrackIndex(track)) {
        const int clip = timeline->getTrackById_const(track)->isHidden() ? -1 : timeline->getClipByPosition(track, playhead);
        if (clip != -1 && timeline->getClipState(clip).first != PlaylistState::Disabled) {
            clips << clip;
        }
    }
    return clips;
}

int ClipAdjustments::clipAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead, const QPointF &point)
{
    const QList<int> clips = clipsAt(timeline, playhead);
    for (int clip : clips) {
        const ClipAdjustments adjustments(timeline, clip, playhead);
        const QRectF frame = adjustments.rect();
        // The picture keeps its proportions inside of the frame
        QRectF picture = frame;
        const QSizeF size = timeline->getClipFrameSize(clip);
        if (!size.isEmpty()) {
            picture.setSize(size.scaled(frame.size(), Qt::KeepAspectRatio));
            picture.moveCenter(frame.center());
        }
        const QMarginsF crop = adjustments.crop() / 100;
        picture -= QMarginsF(crop.left() * picture.width(), crop.top() * picture.height(), crop.right() * picture.width(), crop.bottom() * picture.height());
        QPointF center = frame.center();
        if (adjustments.title()) {
            // The rest of a title is transparent
            picture = adjustments.visibleRect();
            center = picture.center();
        }
        QTransform rotation;
        rotation.translate(center.x(), center.y());
        rotation.rotate(-adjustments.value(Setting::Rotation));
        rotation.translate(-center.x(), -center.y());
        if (picture.contains(rotation.map(point))) {
            return clip;
        }
    }
    return -1;
}

bool ClipAdjustments::has(Section section) const
{
    const bool isTool = std::find(SoundSections.cbegin(), SoundSections.cend(), section) != SoundSections.cend();
    if (m_isTrack) {
        return isTool && m_timeline->isAudioTrack(m_item);
    }
    return m_timeline->isAudioTrack(m_timeline->getClipTrackId(m_item)) == (isTool || section == Section::Sound);
}

bool ClipAdjustments::canChangeSpeed() const
{
    if (m_isTrack || m_timeline->getClipPtr(m_item)->hasTimeRemap()) {
        return false;
    }
    switch (m_timeline->getClipState(m_item).second) {
    case ClipType::Color:
    case ClipType::Image:
    case ClipType::Text:
    case ClipType::TextTemplate:
    case ClipType::QText:
        return false;
    default:
        return true;
    }
}

bool ClipAdjustments::isUnderPlayhead() const
{
    if (m_isTrack) {
        return true;
    }
    const int offset = m_playhead - m_timeline->getClipPosition(m_item);
    return offset >= 0 && offset < m_timeline->getClipPlaytime(m_item);
}

double ClipAdjustments::value(Setting setting) const
{
    const QSizeF frame = pCore->getCurrentFrameSize();
    switch (setting) {
    case Setting::PositionX:
        return rect().center().x() - frame.width() / 2;
    case Setting::PositionY:
        return rect().center().y() - frame.height() / 2;
    case Setting::Scale:
        return 100 * rect().width() / frame.width();
    case Setting::Rotation:
        return parameter(effect(Section::Picture), RotationParameter).toDouble();
    case Setting::Opacity:
        return 100 * parsePicture(parameter(effect(Section::Picture), RectParameter).toString()).opacity;
    case Setting::CropLeft:
        return crop().left();
    case Setting::CropTop:
        return crop().top();
    case Setting::CropRight:
        return crop().right();
    case Setting::CropBottom:
        return crop().bottom();
    case Setting::Volume:
        return parameter(effect(Section::Sound), VolumeParameter).toDouble();
    case Setting::Speed:
        return 100 * qAbs(m_timeline->getClipSpeed(m_item));
    case Setting::Exposure:
    case Setting::Contrast:
    case Setting::Temperature:
    case Setting::Tint:
    case Setting::Saturation:
    case Setting::Vibrance:
        // Saved values have a limited precision
        return qRound(100 * colorValue(setting)) / 100.;
    case Setting::Noise:
    case Setting::Voice:
    case Setting::Leveling:
    case Setting::Hissing:
    case Setting::Balance:
        return qRound(100 * soundValue(setting)) / 100.;
    }
    return 0;
}

bool ClipAdjustments::setValue(Setting setting, double value, Fun &undo, Fun &redo, bool finished)
{
    const QSize frame = pCore->getCurrentFrameSize();
    QRectF picture = rect();
    QMarginsF margins = crop();
    switch (setting) {
    case Setting::PositionX:
        picture.moveCenter(QPointF(frame.width() / 2. + value, picture.center().y()));
        return setRect(picture, undo, redo);
    case Setting::PositionY:
        picture.moveCenter(QPointF(picture.center().x(), frame.height() / 2. + value));
        return setRect(picture, undo, redo);
    case Setting::Scale: {
        // A picture without any size takes the shape of the frame
        const double proportions = picture.isEmpty() ? double(frame.height()) / frame.width() : picture.height() / picture.width();
        const double width = frame.width() * value / 100;
        const QPointF center = picture.center();
        picture.setSize(QSizeF(centeredLength(width, frame.width()), centeredLength(width * proportions, frame.height())));
        picture.moveCenter(center);
        return setRect(picture, undo, redo);
    }
    case Setting::Rotation:
        return setParameter(requireEffect(Section::Picture, undo, redo), RotationParameter, value, undo, redo);
    case Setting::Opacity:
        return setPicture(picture, value / 100, undo, redo);
    case Setting::CropLeft:
        margins.setLeft(qBound(0., value, 100 - MinimumPicture - margins.right()));
        return setCrop(margins, undo, redo);
    case Setting::CropTop:
        margins.setTop(qBound(0., value, 100 - MinimumPicture - margins.bottom()));
        return setCrop(margins, undo, redo);
    case Setting::CropRight:
        margins.setRight(qBound(0., value, 100 - MinimumPicture - margins.left()));
        return setCrop(margins, undo, redo);
    case Setting::CropBottom:
        margins.setBottom(qBound(0., value, 100 - MinimumPicture - margins.top()));
        return setCrop(margins, undo, redo);
    case Setting::Volume:
        return setParameter(requireEffect(Section::Sound, undo, redo), VolumeParameter, value, undo, redo);
    case Setting::Speed:
        return setSpeed(value, undo, redo);
    case Setting::Exposure:
    case Setting::Contrast:
    case Setting::Temperature:
    case Setting::Tint:
    case Setting::Saturation:
    case Setting::Vibrance:
        return setColorValue(setting, value, undo, redo);
    case Setting::Noise:
    case Setting::Voice:
    case Setting::Leveling:
    case Setting::Hissing:
    case Setting::Balance:
        return setSoundValue(setting, value, undo, redo, finished);
    }
    return false;
}

bool ClipAdjustments::isFlipped(Qt::Orientation orientation) const
{
    return stack()->getBuiltInEffect(flipEffect(orientation)) != nullptr;
}

bool ClipAdjustments::setFlipped(Qt::Orientation orientation, bool flipped, Fun &undo, Fun &redo)
{
    if (flipped == isFlipped(orientation)) {
        return true;
    }
    const QString id = flipEffect(orientation);
    if (flipped) {
        if (!stack()->appendEffectWithUndo(id, undo, redo, false, HiddenBuiltIn).first) {
            return false;
        }
    } else {
        QString name;
        stack()->removeEffectWithUndo(stack()->getBuiltInEffect(id), name, undo, redo);
    }
    // The hidden edges belong to the picture and change sides with it
    QMarginsF margins = crop();
    if (margins.isNull()) {
        return true;
    }
    margins = orientation == Qt::Horizontal ? QMarginsF(margins.right(), margins.top(), margins.left(), margins.bottom())
                                            : QMarginsF(margins.left(), margins.bottom(), margins.right(), margins.top());
    return setCrop(margins, undo, redo);
}

QRectF ClipAdjustments::rect() const
{
    return parsePicture(parameter(effect(Section::Picture), RectParameter).toString()).rect;
}

bool ClipAdjustments::setRect(const QRectF &rect, Fun &undo, Fun &redo)
{
    return setPicture(rect, value(Setting::Opacity) / 100, undo, redo);
}

bool ClipAdjustments::isTitle() const
{
    return !m_isTrack && m_timeline->getClipState(m_item).second == ClipType::Text;
}

std::optional<TitleText> ClipAdjustments::title() const
{
    const auto clip = isTitle() ? pCore->projectItemModel()->getClipByBinID(m_timeline->getClipBinId(m_item)) : nullptr;
    return clip ? TitleText::fromXml(clip->title()) : std::nullopt;
}

bool ClipAdjustments::setTitle(const TitleText &title, Fun &undo, Fun &redo)
{
    const std::optional<TitleText> current = this->title();
    if (!current) {
        return false;
    }
    const QString binId = m_timeline->getClipBinId(m_item);
    const auto clip = pCore->projectItemModel()->getClipByBinID(binId);
    const auto change = [binId](const QString &xml, const QString &name) -> Fun {
        return [binId, xml, name]() {
            const auto changed = pCore->projectItemModel()->getClipByBinID(binId);
            if (changed) {
                changed->setTitle(xml, name);
            }
            return changed != nullptr;
        };
    };
    // Unless the user gave it another name
    const bool isNamed = clip->clipName() != current->name();
    const QString xml = clip->title();
    const Fun local_redo = change(title.toXml(xml), isNamed ? QString() : title.name());
    const Fun local_undo = change(xml, isNamed ? QString() : current->name());

    // Read before the change
    const double side = title.alignment & Qt::AlignLeft ? 1 : title.alignment & Qt::AlignRight ? -1 : 0;
    const QRectF frame = rect();
    const double length = side * (title.box().width() - current->box().width()) / 2 * titleScale(*current);
    if (!local_redo()) {
        return false;
    }
    UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    // Also without a difference, so that the undo step of the first typed letter has the place for all following ones
    if (side != 0 && !isAnimated(Section::Picture)) {
        QTransform rotation;
        rotation.rotate(value(Setting::Rotation));
        return setRect(frame.translated(rotation.map(QPointF(length, 0))), undo, redo);
    }
    return true;
}

double ClipAdjustments::titleScale(const TitleText &title) const
{
    const QRectF frame = rect();
    return std::min(frame.width() / title.frame.width(), frame.height() / title.frame.height());
}

QRectF ClipAdjustments::visibleRect() const
{
    const QRectF frame = rect();
    const std::optional<TitleText> text = title();
    if (!text) {
        return frame;
    }
    const double scale = titleScale(*text);
    const QPointF distance = text->center - QPointF(text->frame.width(), text->frame.height()) / 2;
    QTransform rotation;
    rotation.rotate(value(Setting::Rotation));
    QRectF result(QPointF(), text->box().size() * scale);
    result.moveCenter(frame.center() + rotation.map(distance * scale));
    return result;
}

QRectF ClipAdjustments::rectFromVisible(const QRectF &visible) const
{
    const std::optional<TitleText> text = title();
    if (!text) {
        return visible;
    }
    const QRectF current = visibleRect();
    if (visible.toRect().size() == current.toRect().size()) {
        // Only moved, so it must not change its size because of rounded numbers
        return rect().translated(visible.toRect().topLeft() - current.toRect().topLeft());
    }
    const double scale = visible.width() / text->box().width();
    const QPointF distance = text->center - QPointF(text->frame.width(), text->frame.height()) / 2;
    QTransform rotation;
    rotation.rotate(value(Setting::Rotation));
    QRectF result(QPointF(), QSizeF(text->frame) * scale);
    result.moveCenter(visible.center() - rotation.map(distance * scale));
    return result;
}

bool ClipAdjustments::setPicture(const QRectF &rect, double opacity, Fun &undo, Fun &redo)
{
    const QString value = QStringLiteral("%1 %2").arg(formatRect(rect.toRect())).arg(opacity);
    return setParameter(requireEffect(Section::Picture, undo, redo), RectParameter, value, undo, redo);
}

QMarginsF ClipAdjustments::crop() const
{
    const auto effect = stack()->getBuiltInEffect(CropEffect);
    if (!effect) {
        return {};
    }
    const QSizeF frame = pCore->getCurrentFrameSize();
    const QRectF visible = parsePicture(parameter(effect, RectParameter).toString()).rect;
    // Saved positions have a limited precision, without rounding an uncut side would seem to be cut
    const auto percent = [](double length, double total) { return qRound(10000 * length / total) / 100.; };
    return QMarginsF(percent(visible.left(), frame.width()), percent(visible.top(), frame.height()), percent(frame.width() - visible.right(), frame.width()),
                     percent(frame.height() - visible.bottom(), frame.height()));
}

bool ClipAdjustments::setCrop(const QMarginsF &crop, Fun &undo, Fun &redo)
{
    const auto effect = requireEffect(stack()->getBuiltInEffect(CropEffect), CropEffect, HiddenBuiltIn, undo, redo);
    const auto transform = requireEffect(Section::Picture, undo, redo);
    if (!effect || !transform) {
        return false;
    }
    const QSizeF frame = pCore->getCurrentFrameSize();
    const QRectF visible(frame.width() * crop.left() / 100, frame.height() * crop.top() / 100, frame.width() * (100 - crop.left() - crop.right()) / 100,
                         frame.height() * (100 - crop.top() - crop.bottom()) / 100);
    // Only with a transform behind it, the crop effect gets the picture itself. Otherwise it would also count the bars around it.
    const bool keep = !crop.isNull();
    if (transform->isKeptEnabled() != keep) {
        const auto setKept = [transform](bool enabled) {
            return [transform, enabled]() {
                transform->setKeptEnabled(enabled);
                return true;
            };
        };
        Fun local_redo = setKept(keep);
        Fun local_undo = setKept(!keep);
        local_redo();
        UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    }
    return setParameter(effect, RectParameter, formatRect(visible), undo, redo);
}

bool ClipAdjustments::setSpeed(double percent, Fun &undo, Fun &redo)
{
    const double current = m_timeline->getClipSpeed(m_item);
    const double speed = (current < 0 ? -percent : percent) / 100;
    if (qFuzzyCompare(speed, current)) {
        return true;
    }
    const bool keepPitch = m_timeline->getClipPtr(m_item)->getIntProperty(QStringLiteral("warp_pitch")) != 0;
    return m_timeline->requestClipTimeWarp(m_item, speed, keepPitch, true, undo, redo);
}

double ClipAdjustments::colorValue(Setting setting) const
{
    const auto number = [this](const QString &id, const QString &name, double defaultValue = 0) {
        const auto effect = stack()->getBuiltInEffect(id);
        return effect ? parameter(effect, name).toDouble() : defaultValue;
    };
    const auto constant = [this](const QString &id, const QString &name) {
        const auto effect = stack()->getBuiltInEffect(id);
        return effect ? effect->getParamFromName(name).toDouble() : 0;
    };
    switch (setting) {
    case Setting::Exposure:
        return 100 * number(ExposureEffect, ExposureParameter) / ExposureRange;
    case Setting::Contrast:
        return 100 * (constant(LevelsEffect, QStringLiteral("av.rimin")) - constant(LevelsEffect, QStringLiteral("av.romin"))) / ContrastRange;
    case Setting::Temperature:
    case Setting::Tint: {
        const double red = number(BalanceEffect, RedBalanceParameter);
        const double blue = number(BalanceEffect, BlueBalanceParameter);
        constexpr double determinant = WarmRed * MagentaBlue - WarmBlue * MagentaRed;
        return 100 * (setting == Setting::Temperature ? MagentaBlue * red - MagentaRed * blue : WarmRed * blue - WarmBlue * red) / determinant;
    }
    case Setting::Saturation:
        return 100 * (number(BalanceEffect, SaturationParameter, 1) - 1);
    case Setting::Vibrance: {
        const double intensity = constant(VibranceEffect, VibranceParameter);
        return intensity < 0 ? 200 * intensity : 100 * intensity;
    }
    default:
        return 0;
    }
}

bool ClipAdjustments::setColorValue(Setting setting, double value, Fun &undo, Fun &redo)
{
    const double part = value / 100;
    switch (setting) {
    case Setting::Exposure:
        return setParameter(requireColorEffect(ExposureEffect, undo, redo), ExposureParameter, ExposureRange * part, undo, redo);
    case Setting::Contrast: {
        // More contrast stretches the middle of the brightness range, less contrast squeezes everything into it
        const double input = qMax(0., part) * ContrastRange;
        const double output = qMax(0., -part) * ContrastRange;
        QMap<QString, QString> values;
        for (const char *channel : {"r", "g", "b"}) {
            const QString prefix = QStringLiteral("av.") + QLatin1String(channel);
            values.insert(prefix + QStringLiteral("imin"), QString::number(input));
            values.insert(prefix + QStringLiteral("imax"), QString::number(1 - input));
            values.insert(prefix + QStringLiteral("omin"), QString::number(output));
            values.insert(prefix + QStringLiteral("omax"), QString::number(1 - output));
        }
        return setConstants(requireColorEffect(LevelsEffect, undo, redo), values, undo, redo);
    }
    case Setting::Temperature:
    case Setting::Tint: {
        const double warm = setting == Setting::Temperature ? part : this->value(Setting::Temperature) / 100;
        const double magenta = setting == Setting::Tint ? part : this->value(Setting::Tint) / 100;
        const auto effect = requireColorEffect(BalanceEffect, undo, redo);
        return setParameter(effect, RedBalanceParameter, WarmRed * warm + MagentaRed * magenta, undo, redo) &&
               setParameter(effect, BlueBalanceParameter, WarmBlue * warm + MagentaBlue * magenta, undo, redo);
    }
    case Setting::Saturation:
        return setParameter(requireColorEffect(BalanceEffect, undo, redo), SaturationParameter, 1 + part, undo, redo);
    case Setting::Vibrance: {
        // The effect has no useful defaults: it needs to know how bright the colors are, and only the alternate mode prefers pale colors.
        // Without a limit, strong colors would be inverted.
        const bool used = !qFuzzyIsNull(part);
        const QMap<QString, QString> values{{VibranceParameter, QString::number(part < 0 ? part / 2 : part)},
                                            {QStringLiteral("av.rlum"), used ? QStringLiteral("0.2126") : QStringLiteral("0")},
                                            {QStringLiteral("av.glum"), used ? QStringLiteral("0.7152") : QStringLiteral("0")},
                                            {QStringLiteral("av.blum"), used ? QStringLiteral("0.0722") : QStringLiteral("0")},
                                            {QStringLiteral("av.alternate"), used ? QStringLiteral("1") : QStringLiteral("0")}};
        return setConstants(requireColorEffect(VibranceEffect, undo, redo), values, undo, redo);
    }
    default:
        return false;
    }
}

ClipAdjustments::Rgb ClipAdjustments::neutralTone(Tone tone)
{
    return tone == Tone::Shadows ? Rgb{0, 0, 0} : Rgb{1, 1, 1};
}

ClipAdjustments::Rgb ClipAdjustments::tone(Tone tone) const
{
    Rgb values = neutralTone(tone);
    if (const auto effect = stack()->getBuiltInEffect(WheelsEffect)) {
        for (int channel = 0; channel < 3; channel++) {
            values[channel] = parameter(effect, toneParameter(tone, channel)).toDouble();
        }
    }
    return values;
}

bool ClipAdjustments::setTone(Tone tone, const Rgb &values, Fun &undo, Fun &redo)
{
    const auto effect = requireColorEffect(WheelsEffect, undo, redo);
    if (!effect) {
        return false;
    }
    QMap<QString, QVariant> parameters;
    for (int channel = 0; channel < 3; channel++) {
        parameters.insert(toneParameter(tone, channel), values[channel]);
    }
    return keyframes(effect)->setValuesWithUndo(changedTime(effect), parameters, undo, redo);
}

QString ClipAdjustments::curve(Channel channel) const
{
    const auto effect = stack()->getBuiltInEffect(CurvesEffect);
    return effect ? effect->getParamFromName(curveParameter(channel)).toString() : QString();
}

bool ClipAdjustments::setCurve(Channel channel, const QString &points, Fun &undo, Fun &redo)
{
    return setConstants(requireColorEffect(CurvesEffect, undo, redo), {{curveParameter(channel), points}}, undo, redo);
}

std::shared_ptr<EffectItemModel> ClipAdjustments::requireColorEffect(const QString &id, Fun &undo, Fun &redo)
{
    return has(Section::Picture) ? requireEffect(stack()->getBuiltInEffect(id), id, HiddenBuiltIn, undo, redo) : nullptr;
}

double ClipAdjustments::soundValue(Setting setting) const
{
    const auto constant = [this](const QString &id, const QString &name, double defaultValue = 0) {
        const auto effect = stack()->getBuiltInEffect(id);
        return effect ? effect->getParamFromName(name).toDouble() : defaultValue;
    };
    switch (setting) {
    case Setting::Noise:
        return 100 * constant(NoiseEffect, QStringLiteral("mix"));
    case Setting::Voice:
        return 100 * constant(PresenceEffect, GainParameter) / PresenceGain;
    case Setting::Leveling:
        return 100 * constant(LevelingEffect, QStringLiteral("max_gain")) / LevelingGain;
    case Setting::Hissing:
        return 100 * (1 - constant(HissingEffect, QStringLiteral("av.m"), 1)) / HissingReduction;
    case Setting::Balance:
        return 200 * constant(SidesEffect, QStringLiteral("split"), 0.5) - 100;
    default:
        return 0;
    }
}

bool ClipAdjustments::setSoundValue(Setting setting, double value, Fun &undo, Fun &redo, bool finished)
{
    const double part = value / 100;
    const auto set = [&](const QString &id, const QMap<QString, QString> &values) {
        return setConstants(requireSoundEffect(id, undo, redo), values, undo, redo, finished);
    };
    switch (setting) {
    case Setting::Noise:
        return set(NoiseEffect, {{QStringLiteral("mix"), QString::number(part)}});
    case Setting::Voice:
        // There is only rumble below a voice, so it goes away quickly
        return set(RumbleEffect, {{QStringLiteral("av.m"), QString::number(qMin(1., 2 * part))}}) &&
               set(WarmthEffect, {{GainParameter, QString::number(WarmthGain * part)}}) &&
               set(PresenceEffect, {{GainParameter, QString::number(PresenceGain * part)}});
    case Setting::Leveling:
        return set(LevelingEffect,
                   {{QStringLiteral("max_gain"), QString::number(LevelingGain * part)}, {QStringLiteral("min_gain"), QString::number(-LevelingGain * part)}});
    case Setting::Hissing: {
        const double sensitivity = part > 0 ? LowestHissingSensitivity + (HighestHissingSensitivity - LowestHissingSensitivity) * part : 0;
        return set(HissingEffect,
                   {{QStringLiteral("av.i"), QString::number(sensitivity)}, {QStringLiteral("av.m"), QString::number(1 - HissingReduction * part)}});
    }
    case Setting::Balance:
        return set(SidesEffect, {{QStringLiteral("split"), QString::number((part + 1) / 2)}});
    default:
        return false;
    }
}

bool ClipAdjustments::isAvailable(Setting setting)
{
    const auto exists = [](const QString &id) { return EffectsRepository::get()->exists(id); };
    switch (setting) {
    case Setting::Noise:
        return exists(NoiseEffect);
    case Setting::Voice:
        return exists(RumbleEffect) && exists(WarmthEffect) && exists(PresenceEffect);
    case Setting::Leveling:
        return exists(LevelingEffect);
    case Setting::Hissing:
        return exists(HissingEffect);
    case Setting::Balance:
        return exists(SidesEffect);
    default:
        return true;
    }
}

ClipAdjustments::Bands ClipAdjustments::neutralBands()
{
    // The same as the defaults of the effects
    return {{{100, 0}, {300, 0}, {1000, 0}, {3500, 0}, {10000, 0}}};
}

ClipAdjustments::Bands ClipAdjustments::bands() const
{
    Bands result = neutralBands();
    for (int index = 0; index < BandCount; index++) {
        if (const auto effect = stack()->getBuiltInEffect(bandEffect(index))) {
            result[index] = {effect->getParamFromName(FrequencyParameter).toDouble(), effect->getParamFromName(GainParameter).toDouble()};
        }
    }
    return result;
}

bool ClipAdjustments::setBand(int index, const Band &band, Fun &undo, Fun &redo, bool finished)
{
    if (index < 0 || index >= BandCount) {
        return false;
    }
    return setConstants(requireSoundEffect(bandEffect(index), undo, redo),
                        {{FrequencyParameter, QString::number(band.frequency)}, {GainParameter, QString::number(band.gain)}}, undo, redo, finished);
}

std::shared_ptr<EffectItemModel> ClipAdjustments::requireSoundEffect(const QString &id, Fun &undo, Fun &redo)
{
    return has(Section::SoundTools) ? requireEffect(stack()->getBuiltInEffect(id), id, HiddenBuiltIn, undo, redo) : nullptr;
}

bool ClipAdjustments::setConstants(const std::shared_ptr<EffectItemModel> &effect, const QMap<QString, QString> &values, Fun &undo, Fun &redo, bool invalidateAudio)
{
    if (!effect) {
        return false;
    }
    // Include values that stay the same. While the user is dragging, they can still change before this becomes an undo step.
    QMap<QString, QString> previous;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        previous.insert(it.key(), effect->getParamFromName(it.key()).toString());
    }
    const auto apply = [effect, invalidateAudio](const QMap<QString, QString> &parameters) {
        return [effect, parameters, invalidateAudio]() {
            for (auto it = parameters.cbegin(); it != parameters.cend(); ++it) {
                if (effect->getParamFromName(it.key()).toString() != it.value()) {
                    // When dragging a sound slider, skip invalidateAudio() so the audio pipeline is not
                    // forced to re-decode on every tick. The value is still applied to the MLT asset.
                    if (invalidateAudio || !effect->isAudio()) {
                        effect->AssetParameterModel::setParameter(it.key(), it.value());
                    } else {
                        effect->AssetParameterModel::setParameter(it.key(), it.value(), false);
                    }
                }
            }
            return true;
        };
    };
    Fun local_redo = apply(values);
    Fun local_undo = apply(previous);
    local_redo();
    UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    return true;
}

bool ClipAdjustments::hasColors() const
{
    return std::any_of(ColorSections.cbegin(), ColorSections.cend(), [this](Section section) { return isChanged(section); });
}

void ClipAdjustments::setColorsHidden(bool hidden)
{
    for (Section section : ColorSections) {
        setHidden(section, hidden);
    }
}

bool ClipAdjustments::hasSoundTools() const
{
    return std::any_of(SoundSections.cbegin(), SoundSections.cend(), [this](Section section) { return isChanged(section); });
}

void ClipAdjustments::setSoundToolsHidden(bool hidden)
{
    for (Section section : SoundSections) {
        setHidden(section, hidden);
    }
}

void ClipAdjustments::setHidden(Section section, bool hidden)
{
    for (const auto &effect : effects(section)) {
        Mlt::Properties &filter = effect->filter();
        if ((filter.get_int(ComparedProperty) == 1) == hidden || (hidden && filter.get_int("disable") == 1)) {
            continue;
        }
        if (hidden) {
            filter.set("disable", 1);
            filter.set(ComparedProperty, 1);
        } else {
            filter.clear("disable");
            filter.clear(ComparedProperty);
        }
    }
}

bool ClipAdjustments::isChanged(Section section) const
{
    const auto list = effects(section);
    // Built-in effects that got their default values back are kept, but don't do anything
    const bool isTool = section != Section::Picture && section != Section::Sound;
    return std::any_of(list.cbegin(), list.cend(), [isTool](const auto &effect) {
        const bool isEnabled = effect->isAssetEnabled() || effect->filter().get_int(ComparedProperty) == 1;
        return isEnabled && !(isTool && effect->isDefault());
    });
}

bool ClipAdjustments::reset(Section section, Fun &undo, Fun &redo)
{
    for (const auto &effect : effects(section)) {
        QString name;
        stack()->removeEffectWithUndo(effect, name, undo, redo);
    }
    return true;
}

bool ClipAdjustments::isAnimated(Section section) const
{
    return isAnimated(effect(section));
}

bool ClipAdjustments::isOnKeyframe(Section section) const
{
    const auto current = effect(section);
    return isUnderPlayhead() && isAnimated(current) && keyframes(current)->hasKeyframe(effectTime().frames(pCore->getCurrentFps()));
}

bool ClipAdjustments::canToggleKeyframe(Section section) const
{
    if (!isUnderPlayhead()) {
        return false;
    }
    if (!isOnKeyframe(section)) {
        return true;
    }
    const auto list = keyframes(effect(section));
    bool ok = false;
    return list->singleKeyframe() || list->getNextKeyframe(GenTime(-1), &ok).first != effectTime();
}

bool ClipAdjustments::toggleKeyframe(Section section, Fun &undo, Fun &redo)
{
    if (!canToggleKeyframe(section)) {
        return false;
    }
    const bool remove = isOnKeyframe(section);
    const auto current = requireEffect(section, undo, redo);
    if (!current) {
        return false;
    }
    const auto list = keyframes(current);
    // The first keyframe always exists, so remember if it is wanted
    const bool wasMarked = current->filter().get_int(AnimatedProperty) == 1;
    const bool mark = remove ? wasMarked && !list->singleKeyframe() : true;
    if (mark != wasMarked) {
        const auto setMarked = [current](bool marked) {
            return [current, marked]() {
                if (marked) {
                    current->filter().set(AnimatedProperty, 1);
                } else {
                    current->filter().clear(AnimatedProperty);
                }
                return true;
            };
        };
        Fun local_redo = setMarked(mark);
        Fun local_undo = setMarked(wasMarked);
        local_redo();
        UPDATE_UNDO_REDO_NOLOCK(local_redo, local_undo, undo, redo);
    }
    if (!remove) {
        return list->setValuesWithUndo(effectTime(), {}, undo, redo);
    }
    return list->singleKeyframe() || list->removeKeyframeWithUndo(effectTime(), undo, redo, false);
}

std::optional<int> ClipAdjustments::neighbourKeyframe(Section section, bool next) const
{
    const auto current = effect(section);
    if (!isAnimated(current)) {
        return std::nullopt;
    }
    const double fps = pCore->getCurrentFps();
    const int start = m_isTrack ? 0 : m_timeline->getClipPosition(m_item) - m_timeline->getClipIn(m_item);
    const GenTime time(m_playhead - start, fps);
    bool ok = false;
    const Keyframe keyframe = next ? keyframes(current)->getNextKeyframe(time, &ok) : keyframes(current)->getPrevKeyframe(time, &ok);
    if (!ok) {
        return std::nullopt;
    }
    const int position = start + keyframe.first.frames(fps);
    const ClipAdjustments there(m_timeline, m_item, position);
    return there.isUnderPlayhead() ? std::optional<int>(position) : std::nullopt;
}

std::shared_ptr<EffectStackModel> ClipAdjustments::stack() const
{
    return m_isTrack ? m_timeline->getTrackEffectStackModel(m_item) : m_timeline->getClipEffectStackModel(m_item);
}

std::shared_ptr<EffectItemModel> ClipAdjustments::effect(Section section) const
{
    switch (section) {
    case Section::Picture:
        return stack()->getBuiltInEffect(TransformEffect);
    case Section::Sound:
        return std::static_pointer_cast<EffectItemModel>(stack()->getAssetModelById(VolumeEffect));
    default:
        return nullptr;
    }
}

QList<std::shared_ptr<EffectItemModel>> ClipAdjustments::effects(Section section) const
{
    QStringList ids;
    switch (section) {
    case Section::Picture:
        ids = {CropEffect, flipEffect(Qt::Horizontal), flipEffect(Qt::Vertical)};
        break;
    case Section::Sound:
        break;
    case Section::Colors:
        ids = {BalanceEffect, ExposureEffect, LevelsEffect, VibranceEffect};
        break;
    case Section::Wheels:
        ids = {WheelsEffect};
        break;
    case Section::Curves:
        ids = {CurvesEffect};
        break;
    case Section::SoundTools:
        ids = {NoiseEffect, RumbleEffect, WarmthEffect, PresenceEffect, HissingEffect, LevelingEffect, SidesEffect};
        break;
    case Section::Equalizer:
        for (int index = 0; index < BandCount; index++) {
            ids << bandEffect(index);
        }
        break;
    }
    QList<std::shared_ptr<EffectItemModel>> result{effect(section)};
    for (const QString &id : std::as_const(ids)) {
        result << stack()->getBuiltInEffect(id);
    }
    result.removeAll(nullptr);
    return result;
}

std::shared_ptr<EffectItemModel> ClipAdjustments::requireEffect(Section section, Fun &undo, Fun &redo)
{
    if (!has(section)) {
        return nullptr;
    }
    if (section == Section::Picture) {
        return requireEffect(effect(section), TransformEffect, BuiltIn, undo, redo);
    }
    return requireEffect(effect(section), VolumeEffect, {}, undo, redo);
}

std::shared_ptr<EffectItemModel> ClipAdjustments::requireEffect(std::shared_ptr<EffectItemModel> effect, const QString &id,
                                                                const QMap<QString, QString> &params, Fun &undo, Fun &redo)
{
    if (!effect) {
        if (!stack()->appendEffectWithUndo(id, undo, redo, false, params).first) {
            return nullptr;
        }
        return params.isEmpty() ? std::static_pointer_cast<EffectItemModel>(stack()->getAssetModelById(id)) : stack()->getBuiltInEffect(id);
    }
    if (stack()->isStackEnabled() && !effect->isAssetEnabled()) {
        effect->markEnabled(true, undo, redo);
    }
    return effect;
}

std::shared_ptr<KeyframeModelList> ClipAdjustments::keyframes(const std::shared_ptr<EffectItemModel> &effect)
{
    if (!effect->getKeyframeModel()) {
        effect->prepareKeyframes();
    }
    return effect->getKeyframeModel();
}

bool ClipAdjustments::isAnimated(const std::shared_ptr<EffectItemModel> &effect)
{
    return effect && (!keyframes(effect)->singleKeyframe() || effect->filter().get_int(AnimatedProperty) == 1);
}

GenTime ClipAdjustments::effectTime() const
{
    if (m_isTrack) {
        return GenTime(m_playhead, pCore->getCurrentFps());
    }
    const int offset = qBound(0, m_playhead - m_timeline->getClipPosition(m_item), m_timeline->getClipPlaytime(m_item) - 1);
    return GenTime(m_timeline->getClipIn(m_item) + offset, pCore->getCurrentFps());
}

GenTime ClipAdjustments::changedTime(const std::shared_ptr<EffectItemModel> &effect) const
{
    const auto list = keyframes(effect);
    bool ok = false;
    if (!isAnimated(effect)) {
        return list->getNextKeyframe(GenTime(-1), &ok).first;
    }
    return isUnderPlayhead() ? effectTime() : list->getClosestKeyframe(effectTime(), &ok).first;
}

QVariant ClipAdjustments::parameter(const std::shared_ptr<EffectItemModel> &effect, const QString &name) const
{
    if (!effect) {
        return {};
    }
    return keyframes(effect)->getInterpolatedValue(effectTime(), effect->getParamIndexFromName(name));
}

bool ClipAdjustments::setParameter(const std::shared_ptr<EffectItemModel> &effect, const QString &name, const QVariant &value, Fun &undo, Fun &redo)
{
    return effect && keyframes(effect)->setValuesWithUndo(changedTime(effect), {{name, value}}, undo, redo);
}
