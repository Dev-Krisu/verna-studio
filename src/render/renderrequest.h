/*
    SPDX-FileCopyrightText: 2023 Julius Künzel <julius.kuenzel@kde.org>
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "bin/model/markerlistmodel.hpp"
#include "doc/kdenlivedoc.h"
#include "exportsettings.h"
#include "renderpresets/renderpresetmodel.hpp"

#include <optional>

class RenderRequest
{
public:
    friend class KdenliveTests;
    RenderRequest();

    struct RenderJob
    {
        /** @brief The path to the playlist that will be passed to the melt executable */
        QString playlistPath;
        /** @brief The path to the rendered file */
        QString outputPath;
        /** @brief The film is rendered to this file first when the output file is a GIF that is created from it */
        QString gifSource;
        /** @brief Files that are not needed any more when the job is over */
        QStringList temporaryFiles;
    };

    /** @brief Set frame range that should be rendered
     *  @param in The in point in frames. -1 means project start.
     *  @param out The out point in frames. -1 means project end.
     */
    void setBounds(int in, int out);
    void setOutputFile(const QString &filename);
    void setPresetParams(const RenderPresetParams &params);
    /** @brief Load render params from a profile name */
    void loadPresetParams(const QString &profileName);
    /** @brief Use the choices of the Export workspace instead of preset params.
     *  @param encoder see ExportSettings::graphicsCardEncoder()
     */
    void setExportSettings(const ExportSettings &settings, const QString &encoder, bool withMetadata);
    void setGuideParams(std::weak_ptr<MarkerListModel> model, bool enableMultiExport, int filterCategory);

    std::vector<RenderJob> process();

    QStringList errorMessages();

    static QStringList argsByJob(const RenderJob &job, bool addPid = true);

    /** @brief Some methods used for tests */
    int guideSectionsCount();
    QVector<std::pair<int, int>> getSectionsInOut();
    QStringList getSectionsNames();

protected:
    int m_boundingIn;
    int m_boundingOut;

private:
    struct RenderSection
    {
        int in;
        int out;
        QString name;
    };

    RenderPresetParams m_presetParams;
    std::optional<ExportSettings> m_settings;
    QString m_encoder;
    bool m_withMetadata = false;
    QString m_outputFile;
    std::weak_ptr<MarkerListModel> m_guidesModel;
    bool m_guideMultiExport = false;
    int m_guideCategory = -1; /// category used as filter if @variable guideMultiExport is @value true

    QStringList m_errors;

    std::vector<RenderSection> getGuideSections();
    /** @brief Everything the encoder needs to know. */
    QMap<QString, QString> encoderParameters() const;

    static QString createEmptyTempFile(const QString &extension);

    void addErrorMessage(const QString &error);
};
