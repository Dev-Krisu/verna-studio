/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "titler/titletext.h"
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
    @brief The basic settings of a clip in the timeline: its picture, sound and speed. Also the sound of a whole track.

    The settings are stored in ordinary effects: position, size, rotation and opacity in the built-in transform, the volume
    in the volume effect, crop, flip, colors and the sound tools in built-in effects that don't show up in the list of effects.
    The effects are added when a setting is changed for the first time.

    Values can be animated with keyframes, separately for picture and sound. As long as a section is not animated, a change
    applies to the whole clip. Afterwards it applies to the position of the playhead, where a keyframe is added if necessary.
    Colors and the sound tools are not animated.

    A sound track has the sound tools too, there they change all of its clips. Its volume belongs to the audio mixer.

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
        Vibrance,
        Noise,
        Voice,
        Leveling,
        Hissing,
        Balance
    };
    /** @brief Colors are divided into the settings above, the color wheels and the curves. The section for sound is its volume, the
        sound tools are divided into the settings above and the equalizer. */
    enum class Section { Picture, Sound, Colors, Wheels, Curves, SoundTools, Equalizer };
    static constexpr std::array ColorSections{Section::Colors, Section::Wheels, Section::Curves};
    static constexpr std::array SoundSections{Section::SoundTools, Section::Equalizer};
    /** @brief The part of the picture that a color wheel changes. */
    enum class Tone { Shadows, Midtones, Highlights };
    enum class Channel { All, Red, Green, Blue };
    /** @brief Red, green and blue */
    using Rgb = std::array<double, 3>;
    /** @brief A point of the equalizer, in hertz and decibels. */
    struct Band
    {
        double frequency;
        double gain;
        // Not defaulted, the tests are built with an older standard
        bool operator==(const Band &other) const { return frequency == other.frequency && gain == other.gain; }
    };
    /** @brief From low to high tones. */
    static constexpr int BandCount = 5;
    using Bands = std::array<Band, BandCount>;
    /** @brief Marks effects that are only switched off to compare the picture or the sound. */
    static constexpr const char *ComparedProperty = "_compared";

    /** @param item a clip or a track */
    ClipAdjustments(std::shared_ptr<TimelineItemModel> timeline, int item, int playhead);

    /** @brief The clips that are shown at a position, from top to bottom. */
    static QList<int> clipsAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead);
    /** @brief The visible clip at a point of the picture, in pixels of the project, or -1. */
    static int clipAt(const std::shared_ptr<TimelineItemModel> &timeline, int playhead, const QPointF &point);

    /** @brief A clip has either a picture or sound, clips with both are two linked clips in the timeline. */
    bool has(Section section) const;
    bool canChangeSpeed() const;
    bool isUnderPlayhead() const;

    /** @brief The position is the distance to the center of the frame in pixels, the volume is in decibels, the rotation in
        degrees, and all other values are percentages. Colors are between -100 and 100, where 0 is the unchanged picture. The sound
        tools begin at 0 for the unchanged sound, only the balance is between -100 for the left and 100 for the right side. */
    double value(Setting setting) const;
    /** @brief Change a setting. If that fails, nothing is changed.
        @param finished true when the user released the control (end of a drag). When false, expensive
        pipeline invalidation (e.g. re-decoding audio) is skipped so dragging a slider does not stutter. */
    bool setValue(Setting setting, double value, Fun &undo, Fun &redo, bool finished = true);

    bool isFlipped(Qt::Orientation orientation) const;
    bool setFlipped(Qt::Orientation orientation, bool flipped, Fun &undo, Fun &redo);

    /** @brief The frame of the picture in pixels of the project, before rotation. */
    QRectF rect() const;
    bool setRect(const QRectF &rect, Fun &undo, Fun &redo);

    /** @brief Whether the clip is a title. */
    bool isTitle() const;
    /** @brief The text of a title, or nothing if there is more in it. */
    std::optional<TitleText> title() const;
    /** @brief Change the text of a title. It also changes in all other clips made from the same title. The edge where its lines are aligned stays in place. */
    bool setTitle(const TitleText &title, Fun &undo, Fun &redo);

    /** @brief The frame around what can be seen of the picture, in pixels of the project, before it is rotated around its middle. This is the same as the frame
        of the picture, except for titles. */
    QRectF visibleRect() const;
    /** @brief The frame of the picture that has this visible part. */
    QRectF rectFromVisible(const QRectF &visible) const;

    /** @brief What a color wheel adds to the shadows, or the factors for midtones and highlights. */
    Rgb tone(Tone tone) const;
    bool setTone(Tone tone, const Rgb &values, Fun &undo, Fun &redo);
    static Rgb neutralTone(Tone tone);

    /** @brief The points of a curve as "x/y;x/y;", empty for the unchanged picture. */
    QString curve(Channel channel) const;
    bool setCurve(Channel channel, const QString &points, Fun &undo, Fun &redo);

    /** @brief Whether the installed multimedia libraries can do that. */
    static bool isAvailable(Setting setting);
    Bands bands() const;
    bool setBand(int index, const Band &band, Fun &undo, Fun &redo, bool finished = true);
    /** @brief The points of the equalizer for the unchanged sound. */
    static Bands neutralBands();

    bool hasColors() const;
    /** @brief Show the clip without its colors for a moment. That is not an undo step. */
    void setColorsHidden(bool hidden);
    /** @brief Whether the sound tools or the equalizer change something. */
    bool hasSoundTools() const;
    /** @brief The same for the sound tools and the equalizer. */
    void setSoundToolsHidden(bool hidden);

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
    int m_item;
    bool m_isTrack;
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
    /** @brief How large a title is shown. */
    double titleScale(const TitleText &title) const;
    /** @brief The hidden part of the picture at each side, in percent. */
    QMarginsF crop() const;
    bool setCrop(const QMarginsF &crop, Fun &undo, Fun &redo);
    bool setSpeed(double percent, Fun &undo, Fun &redo);

    double colorValue(Setting setting) const;
    bool setColorValue(Setting setting, double value, Fun &undo, Fun &redo);
    /** @brief A built-in effect for colors, which is added if necessary. */
    std::shared_ptr<EffectItemModel> requireColorEffect(const QString &id, Fun &undo, Fun &redo);

    double soundValue(Setting setting) const;
    bool setSoundValue(Setting setting, double value, Fun &undo, Fun &redo, bool finished = true);
    /** @brief A built-in effect for sound, which is added if necessary. */
    std::shared_ptr<EffectItemModel> requireSoundEffect(const QString &id, Fun &undo, Fun &redo);
    void setHidden(Section section, bool hidden);
    /** @brief Change parameters that can't have keyframes.
        @param invalidateAudio when false and the effect is an audio effect, skip invalidateAudio()
        so dragging a sound slider does not force re-decoding on every tick. */
    static bool setConstants(const std::shared_ptr<EffectItemModel> &effect, const QMap<QString, QString> &values, Fun &undo, Fun &redo, bool invalidateAudio = true);
};
