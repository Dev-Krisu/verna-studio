/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "clipadjustments.hpp"
#include "assets/keyframes/model/keyframemodellist.hpp"
#include "clipmodel.hpp"
#include "core.h"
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

ClipAdjustments::ClipAdjustments(std::shared_ptr<TimelineItemModel> timeline, int clip, int playhead)
    : m_timeline(std::move(timeline))
    , m_clip(clip)
    , m_playhead(playhead)
{
    Q_ASSERT(m_timeline->isClip(clip));
}

int ClipAdjustments::clipAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead, const QPointF &point)
{
    for (int track = timeline->getTopVideoTrackIndex(); timeline->isTrack(track) && !timeline->isAudioTrack(track);
         track = timeline->getPreviousVideoTrackIndex(track)) {
        const int clip = timeline->getTrackById_const(track)->isHidden() ? -1 : timeline->getClipByPosition(track, playhead);
        if (clip == -1 || timeline->getClipState(clip).first == PlaylistState::Disabled) {
            continue;
        }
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
        QTransform rotation;
        rotation.translate(frame.center().x(), frame.center().y());
        rotation.rotate(-adjustments.value(Setting::Rotation));
        rotation.translate(-frame.center().x(), -frame.center().y());
        if (picture.contains(rotation.map(point))) {
            return clip;
        }
    }
    return -1;
}

bool ClipAdjustments::has(Section section) const
{
    return m_timeline->isAudioTrack(m_timeline->getClipTrackId(m_clip)) == (section == Section::Sound);
}

bool ClipAdjustments::canChangeSpeed() const
{
    if (m_timeline->getClipPtr(m_clip)->hasTimeRemap()) {
        return false;
    }
    switch (m_timeline->getClipState(m_clip).second) {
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
    const int offset = m_playhead - m_timeline->getClipPosition(m_clip);
    return offset >= 0 && offset < m_timeline->getClipPlaytime(m_clip);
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
        return 100 * qAbs(m_timeline->getClipSpeed(m_clip));
    }
    return 0;
}

bool ClipAdjustments::setValue(Setting setting, double value, Fun &undo, Fun &redo)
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
    const double current = m_timeline->getClipSpeed(m_clip);
    const double speed = (current < 0 ? -percent : percent) / 100;
    if (qFuzzyCompare(speed, current)) {
        return true;
    }
    const bool keepPitch = m_timeline->getClipPtr(m_clip)->getIntProperty(QStringLiteral("warp_pitch")) != 0;
    return m_timeline->requestClipTimeWarp(m_clip, speed, keepPitch, true, undo, redo);
}

bool ClipAdjustments::isChanged(Section section) const
{
    const auto list = effects(section);
    return std::any_of(list.cbegin(), list.cend(), [](const auto &effect) { return effect->isAssetEnabled(); });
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
    const int start = m_timeline->getClipPosition(m_clip) - m_timeline->getClipIn(m_clip);
    const GenTime time(m_playhead - start, fps);
    bool ok = false;
    const Keyframe keyframe = next ? keyframes(current)->getNextKeyframe(time, &ok) : keyframes(current)->getPrevKeyframe(time, &ok);
    if (!ok) {
        return std::nullopt;
    }
    const int position = start + keyframe.first.frames(fps);
    const ClipAdjustments there(m_timeline, m_clip, position);
    return there.isUnderPlayhead() ? std::optional<int>(position) : std::nullopt;
}

std::shared_ptr<EffectStackModel> ClipAdjustments::stack() const
{
    return m_timeline->getClipEffectStackModel(m_clip);
}

std::shared_ptr<EffectItemModel> ClipAdjustments::effect(Section section) const
{
    if (section == Section::Picture) {
        return stack()->getBuiltInEffect(TransformEffect);
    }
    return std::static_pointer_cast<EffectItemModel>(stack()->getAssetModelById(VolumeEffect));
}

QList<std::shared_ptr<EffectItemModel>> ClipAdjustments::effects(Section section) const
{
    QList<std::shared_ptr<EffectItemModel>> result{effect(section)};
    if (section == Section::Picture) {
        for (const QString &id : {CropEffect, flipEffect(Qt::Horizontal), flipEffect(Qt::Vertical)}) {
            result << stack()->getBuiltInEffect(id);
        }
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
    const int offset = qBound(0, m_playhead - m_timeline->getClipPosition(m_clip), m_timeline->getClipPlaytime(m_clip) - 1);
    return GenTime(m_timeline->getClipIn(m_clip) + offset, pCore->getCurrentFps());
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
