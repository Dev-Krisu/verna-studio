/*
    SPDX-FileCopyrightText: 2008 Jean-Baptiste Mardelle <jb@kdenlive.org>

SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "definitions.h"

#include <KConfigDialog>
#include <KProcess>

#include <QColor>
#include <QMap>

class EncodingProfilesChooser;
class EncodingTimelinePreviewProfilesChooser;
class GuideCategories;
class KColorButton;
class KUrlRequester;
class PluginsSettings;
class ProfileWidget;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class SettingsCard;
class SettingsPage;

/** @class KdenliveSettingsDialog
    @brief The settings of the program, sorted by what the user does.

    Controls that are named after a setting are handled by KConfigDialog. The others are saved in updateSettings().
 */
class KdenliveSettingsDialog : public KConfigDialog
{
    Q_OBJECT

public:
    KdenliveSettingsDialog(QMap<QString, QString> mappable_actions, bool gpuAllowed, QWidget *parent = nullptr);
    ~KdenliveSettingsDialog() override;
    void showPage(Kdenlive::ConfigPage page, int option);
    void checkProfile();
    /** @brief update kdenlive settings for external app path if they were changed outside config dialog */
    void updateExternalApps();

protected:
    void showHelp() override;

protected Q_SLOTS:
    void updateSettings() override;
    void updateWidgets() override;
    bool hasChanged() override;
    void accept() override;

private Q_SLOTS:
    void slotCheckShuttle(bool enabled);
    void slotUpdateShuttleDevice(int ix = 0);
    void slotReadAudioDevices();
    void slotCheckAlsaDriver();
    void slotCheckAudioBackend();
    void slotAddTranscode();
    void slotDeleteTranscode();
    /** @brief Update current transcoding profile. */
    void slotUpdateTranscodingProfile();
    /** @brief Enable / disable the update profile button. */
    void slotEnableTranscodeUpdate();
    /** @brief Update display of current transcoding profile parameters. */
    void slotSetTranscodeProfile();
    void slotShuttleModified();
    void slotDialogModified();
    void slotReloadBlackMagic();
    void slotReloadShuttleDevices();
    /** @brief fill list of connected monitors */
    void fillMonitorData();
    /** @brief Open external proxies config dialog */
    void configureExternalProxies();
    /** @brief Open an external browser window */
    void openBrowserUrl(const QString &url);
    void loadExternalProxyProfiles();
    /** @brief Enable/disable Breeze drag window from empty areas behavior */
    void slotUpdateBreezeDrag(bool dragOnTitleBar);
    /** @brief Use current device's default recording profile */
    void useRecordDefault();

private:
    /** @brief The color of one kind of clip. A transparent color is stored if the user did not change it. */
    struct ClipColor
    {
        ClipType::ProducerType type;
        KColorButton *button;
        QColor (*stored)();
        void (*store)(const QColor &);
    };

    QMap<Kdenlive::ConfigPage, KPageWidgetItem *> m_pages;

    // General
    QSpinBox *m_autosaveTime;
    /** @brief Only for desktops other than Plasma, nullptr otherwise. */
    QCheckBox *m_dragFromTitlebarOnly{nullptr};
    bool m_breezeDragFromTitlebarOnly{false};

    // Appearance
    QComboBox *m_tabPosition;
    QList<ClipColor> m_clipColors;

    // New projects
    ProfileWidget *m_pw;
    QSpinBox *m_videoTracks;
    QSpinBox *m_audioTracks;
    QComboBox *m_projectStorage;
    KUrlRequester *m_projectFolder;
    EncodingTimelinePreviewProfilesChooser *m_tlPreviewProfiles;
    EncodingProfilesChooser *m_proxyProfiles;
    EncodingProfilesChooser *m_alphaProxyProfiles;
    QComboBox *m_cameraProxyProfile;
    QPlainTextEdit *m_proxyParameters;
    GuideCategories *m_guidesCategories;
    GuideCategories *m_projectBinTagsCategories;

    // Import and clips
    QCheckBox *m_builtInEffects;
    QLineEdit *m_addedExtensions;
    QPlainTextEdit *m_supportedTypes;
    QListWidget *m_transcodeList;
    QWidget *m_transcodeEditor;
    QLineEdit *m_transcodeDescription;
    QLineEdit *m_transcodeExtension;
    QPlainTextEdit *m_transcodeParameters;
    QCheckBox *m_transcodeAudioOnly;
    QPushButton *m_transcodeUpdate;

