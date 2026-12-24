/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "undohelper.hpp"

#include <QList>
#include <QMap>
#include <QMarginsF>
#include <QRectF>
#include <memory>
#include <array>
#include <optional>

class EffectItemModel;
class EffectStackModel;
class GenTime;
class KeyframeModelList;
class TimelineItemModel;

/** @class ClipAdjustments
    @brief The basic settings of a clip in the timeline: its picture, sound and speed.

    The settings are stored in ordinary effects: position, size, rotation and opacity in the built-in transform, the volume
    in the volume effect, crop, flip and colors in built-in effects that don't show up in the list of effects. The effects are
    added when a setting is changed for the first time.

    Values can be animated with keyframes, separately for picture and sound. As long as a section is not animated, a change
    applies to the whole clip. Afterwards it applies to the position of the playhead, where a keyframe is added if necessary.
    Colors are not animated.

    Objects of this class are meant to be used right away, they don't notice when the clip is deleted.
 */
class ClipAdjustments
{
public:
    enum class Setting {
        PositionX,
        PositionY,
        Scale,
        Rotation,
        Opacity,
        CropLeft,
        CropTop,
        CropRight,
        CropBottom,
        Volume,
        Speed,
        Exposure,
        Contrast,
        Temperature,
        Tint,
        Saturation,
        Vibrance
    };
    /** @brief Colors are divided into the settings above, the color wheels and the curves. */
    enum class Section { Picture, Sound, Colors, Wheels, Curves };
    static constexpr std::array ColorSections{Section::Colors, Section::Wheels, Section::Curves};
    /** @brief The part of the picture that a color wheel changes. */
    enum class Tone { Shadows, Midtones, Highlights };
    enum class Channel { All, Red, Green, Blue };
    /** @brief Red, green and blue */
    using Rgb = std::array<double, 3>;
    /** @brief Marks effects that are only switched off to compare the picture. */
    static constexpr const char *ComparedProperty = "_compared";

    ClipAdjustments(std::shared_ptr<TimelineItemModel> timeline, int clip, int playhead);

    /** @brief The clips that are shown at a position, from top to bottom. */
    static QList<int> clipsAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead);
    /** @brief The visible clip at a point of the picture, in pixels of the project, or -1. */
    static int clipAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead, const QPointF &point);

    /** @brief A clip has either a picture or sound, clips with both are two linked clips in the timeline. */
    bool has(Section section) const;
    bool canChangeSpeed() const;
    bool isUnderPlayhead() const;

    /** @brief The position is the distance to the center of the frame in pixels, the volume is in decibels, the rotation in
        degrees, and all other values are percentages. Colors are between -100 and 100, where 0 is the unchanged picture. */
    double value(Setting setting) const;
    /** @brief Change a setting. If that fails, nothing is changed. */
    bool setValue(Setting setting, double value, Fun &undo, Fun &redo);

    bool isFlipped(Qt::Orientation orientation) const;
    bool setFlipped(Qt::Orientation orientation, bool flipped, Fun &undo, Fun &redo);

    /** @brief The frame of the picture in pixels of the project, before rotation. */
    QRectF rect() const;
    bool setRect(const QRectF &rect, Fun &undo, Fun &redo);

    /** @brief What a color wheel adds to the shadows, or the factors for midtones and highlights. */
    Rgb tone(Tone tone) const;
    bool setTone(Tone tone, const Rgb &values, Fun &undo, Fun &redo);
    static Rgb neutralTone(Tone tone);

    /** @brief The points of a curve as "x/y;x/y;", empty for the unchanged picture. */
    QString curve(Channel channel) const;
    bool setCurve(Channel channel, const QString &points, Fun &undo, Fun &redo);

    bool hasColors() const;
    /** @brief Show the clip without its colors for a moment. That is not an undo step. */
    void setColorsHidden(bool hidden);

    /** @brief Whether there is something to reset. */
    bool isChanged(Section section) const;
    /** @brief Go back to the unchanged clip, without keyframes. */
    bool reset(Section section, Fun &undo, Fun &redo);

    bool isAnimated(Section section) const;
    /** @brief Whether the section is animated and has a keyframe at the playhead. */
    bool isOnKeyframe(Section section) const;
    /** @brief The first of several keyframes can't be removed, and there is nothing to do if the playhead is elsewhere. */
    bool canToggleKeyframe(Section section) const;
    /** @brief Add a keyframe at the playhead, or remove the one that is there. */
    bool toggleKeyframe(Section section, Fun &undo, Fun &redo);
    /** @brief Position in the timeline of the closest keyframe before or after the playhead. */
    std::optional<int> neighbourKeyframe(Section section, bool next) const;

private:
    std::shared_ptr<TimelineItemModel> m_timeline;
    int m_clip;
    int m_playhead;

    std::shared_ptr<EffectStackModel> stack() const;
    /** @brief The effect with the keyframes of the section, or nullptr. */
    std::shared_ptr<EffectItemModel> effect(Section section) const;
    /** @brief All effects that store settings of the section. */
    QList<std::shared_ptr<EffectItemModel>> effects(Section section) const;
    /** @brief The effect of the section, which is added or enabled if necessary. */
    std::shared_ptr<EffectItemModel> requireEffect(Section section, Fun &undo, Fun &redo);
    std::shared_ptr<EffectItemModel> requireEffect(std::shared_ptr<EffectItemModel> effect, const QString &id, const QMap<QString, QString> &params, Fun &undo,
                                                   Fun &redo);
    static std::shared_ptr<KeyframeModelList> keyframes(const std::shared_ptr<EffectItemModel> &effect);
    static bool isAnimated(const std::shared_ptr<EffectItemModel> &effect);
    /** @brief Playhead in the time of the effects, limited to the clip. */
    GenTime effectTime() const;
    /** @brief The keyframe that a change applies to. */
    GenTime changedTime(const std::shared_ptr<EffectItemModel> &effect) const;
    QVariant parameter(const std::shared_ptr<EffectItemModel> &effect, const QString &name) const;
    bool setParameter(const std::shared_ptr<EffectItemModel> &effect, const QString &name, const QVariant &value, Fun &undo, Fun &redo);

    bool setPicture(const QRectF &rect, double opacity, Fun &undo, Fun &redo);
    /** @brief The hidden part of the picture at each side, in percent. */
    QMarginsF crop() const;
    bool setCrop(const QMarginsF &crop, Fun &undo, Fun &redo);
    bool setSpeed(double percent, Fun &undo, Fun &redo);

    double colorValue(Setting setting) const;
    bool setColorValue(Setting setting, double value, Fun &undo, Fun &redo);
    /** @brief A built-in effect for colors, which is added if necessary. */
    std::shared_ptr<EffectItemModel> requireColorEffect(const QString &id, Fun &undo, Fun &redo);
    /** @brief Change parameters that can't have keyframes. */
    static bool setConstants(const std::shared_ptr<EffectItemModel> &effect, const QMap<QString, QString> &values, Fun &undo, Fun &redo);
};
