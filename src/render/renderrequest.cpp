/*
    SPDX-FileCopyrightText: 2023 Julius Künzel <julius.kuenzel@kde.org>
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlive_debug.h"
#include "renderrequest.h"
#include "core.h"
#include "exportplaylist.h"
#include "doc/kdenlivedoc.h"
#include "kdenlivesettings.h"
#include "profiles/profilemodel.hpp"
#include "project/projectmanager.h"
#include "renderpresets/renderpresetrepository.hpp"
#include "utils/qstringutils.h"
#include "xml/xml.hpp"

#include <QRegularExpression>
#include <QTemporaryFile>

QStringList RenderRequest::argsByJob(const RenderJob &job, bool addPid)
{
    QStringList args = {QStringLiteral("delivery"), KdenliveSettings::meltpath(), job.playlistPath};
    if (addPid) {
        args << QStringLiteral("--pid");
        args << QString::number(QCoreApplication::applicationPid());
    }
    if (!job.gifSource.isEmpty()) {
        args << QStringLiteral("--gif") << job.gifSource;
    }
    for (const QString &file : job.temporaryFiles) {
        args << QStringLiteral("--temporary") << file;
    }
    return args;
}

RenderRequest::RenderRequest()
{
    setBounds(-1, -1);
}

void RenderRequest::setBounds(int in, int out)
{
    m_boundingIn = qMax(0, in);
    if (out < 0 || out > pCore->projectDuration() - 1) {
        // Remove last black frame
        out = pCore->projectDuration() - 1;
    }
    m_boundingOut = out;
}

void RenderRequest::setOutputFile(const QString &filename)
{
    m_outputFile = filename;
}

void RenderRequest::setPresetParams(const RenderPresetParams &params)
{
    m_presetParams = params;
}

void RenderRequest::loadPresetParams(const QString &profileName)
{
    std::unique_ptr<RenderPresetModel> &profile = RenderPresetRepository::get()->getPreset(profileName);
    m_presetParams = profile->params();
    m_presetParams.refreshX265Params();
    QStringList presetDefaults = profile->defaultValues();

    // Replace placeholders by default values
    m_presetParams.replacePlaceholder(QLatin1String("%quality"), presetDefaults.at(4));
    m_presetParams.replacePlaceholder(QLatin1String("%audioquality"), presetDefaults.at(2));
    m_presetParams.replacePlaceholder(QLatin1String("%audiobitrate+'k'"), QStringLiteral("%1k").arg(presetDefaults.at(1)));
    m_presetParams.replacePlaceholder(QLatin1String("%audiobitrate"), presetDefaults.at(1));
    m_presetParams.replacePlaceholder(QLatin1String("%bitrate+'k'"), QStringLiteral("%1k").arg(presetDefaults.at(3)));
    m_presetParams.replacePlaceholder(QLatin1String("%bitrate"), presetDefaults.at(3));

    // Insert parameters of default speed
    if (!presetDefaults.first().isEmpty() && presetDefaults.first().contains(QLatin1Char('='))) {
        m_presetParams.insertFromString(presetDefaults.first(), false);
    }
}

void RenderRequest::setExportSettings(const ExportSettings &settings, const QString &encoder, bool withMetadata)
{
    m_settings = settings;
    m_encoder = encoder;
    m_withMetadata = withMetadata;
}

void RenderRequest::setGuideParams(std::weak_ptr<MarkerListModel> model, bool enableMultiExport, int filterCategory)
{
    m_guidesModel = std::move(model);
    m_guideMultiExport = enableMultiExport;
    m_guideCategory = filterCategory;
}

QMap<QString, QString> RenderRequest::encoderParameters() const
{
    QMap<QString, QString> parameters = m_presetParams;
    if (m_settings) {
        parameters = m_settings->parameters(m_settings->frameRate > 0 ? m_settings->frameRate : pCore->getCurrentFps(), m_encoder);
        // There is no MP3 file with more channels
        const int channels = m_settings->fileType == ExportSettings::FileType::Mp3 ? 2 : pCore->audioChannels();
        parameters.insert(QStringLiteral("channels"), QString::number(channels));
        if (KdenliveSettings::gpu_accel()) {
            parameters.insert(QStringLiteral("glsl."), QStringLiteral("1"));
        }
        if (m_withMetadata) {
            parameters.insert(pCore->currentDoc()->metadata());
        }
        const int timecodeOffset = pCore->currentTimelineOffset();
        if (timecodeOffset > 0) {
            parameters.insert(QStringLiteral("meta.attr.TIMECODE.markup"), pCore->timecode().getDisplayTimecodeFromFrames(timecodeOffset, false));
        }
        // Never skip frames, not even on a slow computer
        parameters.insert(QStringLiteral("real_time"), QStringLiteral("-1"));
    }
    const QMap<QString, QString> defaults{{QStringLiteral("rescale"), KdenliveSettings::renderInterp()},
                                          {QStringLiteral("deinterlacer"), KdenliveSettings::renderDeinterlacer()}};
    for (auto it = defaults.cbegin(); it != defaults.cend(); ++it) {
        if (!parameters.contains(it.key())) {
            parameters.insert(it.key(), it.value());
        }
    }
    return parameters;
}

std::vector<RenderRequest::RenderJob> RenderRequest::process()
{
    m_errors.clear();

    KdenliveDoc *project = pCore->currentDoc();
    QDomDocument film;
    if (!film.setContent(pCore->projectManager()->projectSceneList(QDir::tempPath()))) {
        addErrorMessage(i18n("The project could not be prepared for the export"));
        return {};
    }

    // Add autoclose to playlists
    KdenliveDoc::setAutoclosePlaylists(film, pCore->currentTimelineId().toString());

    if (project->useProxy()) {
        KdenliveDoc::useOriginals(film);
    }

    // If we use a pix_fmt with alpha channel (ie. transparent),
    // we need to remove the black background track
    if (m_presetParams.hasAlpha()) {
        KdenliveDoc::makeBackgroundTrackTransparent(film);
    }

    std::vector<RenderSection> sections;
    if (m_guideMultiExport) {
        sections = getGuideSections();
    }
    if (sections.empty()) {
        sections.push_back({m_boundingIn, m_boundingOut, QString()});
    }

    ExportPlaylist::Target target;
    target.parameters = encoderParameters();
    const std::unique_ptr<ProfileModel> &profile = pCore->getCurrentProfile();
    const QSize filmSize(qRound(profile->height() * profile->dar()), profile->height());
    QSize frame(profile->width(), profile->height());
    bool isGif = false;
    if (m_settings && m_settings->hasPicture()) {
        frame = m_settings->frameSize(filmSize);
        isGif = m_settings->fileType == ExportSettings::FileType::Gif;
        if (m_settings->frameRate > 0 && !qFuzzyCompare(double(m_settings->frameRate), pCore->getCurrentFps())) {
            target.frameRateNum = m_settings->frameRate;
            target.frameRateDen = 1;
        }
    }
    const bool isFramed = frame != QSize(profile->width(), profile->height()) || target.frameRateNum > 0 || isGif;

    std::vector<RenderJob> jobs;
    for (const auto &section : sections) {
        RenderJob job;
        job.outputPath = m_outputFile;
        if (!section.name.isEmpty()) {
            job.outputPath = QStringUtils::appendToFilename(job.outputPath, QStringLiteral("-%1").arg(section.name));
        }
        if (m_presetParams.isImageSequence()) {
            // Image sequence, ensure we have a %0xd (format string for counter) at output filename end
            static const QRegularExpression rx(QRegularExpression::anchoredPattern(QStringLiteral(".*%[0-9]*d.*")));
            if (!rx.match(job.outputPath).hasMatch()) {
                job.outputPath = QStringUtils::appendToFilename(job.outputPath, QStringLiteral("_%05d"));
            }
        }
        target.file = job.outputPath;

        job.playlistPath = createEmptyTempFile(QStringLiteral("mlt"));
        if (isGif) {
            job.gifSource = createEmptyTempFile(QStringLiteral("mkv"));
            job.temporaryFiles << job.gifSource;
            target.intermediateFile = job.gifSource;
        }
        QDomDocument playlist = film.cloneNode(true).toDocument();
        bool written = true;
        if (isFramed) {
            const QString filmPath = createEmptyTempFile(QStringLiteral("kdenlive"));
            job.temporaryFiles << filmPath;
            written = Xml::docContentToFile(film, filmPath);
            playlist = ExportPlaylist::createFrame(filmPath, filmSize, frame, m_settings->background, film);
        }
        ExportPlaylist::addConsumer(playlist, isFramed, section.in, section.out, target);
        if (!written || job.playlistPath.isEmpty() || !Xml::docContentToFile(playlist, job.playlistPath)) {
            addErrorMessage(i18n("Cannot write to file %1", job.playlistPath));
            return jobs;
        }
        jobs.push_back(job);
    }
    return jobs;
}

QString RenderRequest::createEmptyTempFile(const QString &extension)
{
    QTemporaryFile tmp(QDir::temp().absoluteFilePath(QStringLiteral("kdenlive-XXXXXX.%1").arg(extension)));
    if (!tmp.open()) {
        // Something went wrong
        qCDebug(KDENLIVE_LOG) << "Could not create temporary file";
        // TODO: some kind of warning to the UI?
        return {};
    }
    tmp.setAutoRemove(false);
    tmp.close();

    return tmp.fileName();
}

std::vector<RenderRequest::RenderSection> RenderRequest::getGuideSections()
{
    std::vector<RenderSection> sections;
    if (auto ptr = m_guidesModel.lock()) {
        QList<CommentedTime> markers;
        double fps = pCore->getCurrentFps();

        // keep only markers that are within our bounds
        const QList<CommentedTime> existingMarkers = ptr->getAllMarkers(m_guideCategory);
        for (const auto &marker : existingMarkers) {
            int pos = marker.time().frames(fps);
            if (pos < m_boundingIn || (m_boundingOut > 0 && pos > m_boundingOut)) continue;
            markers << marker;
        }

        // if there are markers left, create sections based on them
        if (!markers.isEmpty()) {
            bool beginParsed = false;
            QStringList names;
            for (int i = 0; i < markers.count(); i++) {
                RenderSection section;
                if (!beginParsed && i == 0 && markers.at(i).time().frames(fps) != m_boundingIn) {
                    i -= 1;
                    beginParsed = true;
                    section.name = i18n("begin");
                }

                // in point and name of section
                section.in = m_boundingIn;
                if (i >= 0) {
                    section.name = markers.at(i).comment();
                    section.in = markers.at(i).time().frames(fps);
                }
                section.name.replace(QLatin1Char(':'), QLatin1Char('_'));
                section.name.replace(QLatin1Char('?'), QLatin1Char('_'));
                section.name.replace(QLatin1Char('/'), QLatin1Char('_'));
                section.name.replace(QLatin1Char('\\'), QLatin1Char('_'));
                section.name = QStringUtils::getUniqueName(names, section.name);
                names << section.name;

                // out point of section
                section.out = m_boundingOut;
                if (i + 1 < markers.count()) {
                    section.out = qMin(markers.at(i + 1).time().frames(fps) - 1, m_boundingOut);
                }

                sections.push_back(section);
            }
        }
    }
    return sections;
}

int RenderRequest::guideSectionsCount()
{
    std::vector<RenderRequest::RenderSection> sections = RenderRequest::getGuideSections();
    return sections.size();
}

QVector<std::pair<int, int>> RenderRequest::getSectionsInOut()
{
    std::vector<RenderRequest::RenderSection> sections = RenderRequest::getGuideSections();
    QVector<std::pair<int, int>> results;
    for (auto &sec : sections) {
        results.append({sec.in, sec.out});
    }
    return results;
}

QStringList RenderRequest::getSectionsNames()
{
    QStringList names;
    std::vector<RenderRequest::RenderSection> sections = RenderRequest::getGuideSections();
    for (const auto &section : sections) {
        names << section.name;
    }
    return names;
}

void RenderRequest::addErrorMessage(const QString &error)
{
    m_errors.append(error);
}

QStringList RenderRequest::errorMessages()
{
    return m_errors;
}