    // Timeline
    QSpinBox *m_trackHeight;
    QCheckBox *m_autoscroll;
    QCheckBox *m_centeredPlayhead;
    QComboBox *m_shortcutSet;
    QComboBox *m_trackCompositing;

    // Preview and sound
    QComboBox *m_fullscreenMonitor;
    QComboBox *m_audioBackend;
    QComboBox *m_audioDriver;
    QComboBox *m_audioDevice;
    QCheckBox *m_gpuProcessing;
    QCheckBox *m_blackmagicPreview;
    QComboBox *m_blackmagicOutput;
    KProcess m_readProcess;

    // Recording
    QComboBox *m_recordDevice;
    QSlider *m_recordVolume;
    QComboBox *m_recordChannels;
    QComboBox *m_recordSampleRate;
    QComboBox *m_recordSampleFormat;
    QPushButton *m_recordDefaults;
    QComboBox *m_blackmagicInput;
    EncodingProfilesChooser *m_decklinkProfiles;

    // Files and performance
    QCheckBox *m_libraryInDefaultFolder;
    KUrlRequester *m_libraryFolder;
    QLineEdit *m_imageEditor;
    QLineEdit *m_audioEditor;
    QLineEdit *m_videoEditor;
    QLineEdit *m_animationEditor;
    QSpinBox *m_backgroundTasks;
    KUrlRequester *m_ffmpegPath;
    KUrlRequester *m_ffplayPath;
    KUrlRequester *m_ffprobePath;

    PluginsSettings *m_pluginsPage;

    // Jog shuttle
    QMap<QString, QString> m_mappable_actions;
    QCheckBox *m_shuttleEnabled{nullptr};
    QComboBox *m_shuttleDevices{nullptr};
    QLineEdit *m_shuttleDevice{nullptr};
    /** @brief One list per button of the largest known device, the unused ones are hidden. */
    QList<QComboBox *> m_shuttleButtons;
    /** @brief The number of buttons of the current device */
    int m_shuttleButtonCount{0};

    /** @brief A setting that is not handled by KConfigDialog has changed. */
    bool m_modified{false};
    bool m_shuttleModified{false};
    /** @brief All pages are created, the controls can be read. */
    bool m_ready{false};

    void initGeneralPage();
    void initJogShuttle(SettingsPage *page);
    void initAppearancePage();
    void initProjectPage();
    void initProxies(SettingsPage *page);
    void initImportPage();
    void initTranscoding(SettingsPage *page);
    void initTimelinePage();
    void initPlaybackPage(bool gpuAllowed);
    void initCapturePage();
    void initFilesPage();
    void initPluginsPage();
    void initDevices();

    /** @brief Add a line to choose a folder or a file, stored as the text of its field. */
    KUrlRequester *addPath(SettingsCard *card, const QString &setting, const QString &title, const QString &description, bool folder);
    /** @brief Add a line for the path of another program. */
    QLineEdit *addProgram(SettingsCard *card, const QString &setting, const QString &title, const QString &question);

    /** @brief List all file types that can be imported. */
    void showSupportedTypes();
    void loadTranscodeProfiles();
    void saveTranscodeProfiles();
    /** @brief The text that is stored for the transcoding profile in the editor */
    QString transcodeProfile() const;
    void setupJogshuttleBtns(const QString &device);
    /** @brief The actions for the buttons, as shown in the lists */
    QStringList shuttleActionNames() const;
    /** @brief Choose the stored actions in the lists of the buttons. */
    void loadShuttleActions();
    /** @brief The actions of the buttons, as text for the settings */
    QString shuttleActions() const;
    /** @brief Fill a combobox with the found blackmagic devices */
    static bool getBlackMagicDeviceList(QComboBox *devicelist, bool force = false);
    static bool getBlackMagicOutputDeviceList(QComboBox *devicelist, bool force = false);
    /** @brief Init QtMultimedia audio record settings */
    void initAudioRecDevice();
    void updateRecordProperties();

Q_SIGNALS:
    void doResetConsumer(bool fullReset);
    void updateLibraryFolder();
    /** @brief A settings changed that requires a Kdenlive restart, trigger it */
    void restartKdenlive(bool resetConfig = false);
    void checkTabPosition();
    /** @brief An important timeline property changed, prepare for a reset */
    void resetView();
};
