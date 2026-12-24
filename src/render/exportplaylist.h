/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "exportsettings.h"

#include <QDomDocument>

/** @namespace ExportPlaylist
    @brief Builds the playlists that melt exports.

    A project always has one size, shape and frame rate. For another one, the project is saved unchanged and a second playlist
    plays it: createFrame() puts the film in a frame of the new size, and addConsumer() converts the frame rate while encoding.
 */
namespace ExportPlaylist {

/** @brief Where the picture is inside of a frame with another shape. It is as large as possible without covering anything. */
QRect pictureRect(const QSize &picture, const QSize &frame);

/** @brief A playlist that shows a film in a frame with another size.
    @param film path of the saved project
    @param filmSize displayed size of the film
    @param project the saved project, for its frame rate and colors */
QDomDocument createFrame(const QString &film, const QSize &filmSize, const QSize &frame, ExportSettings::Background background, const QDomDocument &project);

struct Target
{
    /** The exported file */
    QString file;
    /** The encoder writes this file instead when something else creates the exported file from it */
    QString intermediateFile;
    QMap<QString, QString> parameters;
    /** Frames of the film per second of the export, both 0 to keep the frame rate */
    int frameRateNum{0};
    int frameRateDen{0};
};

/** @brief Add the encoder to a playlist and export only the frames from in to out.
    @param framed whether the playlist comes from createFrame(), which is needed for another frame rate or an intermediate file */
void addConsumer(QDomDocument &playlist, bool framed, int in, int out, const Target &target);

} // namespace ExportPlaylist
