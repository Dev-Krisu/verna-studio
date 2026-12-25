/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "render/exportsettings.h"

#include <QPoint>
#include <QTimer>
#include <QWidget>
#include <functional>
#include <memory>

class ExportDestinations;
class MarkerCategoryChooser;
class MarkerListModel;
class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;
class RenderQueue;

/** @class RenderWidget
    @brief The settings of the Export workspace, with the export button and the list of exports below them.

    A tile of ExportDestinations sets everything at once, every setting can be changed here afterwards. Problems are shown
    above the export button before the export is started.
 */
class RenderWidget : public QWidget
{
    Q_OBJECT

public:
    explicit RenderWidget(QWidget *parent = nullptr);
    ~RenderWidget() override;

    /** @brief The tiles. They are displayed in their own panel, on the other side of the monitor. */
    QWidget *destinationsPanel() const;
    const ExportSettings &settings() const;
    /** @brief The exported frames, the end is not included. */
    QPoint range() const;

    void setGuides(std::weak_ptr<MarkerListModel> guidesModel);
    /** @brief Load the settings that were saved with the project. */
    void setRenderProfile(const QMap<QString, QString> &properties);
    void setRenderProgress(const QString &file, int progress);
    void setRenderStatus(const QString &file, int status, const QString &error);

    int waitingJobsCount() const;
    int runningJobsCount() const;
    bool isRendering() const;
    /** @brief Let the waiting exports continue after the program is closed. */
    bool startWaitingRenderJobs();
    /** @brief Forget the exports that were not started yet. */
    void removeWaitingRenderJobs();

public Q_SLOTS:
    /** @brief Something in the project changed: its duration, clips or description. */
    void refresh();
    /** @brief The choices depend on the settings and on the format of the project. */
    void updateControls();
    /** @brief The user chose another range in the timeline. */
    void zoneDurationChanged();
    /** @brief Export only a part of the video.
        @param finished false while the user is still moving the range */
    void setRange(const QPoint &range, bool finished);
    /** @brief The project has another file name, the exported file gets the same one. */
    void resetRenderPath(const QString &path);
    /** @brief The folder for exported files changed. */
    void updateDocumentPath();
    void updateMissingClipsCount(int total, int used);
    void slotAbortCurrentJob();

Q_SIGNALS:
    void settingsChanged(const ExportSettings &settings);
    void rangeChanged(const QPoint &range);
    /** @brief Save these values in the project. */
    void selectedRenderProfile(const QMap<QString, QString> &properties);
    void abortProcess(const QString &file);
    void shutdown();
    void closeAfterRender();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    enum class AfterExport { Nothing, ShowFolder, Play, AddToProject, Close, ShutDown };
    /** Something the user should know before the export */
    struct Check
    {
        QString text;
        /** The export is not possible */
        bool isError{false};
        /** What can be done about it, can be empty */
        QString action;
        std::function<void()> run;
    };

    ExportSettings m_settings;
    /** Export only the zone of the timeline */
    bool m_useZone{false};
    QPoint m_zone;
    QString m_folder;
    int m_missingClips{0};
    std::weak_ptr<MarkerListModel> m_guides;
    RenderQueue *m_queue;
    bool m_warnedAboutMemory{false};
    /** The controls are being set by the program */
    bool m_updating{false};
    /** Clips, free space and sound can change without a message */
    QTimer m_checkTimer;

    ExportDestinations *m_destinations;
    QLineEdit *m_name;
    QToolButton *m_folderButton;
    QComboBox *m_fileType;
    QComboBox *m_quality;
    QFormLayout *m_fileRows;
    QWidget *m_picture;
    QFormLayout *m_pictureRows;
    QComboBox *m_shape;
    QComboBox *m_background;
    QComboBox *m_size;
    QComboBox *m_frameRate;
    QCheckBox *m_graphicsCard;
    QLabel *m_graphicsCardHint;
    QComboBox *m_rangeType;
    QLabel *m_rangeText;
    QCheckBox *m_split;
    MarkerCategoryChooser *m_splitCategory;
    QCheckBox *m_metadata;
    QComboBox *m_afterExport;
    QWidget *m_checks;
    QStringList m_shownChecks;
    QLabel *m_summary;
    QPushButton *m_exportButton;

    QWidget *createSection(QVBoxLayout *layout, const QString &title, QFormLayout *&rows);
    QWidget *createAdvanced();
    QComboBox *createChoice(const QString &toolTip = {});
    void changeSettings(const ExportSettings &settings);
    void changeFileType(ExportSettings::FileType type);
    void updateSummary();
    void updateChecks();
    QList<Check> checks() const;
    /** @brief First frame of the range without a clip, or -1. */
    int emptyPlace() const;
    QString memoryProblem() const;
    void saveSettings();
    QString exportFile() const;
    void setExportFile(const QString &file);
    void chooseFolder();
    void saveTile();
    double framesPerSecond() const;
    QSize pictureSize() const;
    QString graphicsCardEncoder() const;
    void startExport();
};
