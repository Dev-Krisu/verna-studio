/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QMap>
#include <QObject>
#include <QSize>
#include <QStringList>

/** @class ExportSettings
    @brief The choices of the Export workspace, and what they mean for the encoder.

    The user picks a place where the video is published. This sets everything at once, see forDestination(), and every value
    can still be changed afterwards.
 */
class ExportSettings
{
    Q_GADGET

public:
    enum class FileType { Mp4, SmallMp4, WebM, Gif, Mp3, Wav };
    Q_ENUM(FileType)
    enum class Shape { Project, Horizontal, Vertical, Portrait, Square };
    Q_ENUM(Shape)
    /** What fills the part of the frame that the picture does not cover */
    enum class Background { Blur, Black, Crop };
    Q_ENUM(Background)
    enum class Quality { Small, Good, High, Best };
    Q_ENUM(Quality)

    FileType fileType{FileType::Mp4};
    Shape shape{Shape::Project};
    Background background{Background::Blur};
    Quality quality{Quality::High};
    /** Length of the shorter side of the picture, 0 uses the one of the project */
    int size{0};
    /** Frames per second, 0 uses the frame rate of the project */
    int frameRate{0};

    // Not defaulted, the tests are built with an older standard
    bool operator==(const ExportSettings &other) const
    {
        return fileType == other.fileType && shape == other.shape && background == other.background && quality == other.quality && size == other.size &&
               frameRate == other.frameRate;
    }
    bool operator!=(const ExportSettings &other) const { return !(*this == other); }

    static QStringList destinations();
    static ExportSettings forDestination(const QString &id);
    /** @brief The destination with exactly these settings, or an empty text. */
    QString destination() const;

    /** @brief Values to save in the project or as an own preset. */
    QMap<QString, QString> toProperties() const;
    static ExportSettings fromProperties(const QMap<QString, QString> &properties);

    QString extension() const;
    bool hasPicture() const;
    bool hasSound() const;
    /** @brief The quality of some file types cannot be changed. */
    bool hasQuality() const;

    /** @brief Size of the exported picture in square pixels.
        @param project displayed size of the project */
    QSize frameSize(const QSize &project) const;

    /** @brief Encoder of the graphics card for this file type, empty if there is none.
        @param available encoders that work on this computer */
    QString graphicsCardEncoder(const QStringList &available) const;
    /** @brief The encoders that are needed for this file type when the graphics card is not used. */
    QStringList encoders() const;
    /** @brief Parameters of the avformat consumer.
        @param encoder from graphicsCardEncoder(), or empty */
    QMap<QString, QString> parameters(double framesPerSecond, const QString &encoder = {}) const;

    /** @brief Rough size of the file in bytes. */
    double estimatedFileSize(const QSize &frame, double framesPerSecond, double seconds) const;

private:
    int soundBitrate() const;
};
