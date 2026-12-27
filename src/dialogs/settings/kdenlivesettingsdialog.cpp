/*
    SPDX-FileCopyrightText: 2021 Jean-Baptiste Mardelle <jb@kdenlive.org>

SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlivesettingsdialog.h"
#include "bin/mediabrowser.h"
#include "core.h"
#include "dialogs/customcamcorderdialog.h"
#include "dialogs/encodingprofilesdialog.h"
#include "dialogs/wizard.h"
#include "doc/kdenlivedoc.h"
#include "filefilter.h"
#include "kdenlivesettings.h"
#include "mainwindow.h"
#include "monitor/monitor.h"
#include "pluginssettings.h"
#include "profiles/profilemodel.hpp"
#include "profiles/profilerepository.hpp"
#include "project/dialogs/guidecategories.h"
#include "project/dialogs/profilewidget.h"
#include "project/projectmanager.h"
#include "settingspage.h"
#include "timeline2/view/timelinecontroller.h"
#include "timeline2/view/timelinewidget.h"
#include "utils/shortcutsets.h"

#include "kdenlive_debug.h"
#include <KActionCollection>
#include <KColorButton>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KLineEdit>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>
#include <KUrlRequester>
#include <KUrlRequesterDialog>
#include <kddockwidgets/Config.h>
#include <kddockwidgets/LayoutSaver.h>

#include <QAudioDevice>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMediaDevices>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

#ifdef USE_JOGSHUTTLE
#include "jogshuttle/jogshuttle.h"
#include "jogshuttle/jogshuttleconfig.h"
#endif

namespace {

constexpr int PathWidth = 320;
constexpr int MaximumShuttleButtons = 15;

QToolButton *createToolButton(const QString &icon, const QString &toolTip)
{
    auto *button = new QToolButton;
    button->setIcon(QIcon::fromTheme(icon));
    button->setToolTip(toolTip);
    button->setAccessibleName(toolTip);
    return button;
}

QString moviesFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
}

} // namespace

KdenliveSettingsDialog::KdenliveSettingsDialog(QMap<QString, QString> mappable_actions, bool gpuAllowed, QWidget *parent)
    : KConfigDialog(parent, QStringLiteral("settings"), KdenliveSettings::self())
    , m_mappable_actions(std::move(mappable_actions))
{
    setWindowModality(Qt::ApplicationModal);
    setFaceType(KPageDialog::FlatList);

    initGeneralPage();
    initAppearancePage();
    initProjectPage();
    initImportPage();
    initTimelinePage();
    initPlaybackPage(gpuAllowed);
    initCapturePage();
    initFilesPage();
    initPluginsPage();
    m_modified = false;
    m_ready = true;

    if (auto *search = findChild<QWidget *>(QStringLiteral("KPageView::Search"))) {
        if (auto *searchLine = search->findChild<QLineEdit *>()) {
            connect(searchLine, &QLineEdit::textChanged, this, [this](const QString &text) {
                const QList<SettingsPage *> pages = findChildren<SettingsPage *>();
                for (SettingsPage *page : pages) {
                    page->showMatches(text);
                }
            });
        }
    }

    // Config dialog size
    KConfigGroup settingsGroup(KSharedConfig::openConfig(), "settings");
    const QSize optimalSize = settingsGroup.readEntry("dialogSize", QSize(1140, 740));
    resize(optimalSize.boundedTo(QGuiApplication::primaryScreen()->availableSize() * 0.9));
}

KdenliveSettingsDialog::~KdenliveSettingsDialog() = default;

void KdenliveSettingsDialog::initGeneralPage()
{
    auto *page = new SettingsPage;

    SettingsCard *start = page->addCard(i18n("Program start"));
    start->addSwitch(QStringLiteral("showWelcome"), i18n("Show Welcome screen at startup"));
    start->addSwitch(QStringLiteral("checkForUpdate"), i18n("Check for updates"));

    SettingsCard *backup = page->addCard(i18n("Backup of the project"));
    QCheckBox *autosave = backup->addSwitch(QStringLiteral("crashrecovery"), i18n("Save a backup while working"),
                                            i18n("If the program closes unexpectedly, you can continue from the last backup."));
    m_autosaveTime =
        backup->addNumber(QStringLiteral("autosave_time"), i18n("Time between backups"), QString(), 5, 600, i18nc("@item suffix, seconds", " s"));
    auto *autosaveChanges =
        backup->addNumber(QStringLiteral("autosave_ops"), i18n("Changes between backups"), i18n("A backup is also saved after this many changes."), 10, 200);
    SettingsCard::enableWith(autosave, {m_autosaveTime, autosaveChanges});

    SettingsCard *computer = page->addCard(i18n("Computer"));
    QCheckBox *power = computer->addSwitch(QStringLiteral("usePowerManagement"), i18n("Prevent sleep when playing and rendering"));
#if defined Q_OS_MAC
    // Power management not implemented on Mac
    power->setEnabled(false);
#else
    Q_UNUSED(power)
#endif

    // Window drag behavior on non KDE desktops
    if (qgetenv("XDG_CURRENT_DESKTOP") != QLatin1String("KDE")) {
        m_dragFromTitlebarOnly = computer->addSwitch(QString(), i18n("Drag window from titlebar only"),
                                                     i18n("This will apply to all KDE applications using the Breeze style."));
        auto cfg = KSharedConfig::openConfig(QStringLiteral("breezerc"), KConfig::SimpleConfig, QStandardPaths::GenericConfigLocation);
        KConfigGroup group(cfg, "Style");
        if (group.readEntry(QStringLiteral("WindowDragMode")) == QLatin1String("WD_NONE")) {
            m_dragFromTitlebarOnly->setChecked(true);
            m_breezeDragFromTitlebarOnly = true;
        }
        KConfigGroup settingsGroup(KSharedConfig::openConfig(), "KDE");
        const QString currentStyle = settingsGroup.readEntry(QStringLiteral("widgetStyle")).toLower();
        SettingsCard::rowOf(m_dragFromTitlebarOnly)->setVisible(currentStyle.isEmpty() || currentStyle == QLatin1String("breeze"));
        connect(m_dragFromTitlebarOnly, &QCheckBox::toggled, this, &KdenliveSettingsDialog::slotDialogModified);
    }

    initJogShuttle(page);

    SettingsCard *developer = page->addAdvancedCard(i18n("For developers"));
    developer->addSwitch(QStringLiteral("uiDebugMode"), i18n("Enable debug mode"),
                         i18n("Shows technical information in the window. Only needed to look for errors in the program."));

    auto *item = addPage(page, i18n("General"), QStringLiteral("configure"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageGeneral, item);
}

void KdenliveSettingsDialog::initJogShuttle(SettingsPage *page)
{
#ifdef USE_JOGSHUTTLE
    SettingsCard *card = page->addAdvancedCard(i18n("Jog Shuttle"));
    m_shuttleEnabled = card->addSwitch(QStringLiteral("enableshuttle"), i18n("Enable Jog Shuttle device"),
                                       i18n("A knob with buttons to move through the film, connected to the computer."));
    m_shuttleDevices = SettingsCard::createChoice(QString());
    QToolButton *reload = createToolButton(QStringLiteral("view-refresh"), i18n("Look for devices again"));
    card->addRow(i18n("Device"), QString(), {reload, m_shuttleDevices});
    m_shuttleDevice = new QLineEdit;
    m_shuttleDevice->setObjectName(QStringLiteral("kcfg_shuttledevice"));
    m_shuttleDevice->setMinimumWidth(PathWidth);
    card->addRow(i18n("Device name"), QString(), {m_shuttleDevice});
    SettingsCard::enableWith(m_shuttleEnabled, {m_shuttleDevices, m_shuttleDevice});
    for (int i = 1; i <= MaximumShuttleButtons; ++i) {
        QComboBox *button = card->addChoice(QString(), i18n("Button %1", i), QString(), shuttleActionNames());
        connect(button, &QComboBox::activated, this, &KdenliveSettingsDialog::slotShuttleModified);
        m_shuttleButtons << button;
    }
    SettingsCard::enableWith(m_shuttleEnabled, QList<QWidget *>(m_shuttleButtons.cbegin(), m_shuttleButtons.cend()));

    connect(m_shuttleEnabled, &QCheckBox::toggled, this, &KdenliveSettingsDialog::slotCheckShuttle);
    connect(m_shuttleDevices, &QComboBox::activated, this, &KdenliveSettingsDialog::slotUpdateShuttleDevice);
    connect(reload, &QAbstractButton::clicked, this, &KdenliveSettingsDialog::slotReloadShuttleDevices);
    slotCheckShuttle(KdenliveSettings::enableshuttle());
#elif defined(Q_OS_WIN)
    SettingsCard *card = page->addAdvancedCard(i18n("Jog Shuttle"));
    auto *info = new QLabel(i18n("For device configuration see <a "
                                 "href=\"https://docs.kdenlive.org/getting_started/configure_kdenlive/configuration_jogshuttle.html"
                                 "#windows?utm_campaign=kdenlive_inapp&utm_term=jogshuttle_settings\">our "
                                 "documentation</a>."));
    connect(info, &QLabel::linkActivated, this, &KdenliveSettingsDialog::openBrowserUrl);
    card->addContent(info);
#else
    Q_UNUSED(page)
#endif
}

void KdenliveSettingsDialog::initAppearancePage()
{
    auto *page = new SettingsPage;

    if (auto *tc = pCore->window()->getCurrentTimeline()->controller()) {
        SettingsCard *clips = page->addCard(i18n("Colors of clips in the timeline"));
        const auto addClipColor = [this, tc, clips](const QString &title, ClipType::ProducerType type, QColor (*stored)(), void (*store)(const QColor &)) {
            KColorButton *button = clips->addColor(QString(), title);
            button->setAlphaChannelEnabled(true);
            button->setColor(tc->getTimelineClipColor(type));
            connect(button, &KColorButton::changed, this, &KdenliveSettingsDialog::slotDialogModified);
            m_clipColors.append({type, button, stored, store});
        };
        addClipColor(i18n("Video"), ClipType::Video, &KdenliveSettings::videoColor, &KdenliveSettings::setVideoColor);
        addClipColor(i18n("Audio"), ClipType::Audio, &KdenliveSettings::audioColor, &KdenliveSettings::setAudioColor);
        addClipColor(i18n("Titles"), ClipType::Text, &KdenliveSettings::titleColor, &KdenliveSettings::setTitleColor);
        addClipColor(i18n("Images"), ClipType::Image, &KdenliveSettings::imageColor, &KdenliveSettings::setImageColor);
        addClipColor(i18n("Slideshows"), ClipType::SlideShow, &KdenliveSettings::slideshowColor, &KdenliveSettings::setSlideshowColor);
        auto *reset = new QPushButton(i18n("Reset clip colors to default"));
        clips->addRow(QString(), QString(), {reset});
        connect(reset, &QPushButton::clicked, this, [this, tc]() {
            for (const ClipColor &color : std::as_const(m_clipColors)) {
                color.button->setColor(tc->getDefaultClipColor(color.type));
            }
        });
    }

    SettingsCard *preview = page->addCard(i18n("Colors in the preview"));
    preview->addColor(QStringLiteral("window_background"), i18n("Background around the picture"));
    preview->addRow(i18n("Audio thumbnail"), i18n("Two colors, the channels alternate between them."),
                    {SettingsCard::createColor(QStringLiteral("thumbColor1")), SettingsCard::createColor(QStringLiteral("thumbColor2"))});
    preview->addColor(QStringLiteral("safeColor"), i18n("Safe zone"), i18n("The part of the picture that is visible on every screen."));
    preview->addColor(QStringLiteral("overlayColor"), i18n("Composition guides"));
    const QString pixels = i18nc("@item suffix, pixels", " px");
    preview->addRow(i18n("Grid"), i18n("Width and height of one field."),
                    {SettingsCard::createNumber(QStringLiteral("monitorGridH"), 2, 2000, pixels),
                     SettingsCard::createNumber(QStringLiteral("monitorGridV"), 2, 2000, pixels)});

    SettingsCard *panels = page->addCard(i18n("Panels"));
    m_tabPosition = panels->addChoice(QStringLiteral("tabposition"), i18n("Tab position"), i18n("For panels that share one place in the window."),
                                      {i18n("Top"), i18n("Bottom")});

    auto *item = addPage(page, i18n("Appearance"), QStringLiteral("color-management"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageAppearance, item);
}

void KdenliveSettingsDialog::initProjectPage()
{
    auto *page = new SettingsPage;
    page->addHint(i18n("These are the default settings for new projects. To edit the parameters of the current project, use the project settings."));

    m_pw = new ProfileWidget(this);
    m_pw->setMinimumHeight(260);
    page->addCard(i18n("Video format"))->addContent(m_pw);

    SettingsCard *tracks = page->addCard(i18n("Tracks"));
    m_videoTracks = tracks->addNumber(QStringLiteral("videotracks"), i18n("Video tracks"), QString(), 0, 99);
    m_audioTracks = tracks->addNumber(QStringLiteral("audiotracks"), i18n("Audio tracks"), QString(), 0, 99);
    tracks->addChoice(QStringLiteral("audio_channels"), i18n("Audio channels"), QString(), {i18n("2 channels (stereo)"), i18n("4 channels"), i18n("6 channels")});
    // At least one track has to stay
    connect(m_videoTracks, &QSpinBox::valueChanged, this, [this]() {
        if (m_videoTracks->value() + m_audioTracks->value() <= 0) {
            m_videoTracks->setValue(1);
        }
    });
    connect(m_audioTracks, &QSpinBox::valueChanged, this, [this]() {
        if (m_videoTracks->value() + m_audioTracks->value() <= 0) {
            m_audioTracks->setValue(1);
        }
    });

    // Project folder
    SettingsCard *folder = page->addCard(i18n("Project folder"));
    m_projectStorage = folder->addChoice(QString(), i18n("Where to keep the files of a project"), i18n("Proxy clips, previews and recordings, for example."));
    m_projectStorage->addItem(i18n("Default place"), StoreInDefaultLocation);
    m_projectStorage->addItem(i18n("Next to the project file"), StoreWithProjectFile);
    m_projectStorage->addItem(i18n("Another folder"), StoreInCustomFolder);
    m_projectFolder = addPath(folder, QString(), i18n("Folder"), QString(), true);
    m_projectFolder->setUrl(QUrl::fromLocalFile(KdenliveSettings::defaultprojectfolder()));
    const auto showProjectFolder = [this]() {
        SettingsCard::rowOf(m_projectFolder)->setVisible(m_projectStorage->currentData().toInt() == StoreInCustomFolder);
    };
    connect(m_projectStorage, &QComboBox::currentIndexChanged, this, showProjectFolder);
    m_projectStorage->setCurrentIndex(qMax(0, m_projectStorage->findData(KdenliveSettings::defaultprojectstoragetype())));
    showProjectFolder();
    connect(m_projectStorage, &QComboBox::currentIndexChanged, this, &KdenliveSettingsDialog::slotDialogModified);
    connect(m_projectFolder, &KUrlRequester::textChanged, this, &KdenliveSettingsDialog::slotDialogModified);

    initProxies(page);

    m_guidesCategories = new GuideCategories(nullptr, this);
    m_projectBinTagsCategories = new GuideCategories(nullptr, this, true);
    auto *categories = new QWidget;
    auto *categoriesLayout = new QHBoxLayout(categories);
    categoriesLayout->setContentsMargins(0, 0, 0, 0);
    categoriesLayout->setSpacing(12);
    categoriesLayout->addWidget(m_guidesCategories, 1);
    categoriesLayout->addWidget(m_projectBinTagsCategories, 1);
    page->addCard(i18n("Markers and Tags"))->addContent(categories);

    // Timeline preview
    const QString currentPreviewData = KdenliveSettings::previewparams().isEmpty()
                                           ? QString()
                                           : QStringLiteral("%1;%2").arg(KdenliveSettings::previewparams(), KdenliveSettings::previewextension());
    m_tlPreviewProfiles = new EncodingTimelinePreviewProfilesChooser(this, true, currentPreviewData, false);
    page->addAdvancedCard(i18n("Timeline preview"))
        ->addContent(m_tlPreviewProfiles, i18n("Encoding profile"), i18n("The format of the parts of the timeline that are rendered in advance to play smoothly."));

    // Select profile
    m_pw->loadProfile(KdenliveSettings::default_profile().isEmpty() ? pCore->getCurrentProfile()->path() : KdenliveSettings::default_profile());
    m_tlPreviewProfiles->filterPreviewProfiles(m_pw->selectedProfile());
    connect(m_pw, &ProfileWidget::profileChanged, this, [this]() { m_tlPreviewProfiles->filterPreviewProfiles(m_pw->selectedProfile()); });
    connect(m_pw, &ProfileWidget::profileChanged, this, &KdenliveSettingsDialog::slotDialogModified);
    connect(m_tlPreviewProfiles, &EncodingTimelinePreviewProfilesChooser::currentIndexChanged, this, &KdenliveSettingsDialog::slotDialogModified);

    auto *item = addPage(page, i18n("New Projects"), QStringLiteral("project-defaults"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageProjectDefaults, item);
}

void KdenliveSettingsDialog::initProxies(SettingsPage *page)
{
    const QString pixels = i18nc("@item suffix, pixels", " px");
    SettingsCard *card = page->addCard(i18n("Proxy clips"));
    QCheckBox *enabled = card->addSwitch(QStringLiteral("enableproxy"), i18n("Enable proxy clips"),
                                         i18n("Smaller copies are used for smooth editing. The finished film is made from the original files."));
    QSpinBox *videoLimit = SettingsCard::createNumber(QStringLiteral("proxyminsize"), 0, 10000, pixels);
    QCheckBox *videos = card->addSwitch(QStringLiteral("generateproxy"), i18n("Generate for videos larger than"), QString(), {videoLimit});
    QSpinBox *videoSize = card->addNumber(QStringLiteral("proxyscale"), i18n("Width of the video copies"), QString(), 200, 100000, pixels);
    QSpinBox *imageLimit = SettingsCard::createNumber(QStringLiteral("proxyimageminsize"), 500, 100000, pixels);
    QCheckBox *images = card->addSwitch(QStringLiteral("generateimageproxy"), i18n("Generate for images larger than"), QString(), {imageLimit});
    QSpinBox *imageSize = card->addNumber(QStringLiteral("proxyimagesize"), i18n("Width of the image copies"), QString(), 200, 100000, pixels);

    SettingsCard *advanced = page->addAdvancedCard(i18n("Proxy clips"));
    m_cameraProxyProfile = SettingsCard::createChoice(QStringLiteral("external_proxy_profile"));
    QToolButton *configure = createToolButton(QStringLiteral("configure"), i18n("Configure profiles"));
    QCheckBox *camera = advanced->addSwitch(QStringLiteral("externalproxy"), i18n("Use the small copies made by the camera"),
                                            i18n("Some cameras save a second, smaller file for every recording."), {configure, m_cameraProxyProfile});
    loadExternalProxyProfiles();
    connect(configure, &QToolButton::clicked, this, &KdenliveSettingsDialog::configureExternalProxies);

    m_proxyProfiles = new EncodingProfilesChooser(this, EncodingProfilesManager::ProxyClips, true, QStringLiteral("proxy_profile"));
    QWidget *profileRow = advanced->addContent(m_proxyProfiles, i18n("Encoding profile"));
    m_alphaProxyProfiles = new EncodingProfilesChooser(this, EncodingProfilesManager::ProxyAlphaClips, true, QStringLiteral("alpha_profile"));
    QWidget *alphaRow = advanced->addContent(m_alphaProxyProfiles, i18n("Encoding profile for transparent clips"));

    SettingsCard::enableWith(enabled, {videos, videoSize, images, imageSize, camera});
    for (QWidget *row : {profileRow, alphaRow}) {
        row->setEnabled(false);
        connect(enabled, &QCheckBox::toggled, row, &QWidget::setEnabled);
    }

    auto *parameters = new QWidget;
    auto *parametersLayout = new QVBoxLayout(parameters);
    parametersLayout->setContentsMargins(0, 0, 0, 0);
    m_proxyParameters = new QPlainTextEdit(KdenliveSettings::safeFFmpegParams().join(QLatin1Char(',')));
    m_proxyParameters->setMaximumHeight(QFontMetrics(font()).lineSpacing() * 5);
    parametersLayout->addWidget(m_proxyParameters);
    auto *resetParameters = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-reset")), i18n("Reset"));
    parametersLayout->addWidget(resetParameters, 0, Qt::AlignRight);
    advanced->addContent(parameters, i18n("Allowed FFmpeg parameters for proxy clips"), i18n("Separated by commas."));
    connect(m_proxyParameters, &QPlainTextEdit::textChanged, this, &KdenliveSettingsDialog::slotDialogModified);
    connect(resetParameters, &QPushButton::clicked, m_proxyParameters, &QPlainTextEdit::clear);
}

void KdenliveSettingsDialog::initImportPage()
{
    auto *page = new SettingsPage;

    SettingsCard *files = page->addCard(i18n("Adding files"));
    files->addSwitch(QStringLiteral("checkfirstprojectclip"), i18n("Compare the first clip with the project"),
                     i18n("If its format is different, you can change the project to match the clip."));
    files->addSwitch(QStringLiteral("keep_original_frame_size"), i18n("Keep clip original frame size on import"),
                     i18n("A clip with another size is not fitted to the picture of the project."));
    files->addSwitch(QStringLiteral("autoimagesequence"), i18n("Automatically import image sequences"),
                     i18n("Images with consecutive numbers become one clip."));
    files->addSwitch(QStringLiteral("ignoresubdirstructure"), i18n("Ignore subfolder structure on import"),
                     i18n("This will import all files into a toplevel folder"));

    SettingsCard *streams = page->addCard(i18n("Files with several streams"));
    streams->addSwitch(QStringLiteral("automultistreams"), i18n("Import all video streams without asking"));
    streams->addChoice(QStringLiteral("multistream"), i18n("Enabled audio streams"), QString(),
                       {i18n("All Audio Streams"), i18n("First Audio Stream"), i18n("First 2 Audio Streams")});
    streams->addSwitch(QStringLiteral("multistream_checktrack"), i18n("Check if project contains enough tracks"),
                       i18n("If there are not enough audio tracks, you can add them."));

    SettingsCard *durations = page->addCard(i18n("Default Durations"));
    static const QRegularExpression reg(R"((\+|-)?\d{2}:\d{2}:\d{2}(:||,)\d{2,3})");
    auto *validator = new QRegularExpressionValidator(reg, this);
    const auto addDuration = [validator, durations](const QString &setting, const QString &title) {
        auto *duration = new QLineEdit;
        duration->setObjectName(QStringLiteral("kcfg_") + setting);
        duration->setInputMask(pCore->timecode().mask());
        duration->setValidator(validator);
        duration->setAlignment(Qt::AlignCenter);
        duration->setFixedWidth(130);
        durations->addRow(title, QString(), {duration});
    };
    addDuration(QStringLiteral("image_duration"), i18n("Images"));
    addDuration(QStringLiteral("title_duration"), i18n("Titles"));
    addDuration(QStringLiteral("subtitle_duration"), i18n("Subtitles"));
    addDuration(QStringLiteral("color_duration"), i18n("Color clips"));
    addDuration(QStringLiteral("sequence_duration"), i18n("One image of an image sequence"));
    addDuration(QStringLiteral("mix_duration"), i18n("Transition between two clips of a track"));
    addDuration(QStringLiteral("transition_duration"), i18n("Composition of two tracks"));
    addDuration(QStringLiteral("fade_duration"), i18n("Fades"));

    SettingsCard *effects = page->addCard(i18n("Effects"));
    m_builtInEffects = effects->addSwitch(QStringLiteral("enableBuiltInEffects"), i18n("Enable Built-in Effects"),
                                          i18n("Flip, transform and volume are listed for every clip. They do nothing until you change something."));
    effects->addSwitch(QStringLiteral("disable_effect_parameters"), i18n("Disable parameters when the effect is disabled"));
    effects->addNumber(QStringLiteral("limitAutoKeyframesInterval"), i18n("Distance of automatic keyframes"),
                       i18n("If you change an effect during playback, keyframes are added. This is the smallest distance between them."), 2, 99,
                       i18nc("@item suffix, frames", " frames"));

    SettingsCard *metadata = page->addAdvancedCard(i18n("Information about recordings"));
    QCheckBox *exifTool = metadata->addSwitch(QStringLiteral("use_exiftool"), i18n("Get clip metadata with exiftool"));
    SettingsCard::rowOf(exifTool)->setEnabled(!QStandardPaths::findExecutable(QStringLiteral("exiftool")).isEmpty());
    metadata->addSwitch(QStringLiteral("use_magicLantern"), i18n("Get clip metadata created by Magic Lantern"));

    initTranscoding(page);

    SettingsCard *types = page->addAdvancedCard(i18n("File types"));
    m_addedExtensions = new QLineEdit;
    m_addedExtensions->setObjectName(QStringLiteral("kcfg_addedExtensions"));
    m_addedExtensions->setPlaceholderText(QStringLiteral("*.mp4 *.mov"));
    types->addContent(m_addedExtensions, i18n("Additional file types"));
    m_supportedTypes = new QPlainTextEdit;
    m_supportedTypes->setReadOnly(true);
    m_supportedTypes->setMaximumHeight(QFontMetrics(font()).lineSpacing() * 6);
    types->addContent(m_supportedTypes, i18n("Supported file types"));
    showSupportedTypes();

    auto *item = addPage(page, i18n("Import and Clips"), QStringLiteral("document-import"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageImport, item);
}

void KdenliveSettingsDialog::initTranscoding(SettingsPage *page)
{
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    m_transcodeList = new QListWidget;
    m_transcodeList->setMinimumHeight(180);
    layout->addWidget(m_transcodeList);

    m_transcodeEditor = new QWidget;
    auto *editor = new QFormLayout(m_transcodeEditor);
    editor->setContentsMargins(0, 0, 0, 0);
    m_transcodeDescription = new QLineEdit;
    editor->addRow(i18n("Description:"), m_transcodeDescription);
    m_transcodeExtension = new QLineEdit;
    editor->addRow(i18n("Extension:"), m_transcodeExtension);
    m_transcodeParameters = new QPlainTextEdit;
    m_transcodeParameters->setMaximumHeight(QFontMetrics(font()).lineSpacing() * 5);
    editor->addRow(i18n("Parameters:"), m_transcodeParameters);
    m_transcodeAudioOnly = new QCheckBox(i18n("Audio only"));
    editor->addRow(QString(), m_transcodeAudioOnly);
    layout->addWidget(m_transcodeEditor);

    auto *buttons = new QHBoxLayout;
    auto *add = new QPushButton(i18n("Add Profile…"));
    m_transcodeUpdate = new QPushButton(i18n("Update Profile"));
    auto *remove = new QPushButton(i18n("Delete Profile"));
    buttons->addWidget(add);
    buttons->addWidget(m_transcodeUpdate);
    buttons->addWidget(remove);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    page->addAdvancedCard(i18n("Transcode"))->addContent(content, QString(), i18n("Formats that clips can be converted to."));

    connect(add, &QAbstractButton::clicked, this, &KdenliveSettingsDialog::slotAddTranscode);
    connect(remove, &QAbstractButton::clicked, this, &KdenliveSettingsDialog::slotDeleteTranscode);
    connect(m_transcodeUpdate, &QAbstractButton::clicked, this, &KdenliveSettingsDialog::slotUpdateTranscodingProfile);
    connect(m_transcodeList, &QListWidget::itemChanged, this, &KdenliveSettingsDialog::slotDialogModified);
    connect(m_transcodeList, &QListWidget::currentRowChanged, this, &KdenliveSettingsDialog::slotSetTranscodeProfile);
    connect(m_transcodeDescription, &QLineEdit::textChanged, this, &KdenliveSettingsDialog::slotEnableTranscodeUpdate);
    connect(m_transcodeExtension, &QLineEdit::textChanged, this, &KdenliveSettingsDialog::slotEnableTranscodeUpdate);
    connect(m_transcodeParameters, &QPlainTextEdit::textChanged, this, &KdenliveSettingsDialog::slotEnableTranscodeUpdate);
    connect(m_transcodeAudioOnly, &QCheckBox::checkStateChanged, this, &KdenliveSettingsDialog::slotEnableTranscodeUpdate);
    loadTranscodeProfiles();
}

void KdenliveSettingsDialog::initTimelinePage()
{
    auto *page = new SettingsPage;

    SettingsCard *clips = page->addCard(i18n("Look of the clips"));
    clips->addSwitch(QStringLiteral("videothumbnails"), i18n("Pictures on video clips"));
    QCheckBox *audioThumbs = clips->addSwitch(QStringLiteral("audiothumbnails"), i18n("Sound wave on audio clips"));
    QCheckBox *channels = clips->addSwitch(QStringLiteral("displayallchannels"), i18n("Separate audio channels"), i18n("One sound wave for every channel."));
    SettingsCard::enableWith(audioThumbs, {channels});
    clips->addSwitch(QStringLiteral("showmarkers"), i18n("Display clip markers comments"));
    m_trackHeight = clips->addNumber(QStringLiteral("trackheight"), i18n("Default track height"), i18n("0 chooses it to fit the text size."), 0, 999,
                                     i18nc("@item suffix, pixels", " px"));

    SettingsCard *cutting = page->addCard(i18n("Cutting"));
    m_shortcutSet = cutting->addChoice(QStringLiteral("shortcutset"), i18n("Shortcuts for cutting"), i18n("The keys of the program that you are used to."),
                                       {i18n("Default"), i18n("CapCut"), i18n("DaVinci Resolve")});
    auto *shortcuts = new QLabel;
    shortcuts->setWordWrap(true);
    cutting->addContent(shortcuts);
    const auto showShortcuts = [shortcuts](int set) { shortcuts->setText(ShortcutSets::summary(pCore->window()->actionCollection(), set)); };
    connect(m_shortcutSet, &QComboBox::currentIndexChanged, this, showShortcuts);
    showShortcuts(m_shortcutSet->currentIndex());
    cutting->addChoice(QStringLiteral("subtitle_razor_mode"), i18n("When cutting subtitles"), QString(),
                       {i18n("Duplicate text"), i18n("Split after first line")});

    SettingsCard *scrolling = page->addCard(i18n("Scrolling"));
    m_autoscroll = scrolling->addSwitch(QStringLiteral("autoscroll"), i18n("Follow the playhead while playing"));
    m_centeredPlayhead = scrolling->addSwitch(QStringLiteral("centeredplayhead"), i18n("Keep the playhead in the middle"),
                                              i18n("The timeline moves under it while playing and seeking."));
    scrolling->addSwitch(QStringLiteral("scrollvertically"), i18n("Scroll up and down with the mouse wheel"),
                         i18n("Hold Shift to scroll sideways. If this is off, it is the other way round."));

    SettingsCard *effects = page->addCard(i18n("Open the effects after selecting"));
    effects->addSwitch(QStringLiteral("raisepropsclips"), i18n("Clips"));
    effects->addSwitch(QStringLiteral("raisepropsmixes"), i18n("Mixes"));
    effects->addSwitch(QStringLiteral("raisepropscompositions"), i18n("Compositions"));
    effects->addSwitch(QStringLiteral("raisepropstracks"), i18n("Tracks"));

    m_trackCompositing = page->addAdvancedCard(i18n("Compositing"))
                             ->addChoice(QString(), i18n("Preferred track compositing composition"), i18n("How the pictures of several tracks are put on each other."));
    m_trackCompositing->addItem(i18n("auto"));
    m_trackCompositing->addItems(KdenliveSettings::compositingList());
    m_trackCompositing->setCurrentIndex(qMax(0, m_trackCompositing->findText(KdenliveSettings::preferredcomposite())));
    connect(m_trackCompositing, &QComboBox::currentIndexChanged, this, &KdenliveSettingsDialog::slotDialogModified);

    auto *item = addPage(page, i18n("Timeline"), QStringLiteral("kdenlive-show-video"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageTimeline, item);
}

void KdenliveSettingsDialog::initPlaybackPage(bool gpuAllowed)
{
    auto *page = new SettingsPage;

    SettingsCard *playback = page->addCard(i18n("Playback"));
    playback->addSwitch(QStringLiteral("play_monitor_on_click"), i18n("Play and pause with a click on the picture"),
                        i18n("In the project preview, a click on a stopped picture selects the clip instead."));
    playback->addSwitch(QStringLiteral("pauseonseek"), i18n("Pause playback when seeking"));
    playback->addSwitch(QStringLiteral("rewindOnStop"), i18n("Return playhead to start position on stop"));
    playback->addSwitch(QStringLiteral("jumptostart"), i18n("Play from the start again at the end"),
                        i18n("When playback is started on the last frame of the timeline."));
    playback->addSwitch(QStringLiteral("seekonaddeffect"), i18n("Seek to clip when adding effect"));

    SettingsCard *fullScreen = page->addCard(i18n("Full screen"));
    m_fullscreenMonitor = fullScreen->addChoice(QString(), i18n("Screen"), i18n("Where the picture is shown in full screen."));
    fullScreen->addSwitch(QStringLiteral("mirrorMonitorOnFullscreen"), i18n("Keep the preview in the window"),
                          i18n("With a second screen, the picture is then visible in both places."));

    SettingsCard *sound = page->addAdvancedCard(i18n("Sound output"));
    auto *warning = new KMessageWidget(i18n("Warning: changes to the drivers and devices can make Verna Studio unstable. Change only if you know what you do."));
    warning->setWordWrap(true);
    warning->setCloseButtonVisible(false);
    warning->setMessageType(KMessageWidget::Warning);
    sound->addContent(warning);
    m_audioBackend = sound->addChoice(QStringLiteral("audio_backend"), i18n("Audio backend"), QString());
    m_audioDriver = sound->addChoice(QStringLiteral("audio_driver"), i18n("Audio driver"), QString());
    m_audioDevice = sound->addChoice(QStringLiteral("audio_device"), i18n("Audio device"), i18n("Only for the ALSA driver."));

    SettingsCard *graphics = page->addAdvancedCard(i18n("Graphics card"));
    m_gpuProcessing = graphics->addSwitch(QStringLiteral("gpu_accel"), i18n("GPU processing (Movit library)"),
                                          i18n("Verna Studio has to be restarted. GPU processing needs MLT compiled with Movit and Rtaudio modules"));
    // enable GPU accel only if Movit is found
    SettingsCard::rowOf(m_gpuProcessing)->setEnabled(gpuAllowed);

    SettingsCard *blackmagic = page->addAdvancedCard(i18n("Blackmagic"));
    m_blackmagicPreview = blackmagic->addSwitch(QStringLiteral("external_display"), i18n("Show the picture on a Blackmagic device"));
    m_blackmagicOutput = SettingsCard::createChoice(QStringLiteral("blackmagic_output_device"));
    QToolButton *reload = createToolButton(QStringLiteral("view-refresh"), i18n("Look for devices again"));
    blackmagic->addRow(i18n("Output device"), QString(), {reload, m_blackmagicOutput});
    if (!getBlackMagicOutputDeviceList(m_blackmagicOutput)) {
        // No blackmagic card found
        m_blackmagicPreview->setEnabled(false);
    }
    connect(reload, &QAbstractButton::clicked, this, &KdenliveSettingsDialog::slotReloadBlackMagic);

    initDevices();
    connect(m_fullscreenMonitor, &QComboBox::currentIndexChanged, this, &KdenliveSettingsDialog::slotDialogModified);
    connect(m_audioDriver, &QComboBox::currentIndexChanged, this, &KdenliveSettingsDialog::slotCheckAlsaDriver);
    connect(m_audioBackend, &QComboBox::currentIndexChanged, this, &KdenliveSettingsDialog::slotCheckAudioBackend);

    auto *item = addPage(page, i18n("Preview and Sound"), QStringLiteral("media-playback-start"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PagePlayback, item);
}

void KdenliveSettingsDialog::initCapturePage()
{
    auto *page = new SettingsPage;

    SettingsCard *sound = page->addCard(i18n("Sound"));
    m_recordDevice = sound->addChoice(QString(), i18n("Microphone"), QString());
    initAudioRecDevice();
    m_recordVolume = new QSlider(Qt::Horizontal);
    m_recordVolume->setObjectName(QStringLiteral("kcfg_audiocapturevolume"));
    m_recordVolume->setRange(0, 100);
    m_recordVolume->setMinimumWidth(190);
    sound->addRow(i18n("Capture volume"), QString(), {m_recordVolume});
    sound->addSwitch(QStringLiteral("disablereccountdown"), i18n("Disable countdown before recording"));

    SettingsCard *quality = page->addCard(i18n("Quality of the sound"));
    m_recordChannels = quality->addChoice(QString(), i18n("Channels"), QString());
    m_recordSampleRate = quality->addChoice(QString(), i18n("Sample rate"), QString());
    m_recordSampleFormat = quality->addChoice(QString(), i18n("Sample format"), QString());
    m_recordDefaults = new QPushButton(i18n("Use Device Default Settings"));
    quality->addRow(QString(), QString(), {m_recordDefaults});
    // Fill channels and sample rate with supported values
    updateRecordProperties();
    connect(m_recordDefaults, &QPushButton::clicked, this, &KdenliveSettingsDialog::useRecordDefault);
    // Ensure changes to channels / sample rate trigger a changed signal
    for (QComboBox *list : {m_recordChannels, m_recordSampleRate, m_recordSampleFormat}) {
        connect(list, &QComboBox::currentIndexChanged, this, [this]() { updateButtons(); });
    }

    SettingsCard *folders = page->addCard(i18n("Saving"));
    QComboBox *place = folders->addChoice(QStringLiteral("capturetoprojectfolder"), i18n("Where to save recordings"),
                                          i18n("The videos folder is %1", moviesFolder()),
                                          {i18n("Videos folder"), i18n("Project folder"), i18n("Another folder"), i18n("Subfolder of the project folder")});
    KUrlRequester *folder = addPath(folders, QStringLiteral("capturefolder"), i18n("Folder"), QString(), true);
    auto *subfolder = new QLineEdit;
    subfolder->setObjectName(QStringLiteral("kcfg_captureprojectsubfolder"));
    subfolder->setMinimumWidth(PathWidth);
    folders->addRow(i18n("Name of the subfolder"), QString(), {subfolder});
    const auto showFolder = [folder, subfolder](int index) {
        SettingsCard::rowOf(folder)->setVisible(index == KdenliveDoc::SaveToCustomFolder);
        SettingsCard::rowOf(subfolder)->setVisible(index == KdenliveDoc::SaveToProjectSubFolder);
    };
    connect(place, &QComboBox::currentIndexChanged, this, showFolder);
    showFolder(place->currentIndex());

    SettingsCard *blackmagic = page->addAdvancedCard(i18n("Blackmagic"));
    m_blackmagicInput = blackmagic->addChoice(QStringLiteral("decklink_capturedevice"), i18n("Detected devices"), QString());
    getBlackMagicDeviceList(m_blackmagicInput);
    auto *fileName = new QLineEdit;
    fileName->setObjectName(QStringLiteral("kcfg_decklink_filename"));
    fileName->setMinimumWidth(PathWidth);
    blackmagic->addRow(i18n("Capture file name"), QString(), {fileName});
    m_decklinkProfiles = new EncodingProfilesChooser(this, EncodingProfilesManager::DecklinkCapture, false, QStringLiteral("decklink_profile"));
    blackmagic->addContent(m_decklinkProfiles, i18n("Encoding profile"));

    auto *item = addPage(page, i18n("Recording"), QStringLiteral("media-record"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageCapture, item);
}

void KdenliveSettingsDialog::initFilesPage()
{
    auto *page = new SettingsPage;

    SettingsCard *folders = page->addCard(i18n("Folders"));
    QComboBox *place = folders->addChoice(QStringLiteral("videotodefaultfolder"), i18n("Where to save finished films, titles and scripts"),
                                          i18n("The videos folder is %1", moviesFolder()), {i18n("Videos folder"), i18n("Project folder"), i18n("Another folder")});
    KUrlRequester *folder = addPath(folders, QStringLiteral("videofolder"), i18n("Folder"), QString(), true);
    folder->setPlaceholderText(moviesFolder());
    const auto showFolder = [folder](int index) { SettingsCard::rowOf(folder)->setVisible(index == KdenliveDoc::SaveToCustomFolder); };
    connect(place, &QComboBox::currentIndexChanged, this, showFolder);
    showFolder(place->currentIndex());

    const QString libraryFolder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/library");
    m_libraryInDefaultFolder = folders->addSwitch(QStringLiteral("librarytodefaultfolder"), i18n("Keep the library in the default folder"), libraryFolder);
    m_libraryFolder = addPath(folders, QStringLiteral("libraryfolder"), i18n("Library folder"), QString(), true);
    m_libraryFolder->setPlaceholderText(libraryFolder);
    connect(m_libraryInDefaultFolder, &QCheckBox::toggled, SettingsCard::rowOf(m_libraryFolder), &QWidget::setHidden);

    SettingsCard *speed = page->addCard(i18n("Performance"));
    m_backgroundTasks = speed->addNumber(QStringLiteral("proxythreads"), i18n("Tasks at the same time"),
                                         i18n("For proxy clips and conversions. More tasks are finished sooner, but slow down editing."), 1,
                                         qMax(1, QThread::idealThreadCount() - 1));
    speed->addSwitch(QStringLiteral("nice_tasks"), i18n("Use lower CPU priority for proxy and transcode tasks"), i18n("Editing stays smooth while they run."));

    SettingsCard *cache = page->addCard(i18n("Cached Data"));
    QSpinBox *cacheSize = cache->addNumber(QStringLiteral("maxcachesize"), i18n("Warn if cached data exceeds"),
                                           i18n("Verna Studio will check this limit every 2 weeks. Set to zero to disable checking."), 0, 10000000,
                                           i18nc("@item suffix, mebibytes", " MiB"));
    cacheSize->setSpecialValueText(i18n("Disabled"));

    SettingsCard *programs = page->addCard(i18n("Other programs"));
    m_imageEditor = addProgram(programs, QStringLiteral("defaultimageapp"), i18n("Image editing"), i18n("Enter path to the image editing application"));
    m_audioEditor = addProgram(programs, QStringLiteral("defaultaudioapp"), i18n("Audio editing"), i18n("Enter path to the audio editing application"));
    m_videoEditor = addProgram(programs, QStringLiteral("defaultvideoapp"), i18n("Video editing"), i18n("Enter path to the video editing application"));
    m_animationEditor = addProgram(programs, QStringLiteral("glaxnimatePath"), i18n("Animation editing"), i18n("Enter path to the Glaxnimate application"));

    SettingsCard *resources = page->addAdvancedCard(i18n("System Resources"));
    QSpinBox *memory = resources->addNumber(QStringLiteral("lowMemoryThreshold"), i18n("Warn when free memory during rendering is below"), QString(), 0, 1000000,
                                            i18nc("@item suffix, megabytes", " MB"));
    memory->setSingleStep(100);
    memory->setSpecialValueText(i18n("Automatic"));
    // Warn about too low values when the low memory threshold is not automatic
    auto *memoryWarning = new KMessageWidget(i18n("Setting the value too low can lead to renders being aborted without warning."));
    memoryWarning->setWordWrap(true);
    memoryWarning->setCloseButtonVisible(false);
    memoryWarning->setMessageType(KMessageWidget::Warning);
    QWidget *memoryWarningRow = resources->addContent(memoryWarning);
    memoryWarningRow->hide();
    connect(memory, &QSpinBox::valueChanged, memoryWarningRow, [memoryWarningRow](int value) { memoryWarningRow->setVisible(value > 0); });
    QSpinBox *descriptors =
        resources->addNumber(QStringLiteral("checkdescriptors"), i18n("Warn when only this many files can still be opened"),
                             i18n("The computer limits the number of open files. If it is reached, Verna Studio might crash. Zero turns the warning off."), -1, 1000);
    descriptors->setSpecialValueText(i18n("Automatic"));

    SettingsCard *tools = page->addAdvancedCard(i18n("Technical paths"));
    addPath(tools, QStringLiteral("currenttmpfolder"), i18n("Temporary files"), QString(), true);
    m_ffmpegPath = addPath(tools, QStringLiteral("ffmpegpath"), i18n("FFmpeg"), QString(), false);
    m_ffplayPath = addPath(tools, QStringLiteral("ffplaypath"), i18n("FFplay"), QString(), false);
    m_ffprobePath = addPath(tools, QStringLiteral("ffprobepath"), i18n("FFprobe"), QString(), false);
    addPath(tools, QStringLiteral("mltpath"), i18n("MLT profiles folder"), QString(), true);
    addPath(tools, QStringLiteral("meltpath"), i18n("Melt path"), QString(), false);

    auto *item = addPage(page, i18n("Files and Performance"), QStringLiteral("folder"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageFiles, item);
}

void KdenliveSettingsDialog::initPluginsPage()
{
    auto *page = new SettingsPage;
    m_pluginsPage = new PluginsSettings(this);
    connect(m_pluginsPage, &PluginsSettings::openBrowserUrl, this, &KdenliveSettingsDialog::openBrowserUrl);
    page->addCard()->addContent(m_pluginsPage);
    KPageWidgetItem *item = addPage(page, i18n("AI Add-ons"), QStringLiteral("plugins"));
    item->setIcon(QIcon());
    m_pages.insert(Kdenlive::PageSpeech, item);
    m_pages.insert(Kdenlive::PageMask, item);
}

KUrlRequester *KdenliveSettingsDialog::addPath(SettingsCard *card, const QString &setting, const QString &title, const QString &description, bool folder)
{
    auto *path = new KUrlRequester;
    if (folder) {
        path->setMode(KFile::Directory);
    }
    if (!setting.isEmpty()) {
        path->lineEdit()->setObjectName(QStringLiteral("kcfg_") + setting);
    }
    path->setMinimumWidth(PathWidth);
    card->addRow(title, description, {path});
    return path;
}

QLineEdit *KdenliveSettingsDialog::addProgram(SettingsCard *card, const QString &setting, const QString &title, const QString &question)
{
    auto *path = new QLineEdit;
    path->setObjectName(QStringLiteral("kcfg_") + setting);
    path->setClearButtonEnabled(true);
    path->setMinimumWidth(PathWidth - 80);
    auto *change = new QPushButton(i18n("Change…"));
    card->addRow(title, QString(), {path, change});
    connect(change, &QAbstractButton::clicked, this, [this, path, question]() {
        const QUrl url = KUrlRequesterDialog::getUrl(QUrl::fromLocalFile(path->text()), this, question);
        if (!url.isEmpty()) {
            path->setText(url.toLocalFile());
        }
    });
    return path;
}

void KdenliveSettingsDialog::showSupportedTypes()
{
    QStringList types = FileFilter::getExtensions();
    std::sort(types.begin(), types.end());
    m_supportedTypes->setPlainText(types.join(QLatin1Char(' ')));
}

void KdenliveSettingsDialog::initAudioRecDevice()
{
    const QStringList audioDevices = pCore->getAudioCaptureDevices();

    // show a hint to the user to know what to check for in case the device list are empty (common issue)
    m_recordDevice->setToolTip(audioDevices.isEmpty() ? i18n("Make sure you have audio plugins installed on your system") : QString());

    m_recordDevice->addItems(audioDevices);
    const QString selectedDevice = KdenliveSettings::defaultaudiocapture();
    const int selectedIndex = m_recordDevice->findText(selectedDevice);
    if (!selectedDevice.isEmpty() && selectedIndex > -1) {
        m_recordDevice->setCurrentIndex(selectedIndex);
    }
    connect(m_recordDevice, &QComboBox::currentIndexChanged, this, [this]() {
        updateRecordProperties();
        updateButtons();
    });
}

void KdenliveSettingsDialog::useRecordDefault()
{
    const QString device = m_recordDevice->currentText();
    QAudioDevice deviceInfo = QMediaDevices::defaultAudioInput();
    const auto deviceInfos = QMediaDevices::audioInputs();
    for (const QAudioDevice &devInfo : deviceInfos) {
        qCDebug(KDENLIVE_LOG) << "Found device : " << devInfo.description();
        if (devInfo.description() == device) {
            deviceInfo = devInfo;
            qCDebug(KDENLIVE_LOG) << "Monitoring using device : " << devInfo.description();
            break;
        }
    }
    if (deviceInfo.isNull()) {
        return;
    }
    QAudioFormat defaultFormat = deviceInfo.preferredFormat();
    int ix = m_recordChannels->findData(defaultFormat.channelCount());
    if (ix > -1) {
        m_recordChannels->setCurrentIndex(ix);
    }
    ix = m_recordSampleRate->findData(defaultFormat.sampleRate());
    if (ix > -1) {
        m_recordSampleRate->setCurrentIndex(ix);
    }
    ix = m_recordSampleFormat->findData(defaultFormat.sampleFormat());
    if (ix > -1) {
        m_recordSampleFormat->setCurrentIndex(ix);
    }
}

void KdenliveSettingsDialog::updateRecordProperties()
{
    // Find active device
    const QString device = m_recordDevice->currentText();
    QAudioDevice deviceInfo = QMediaDevices::defaultAudioInput();
    const auto deviceInfos = QMediaDevices::audioInputs();
    for (const QAudioDevice &devInfo : deviceInfos) {
        qCDebug(KDENLIVE_LOG) << "Found device : " << devInfo.description();
        if (devInfo.description() == device) {
            deviceInfo = devInfo;
            qCDebug(KDENLIVE_LOG) << "Monitoring using device : " << devInfo.description();
            break;
        }
    }
    const bool found = !deviceInfo.isNull();
    m_recordChannels->setEnabled(found);
    m_recordSampleRate->setEnabled(found);
    m_recordSampleFormat->setEnabled(found);
    m_recordDefaults->setEnabled(found);

    // Supported audio channels
    m_recordChannels->clear();
    int min = deviceInfo.minimumChannelCount();
    // Max channel count seems to frequently go up to 32, which is probably incorrect, limit to 6
    int max = qMin(6, deviceInfo.maximumChannelCount());
    if (min < 2) {
        m_recordChannels->addItem(i18n("Mono (1 channel)"), 1);
    }
    if (max > 1) {
        m_recordChannels->addItem(i18n("Stereo (2 channels)"), 2);
    }
    for (int i = 3; i <= max; i++) {
        m_recordChannels->addItem(i18n("%1 channels", i), i);
    }
    int channelsIndex = m_recordChannels->findData(KdenliveSettings::audiocapturechannels());
    m_recordChannels->setCurrentIndex(qMax(channelsIndex, 0));

    // Default audio capture sample rate
    m_recordSampleRate->clear();
    min = deviceInfo.minimumSampleRate();
    max = deviceInfo.maximumSampleRate();

    if (max < 44100) {
        m_recordSampleRate->addItem(i18n("%1 Hz", max), max);
    } else {
        if (min <= 44100) {
            m_recordSampleRate->addItem(i18n("44100 Hz"), 44100);
        }
        if (max >= 48000) {
            m_recordSampleRate->addItem(i18n("48000 Hz"), 48000);
        }
        if (max >= 96000) {
            m_recordSampleRate->addItem(i18n("96000 Hz"), 96000);
        }
    }

    int sampleRateIndex = m_recordSampleRate->findData(KdenliveSettings::audiocapturesamplerate());
    m_recordSampleRate->setCurrentIndex(qMax(sampleRateIndex, 0));

    // Default audio capture sample formats
    m_recordSampleFormat->clear();
    QList<QAudioFormat::SampleFormat> sampleFormats = deviceInfo.supportedSampleFormats();
    for (auto &fm : sampleFormats) {
        switch (fm) {
        case QAudioFormat::UInt8:
            m_recordSampleFormat->addItem(i18n("Unsigned 8 bit"), QAudioFormat::UInt8);
            break;
        case QAudioFormat::Int16:
            m_recordSampleFormat->addItem(i18n("Signed 16 bit"), QAudioFormat::Int16);
            break;
        case QAudioFormat::Int32:
            m_recordSampleFormat->addItem(i18n("Signed 32 bit"), QAudioFormat::Int32);
            break;
        case QAudioFormat::Float:
            m_recordSampleFormat->addItem(i18n("Float"), QAudioFormat::Float);
            break;
        default:
            break;
        }
    }
    int sampleFormatIndex = m_recordSampleFormat->findData(KdenliveSettings::audiocapturesampleformat());
    m_recordSampleFormat->setCurrentIndex(qMax(sampleFormatIndex, 0));
}

// static
bool KdenliveSettingsDialog::getBlackMagicDeviceList(QComboBox *devicelist, bool force)
{
    if (!force && !KdenliveSettings::decklink_device_found()) {
        return false;
    }
    Mlt::Profile profile;
    Mlt::Producer bm(profile, "decklink");
    int found_devices = 0;
    if (bm.is_valid()) {
        bm.set("list_devices", 1);
        found_devices = bm.get_int("devices");
    } else {
        KdenliveSettings::setDecklink_device_found(false);
    }
    if (found_devices <= 0) {
        devicelist->setEnabled(false);
        return false;
    }
    KdenliveSettings::setDecklink_device_found(true);
    for (int i = 0; i < found_devices; ++i) {
        char *tmp = qstrdup(QStringLiteral("device.%1").arg(i).toUtf8().constData());
        devicelist->addItem(bm.get(tmp));
        delete[] tmp;
    }
    return true;
}

bool KdenliveSettingsDialog::getBlackMagicOutputDeviceList(QComboBox *devicelist, bool force)
{
    if (!force && !KdenliveSettings::decklink_device_found()) {
        return false;
    }
    Mlt::Profile profile;
    Mlt::Consumer bm(profile, "decklink");
    int found_devices = 0;
    if (bm.is_valid()) {
        bm.set("list_devices", 1);
        found_devices = bm.get_int("devices");
    } else {
        KdenliveSettings::setDecklink_device_found(false);
    }
    if (found_devices <= 0) {
        devicelist->setEnabled(false);
        return false;
    }
    KdenliveSettings::setDecklink_device_found(true);
    for (int i = 0; i < found_devices; ++i) {
        char *tmp = qstrdup(QStringLiteral("device.%1").arg(i).toUtf8().constData());
        devicelist->addItem(bm.get(tmp));
        delete[] tmp;
    }
    devicelist->addItem(QStringLiteral("test"));
    return true;
}

void KdenliveSettingsDialog::slotReloadBlackMagic()
{
    m_blackmagicInput->clear();
    m_blackmagicOutput->clear();
    m_blackmagicInput->setEnabled(getBlackMagicDeviceList(m_blackmagicInput, true));
    const bool found = getBlackMagicOutputDeviceList(m_blackmagicOutput, true);
    m_blackmagicOutput->setEnabled(found);
    m_blackmagicPreview->setEnabled(found);
}

void KdenliveSettingsDialog::initDevices()
{
    // Fill audio drivers
    m_audioDriver->addItem(i18n("Automatic"), QString());
#if defined(Q_OS_WIN)
    // TODO: i18n
    m_audioDriver->addItem("DirectSound", "directsound");
    m_audioDriver->addItem("WinMM", "winmm");
    m_audioDriver->addItem("Wasapi", "wasapi");
#elif !defined(Q_WS_MAC)
    m_audioDriver->addItem(i18n("ALSA"), "alsa");
    m_audioDriver->addItem(i18n("PulseAudio"), "pulseaudio");
    m_audioDriver->addItem(i18n("PipeWire"), "pipewire");
    m_audioDriver->addItem(i18n("OSS"), "dsp");
    // m_audioDriver->addItem(i18n("OSS with DMA access"), "dma");
    m_audioDriver->addItem(i18n("Esound Daemon"), "esd");
    m_audioDriver->addItem(i18n("ARTS Daemon"), "artsc");
#endif

    if (!KdenliveSettings::audiodrivername().isEmpty())
        for (int i = 1; i < m_audioDriver->count(); ++i) {
            if (m_audioDriver->itemData(i).toString() == KdenliveSettings::audiodrivername()) {
                m_audioDriver->setCurrentIndex(i);
                KdenliveSettings::setAudio_driver(uint(i));
            }
        }

    // Fill the list of audio playback / recording devices
    m_audioDevice->addItem(i18n("Default"), QString());
    if (!QStandardPaths::findExecutable(QStringLiteral("aplay")).isEmpty()) {
        m_readProcess.setOutputChannelMode(KProcess::OnlyStdoutChannel);
        m_readProcess.setProgram(QStringLiteral("aplay"), QStringList() << QStringLiteral("-l"));
        connect(&m_readProcess, &KProcess::readyReadStandardOutput, this, &KdenliveSettingsDialog::slotReadAudioDevices);
        m_readProcess.execute(5000);
    } else {
        // If aplay is not installed on the system, parse the /proc/asound/pcm file
        QFile file(QStringLiteral("/proc/asound/pcm"));
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream stream(&file);
            QString line = stream.readLine();
            QString deviceId;
            while (!line.isNull()) {
                if (line.contains(QStringLiteral("playback"))) {
                    deviceId = line.section(QLatin1Char(':'), 0, 0);
                    m_audioDevice->addItem(line.section(QLatin1Char(':'), 1, 1), QStringLiteral("plughw:%1,%2")
                                                                                     .arg(deviceId.section(QLatin1Char('-'), 0, 0).toInt())
                                                                                     .arg(deviceId.section(QLatin1Char('-'), 1, 1).toInt()));
                }
                line = stream.readLine();
            }
            file.close();
        } else {
            qCDebug(KDENLIVE_LOG) << " / / / /CANNOT READ PCM";
        }
    }

    if (!KdenliveSettings::audiodevicename().isEmpty()) {
        // Select correct alsa device
        int ix = m_audioDevice->findData(KdenliveSettings::audiodevicename());
        m_audioDevice->setCurrentIndex(ix);
        KdenliveSettings::setAudio_device(ix);
    }

    m_audioBackend->addItem(i18n("SDL"), KdenliveSettings::sdlAudioBackend());
    if (KdenliveSettings::consumerslist().isEmpty()) {
        Mlt::Properties *consumers = pCore->getMltRepository()->consumers();
        QStringList consumersItemList;
        consumersItemList.reserve(consumers->count());
        for (int i = 0; i < consumers->count(); ++i) {
            consumersItemList << consumers->get_name(i);
        }
        delete consumers;
        KdenliveSettings::setConsumerslist(consumersItemList);
    }
    if (KdenliveSettings::consumerslist().contains("rtaudio")) {
        m_audioBackend->addItem(i18n("RtAudio"), "rtaudio");
    }

    if (!KdenliveSettings::audiobackend().isEmpty()) {
        int ix = m_audioBackend->findData(KdenliveSettings::audiobackend());
        m_audioBackend->setCurrentIndex(ix);
        KdenliveSettings::setAudio_backend(ix);
    }
    slotCheckAudioBackend();

    // Fill monitors data
    fillMonitorData();
    connect(qApp, &QApplication::screenAdded, this, &KdenliveSettingsDialog::fillMonitorData);
    connect(qApp, &QApplication::screenRemoved, this, &KdenliveSettingsDialog::fillMonitorData);
}

void KdenliveSettingsDialog::fillMonitorData()
{
    QSignalBlocker bk(m_fullscreenMonitor);
    m_fullscreenMonitor->clear();
    m_fullscreenMonitor->addItem(i18n("auto"));
    int ix = 0;
    const QList<QScreen *> screens = qApp->screens();
    for (const QScreen *screen : screens) {
        QString screenName = screen->name().isEmpty() ? i18n("Monitor %1", ix + 1) : QStringLiteral("%1: %2").arg(ix + 1).arg(screen->name());
        if (!screen->model().isEmpty()) {
            screenName.append(QStringLiteral(" - %1").arg(screen->model()));
        }
        if (!screen->manufacturer().isEmpty()) {
            screenName.append(QStringLiteral(" (%1)").arg(screen->manufacturer()));
        }
        m_fullscreenMonitor->addItem(screenName, QStringLiteral("%1:%2").arg(QString::number(ix), screen->serialNumber()));
        ix++;
    }
    if (!KdenliveSettings::fullscreen_monitor().isEmpty()) {
        const int current = m_fullscreenMonitor->findData(KdenliveSettings::fullscreen_monitor());
        if (current > -1) {
            m_fullscreenMonitor->setCurrentIndex(current);
        } else {
            // Monitor not found, reset
            m_fullscreenMonitor->setCurrentIndex(0);
            KdenliveSettings::setFullscreen_monitor(QString());
        }
    }
}

void KdenliveSettingsDialog::slotReadAudioDevices()
{
    QString result = QString(m_readProcess.readAllStandardOutput());
    const QStringList lines = result.split(QLatin1Char('\n'));
    for (const QString &devicestr : lines) {
        if (!devicestr.startsWith(QLatin1Char(' ')) && devicestr.count(QLatin1Char(':')) > 1) {
            QString card = devicestr.section(QLatin1Char(':'), 0, 0).section(QLatin1Char(' '), -1);
            QString device = devicestr.section(QLatin1Char(':'), 1, 1).section(QLatin1Char(' '), -1);
            m_audioDevice->addItem(devicestr.section(QLatin1Char(':'), -1).simplified(), QStringLiteral("plughw:%1,%2").arg(card, device));
        }
    }
}

void KdenliveSettingsDialog::slotCheckAlsaDriver()
{
    const bool isSdl = m_audioBackend->currentData().toString().startsWith(QLatin1String("sdl"));
    m_audioDevice->setEnabled(isSdl && m_audioDriver->currentData().toString() == QLatin1String("alsa"));
}

void KdenliveSettingsDialog::slotCheckAudioBackend()
{
    m_audioDriver->setEnabled(m_audioBackend->currentData().toString().startsWith(QLatin1String("sdl")));
    slotCheckAlsaDriver();
}

void KdenliveSettingsDialog::slotUpdateBreezeDrag(bool dragOnTitleBar)
{
    auto cfg = KSharedConfig::openConfig(QStringLiteral("breezerc"), KConfig::SimpleConfig, QStandardPaths::GenericConfigLocation);
    KConfigGroup group(cfg, "Style");
    if (!dragOnTitleBar) {
        // Revert to default behavior
        group.deleteEntry(QStringLiteral("WindowDragMode"));
    } else {
        // Drag through title bar only
        group.writeEntry(QStringLiteral("WindowDragMode"), QStringLiteral("WD_NONE"));
    }
    cfg->sync();
    // Ensure Breeze style directly updates its configuration
    QEvent event(QEvent::ApplicationPaletteChange);
    qApp->sendEvent(qApp, &event);
}

void KdenliveSettingsDialog::openBrowserUrl(const QString &url)
{
    qCDebug(KDENLIVE_LOG) << "LINK CLICKED: " << url;
    auto *job = new KIO::OpenUrlJob(QUrl(url));
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, this));
    // methods like setRunExecutables, setSuggestedFilename, setEnableExternalBrowser, setFollowRedirections
    // exist in both classes
    job->start();
}

void KdenliveSettingsDialog::configureExternalProxies()
{
    // We want to edit the profiles
    CustomCamcorderDialog cd;
    if (cd.exec() == QDialog::Accepted) {
        // reload profiles
        loadExternalProxyProfiles();
    }
}

void KdenliveSettingsDialog::loadExternalProxyProfiles()
{
    // load proxy profiles
    KConfigGroup group(KSharedConfig::openConfig(QStringLiteral("externalproxies.rc"), KConfig::CascadeConfig, QStandardPaths::AppDataLocation), "proxy");
    QMap<QString, QString> values = group.entryMap();
    QMapIterator<QString, QString> k(values);
    QString currentItem = KdenliveSettings::externalProxyProfile();
    m_cameraProxyProfile->blockSignals(true);
    m_cameraProxyProfile->clear();
    while (k.hasNext()) {
        k.next();
        if (!k.key().isEmpty()) {
            if (k.value().contains(QLatin1Char(';'))) {
                m_cameraProxyProfile->addItem(k.key(), k.value());
            }
        }
    }
    if (!currentItem.isEmpty()) {
        m_cameraProxyProfile->setCurrentIndex(m_cameraProxyProfile->findData(currentItem));
    }
    m_cameraProxyProfile->blockSignals(false);
}

void KdenliveSettingsDialog::checkProfile()
{
    m_pw->loadProfile(KdenliveSettings::default_profile().isEmpty() ? pCore->getCurrentProfile()->path() : KdenliveSettings::default_profile());
}

void KdenliveSettingsDialog::showPage(Kdenlive::ConfigPage page, int option)
{
    setCurrentPage(m_pages.value(page, m_pages.value(Kdenlive::PageGeneral)));
    if (page == Kdenlive::PageSpeech) {
        if (option == 0) {
            m_pluginsPage->checkSpeechDependencies();
        }
        m_pluginsPage->setActiveTab(option);
    } else if (page == Kdenlive::PageMask) {
        m_pluginsPage->setActiveTab(1);
    }
}

void KdenliveSettingsDialog::accept()
{
    if (m_pw->selectedProfile().isEmpty()) {
        KMessageBox::error(this, i18n("Please select a video profile"));
        return;
    }
    pCore->window()->m_lastConfigPage = m_pages.key(currentPage(), Kdenlive::NoPage);
    KConfigDialog::accept();
}

void KdenliveSettingsDialog::updateExternalApps()
{
    m_imageEditor->setText(KdenliveSettings::defaultimageapp());
    m_audioEditor->setText(KdenliveSettings::defaultaudioapp());
    m_videoEditor->setText(KdenliveSettings::defaultvideoapp());
    m_animationEditor->setText(KdenliveSettings::glaxnimatePath());
}

void KdenliveSettingsDialog::updateWidgets()
{
    // Revert widgets to last saved state (for example when user pressed "Cancel")
#ifdef USE_JOGSHUTTLE
    const int device = m_shuttleDevices->findData(KdenliveSettings::shuttledevice());
    if (device > -1) {
        m_shuttleDevices->setCurrentIndex(device);
    }
    loadShuttleActions();
#endif
}

void KdenliveSettingsDialog::updateSettings()
{
    // Save changes to settings (for example when user pressed "Apply" or "Ok").
    // Settings of a control named "kcfg_..." are saved by KConfigDialog, they are only here if something has to be done after a change.
    if (m_pw->selectedProfile().isEmpty()) {
        KMessageBox::error(this, i18n("Please select a video profile"));
        return;
    }
    KdenliveSettings::setDefault_profile(m_pw->selectedProfile());

    if (m_ffmpegPath->text().isEmpty()) {
        QString infos;
        QString warnings;
        QString errors;
        Wizard::slotCheckPrograms(infos, warnings, errors);
        m_ffmpegPath->setText(KdenliveSettings::ffmpegpath());
        m_ffplayPath->setText(KdenliveSettings::ffplaypath());
        m_ffprobePath->setText(KdenliveSettings::ffprobepath());
    }

    if (m_trackHeight->value() != KdenliveSettings::trackheight() || m_trackHeight->value() == 0) {
        const QFont ft = QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont);
        // Default unit for timeline.qml objects size
        const int baseUnit = qMax(28, qRound(QFontInfo(ft).pixelSize() * 1.8));
        m_trackHeight->setValue(m_trackHeight->value() == 0 ? 3 * baseUnit : qMax(baseUnit, m_trackHeight->value()));
    }

    bool resetConsumer = false;
    bool fullReset = false;

    // Guide categories
    const QStringList updatedGuides = m_guidesCategories->updatedGuides();
    if (KdenliveSettings::guidesCategories() != updatedGuides) {
        KdenliveSettings::setGuidesCategories(updatedGuides);
    }
    // Persist Project Bin tag defaults independently of marker categories.
    const QStringList updatedProjectBinTags = m_projectBinTagsCategories->updatedGuides();
    if (KdenliveSettings::projectBinTags() != updatedProjectBinTags) {
        KdenliveSettings::setProjectBinTags(updatedProjectBinTags);
    }
    m_tlPreviewProfiles->hideMessage();

    // Project folder
    if (m_projectStorage->currentData().toInt() == StoreInCustomFolder) {
        const QString folder = m_projectFolder->url().toLocalFile();
        if (folder.isEmpty()) {
            // Nothing was chosen
            m_projectStorage->setCurrentIndex(m_projectStorage->findData(StoreInDefaultLocation));
        } else {
            KdenliveSettings::setDefaultprojectfolder(folder);
        }
    }
    KdenliveSettings::setDefaultprojectstoragetype(m_projectStorage->currentData().toInt());

    if (m_builtInEffects->isChecked() != KdenliveSettings::enableBuiltInEffects()) {
        KdenliveSettings::setEnableBuiltInEffects(m_builtInEffects->isChecked());
        pCore->window()->reloadAssetPanel();
    }

    KdenliveSettings::setFullscreen_monitor(m_fullscreenMonitor->currentData().toString());

    // Library default folder
    bool updateLibrary = false;
    if (m_libraryInDefaultFolder->isChecked() != KdenliveSettings::librarytodefaultfolder()) {
        KdenliveSettings::setLibrarytodefaultfolder(m_libraryInDefaultFolder->isChecked());
        updateLibrary = true;
    }
    if (m_libraryFolder->url().toLocalFile() != KdenliveSettings::libraryfolder()) {
        KdenliveSettings::setLibraryfolder(m_libraryFolder->url().toLocalFile());
        updateLibrary = updateLibrary || !KdenliveSettings::librarytodefaultfolder();
    }
    if (updateLibrary) {
        Q_EMIT updateLibraryFolder();
    }

    // Check audio capture changes
    if (KdenliveSettings::defaultaudiocapture() != m_recordDevice->currentText() || KdenliveSettings::audiocapturevolume() != m_recordVolume->value() ||
        KdenliveSettings::audiocapturechannels() != m_recordChannels->currentData().toInt() ||
        KdenliveSettings::audiocapturesamplerate() != m_recordSampleRate->currentData().toInt() ||
        KdenliveSettings::audiocapturesampleformat() != m_recordSampleFormat->currentData().toInt()) {
        KdenliveSettings::setDefaultaudiocapture(m_recordDevice->currentText());
        KdenliveSettings::setAudiocapturevolume(m_recordVolume->value());
        KdenliveSettings::setAudiocapturechannels(m_recordChannels->currentData().toInt());
        KdenliveSettings::setAudiocapturesamplerate(m_recordSampleRate->currentData().toInt());
        KdenliveSettings::setAudiocapturesampleformat(m_recordSampleFormat->currentData().toInt());
        pCore->resetAudioMonitoring();
    }

    // Encoding profiles
    KdenliveSettings::setDecklink_parameters(m_decklinkProfiles->currentParams());
    KdenliveSettings::setDecklink_extension(m_decklinkProfiles->currentExtension());
    KdenliveSettings::setProxyparams(m_proxyProfiles->currentParams());
    KdenliveSettings::setProxyextension(m_proxyProfiles->currentExtension());
    KdenliveSettings::setProxyalphaparams(m_alphaProxyProfiles->currentParams());
    KdenliveSettings::setProxyalphaextension(m_alphaProxyProfiles->currentExtension());
    KdenliveSettings::setPreviewparams(m_tlPreviewProfiles->currentParams());
    KdenliveSettings::setPreviewextension(m_tlPreviewProfiles->currentExtension());
    const QString cameraProfile = m_cameraProxyProfile->currentData().toString();
    if (!cameraProfile.isEmpty()) {
        KdenliveSettings::setExternalProxyProfile(cameraProfile);
    }
    const QStringList proxyParams = m_proxyParameters->toPlainText().split(QLatin1Char(','));
    if (proxyParams != KdenliveSettings::safeFFmpegParams()) {
        KdenliveSettings::setSafeFFmpegParams(proxyParams);
    }

    // Breeze drag
    if (m_dragFromTitlebarOnly && m_dragFromTitlebarOnly->isChecked() != m_breezeDragFromTitlebarOnly) {
        m_breezeDragFromTitlebarOnly = m_dragFromTitlebarOnly->isChecked();
        slotUpdateBreezeDrag(m_breezeDragFromTitlebarOnly);
    }

    // Autosave
    if (m_autosaveTime->value() != KdenliveSettings::autosave_time()) {
        KdenliveSettings::setAutosave_time(m_autosaveTime->value());
        pCore->projectManager()->updateAutoSaveTimer();
    }

    if (m_blackmagicPreview->isChecked() != KdenliveSettings::external_display()) {
        KdenliveSettings::setExternal_display(m_blackmagicPreview->isChecked());
        resetConsumer = true;
        fullReset = true;
    } else if (KdenliveSettings::external_display() && KdenliveSettings::blackmagic_output_device() != m_blackmagicOutput->currentIndex()) {
        resetConsumer = true;
        fullReset = true;
    }

    QString value = m_audioDriver->currentData().toString();
    if (value != KdenliveSettings::audiodrivername()) {
        KdenliveSettings::setAudiodrivername(value);
        resetConsumer = true;
    }

    // Audio device setting is only valid for alsa driver
    value = value == QLatin1String("alsa") ? m_audioDevice->currentData().toString() : QString();
    if (value != KdenliveSettings::audiodevicename()) {
        KdenliveSettings::setAudiodevicename(value);
        resetConsumer = true;
    }

    value = m_audioBackend->currentData().toString();
    if (value != KdenliveSettings::audiobackend()) {
        KdenliveSettings::setAudiobackend(value);
        resetConsumer = true;
        fullReset = true;
    }

    // Colors of the clips
    if (auto *tc = pCore->window()->getCurrentTimeline()->controller()) {
        bool colorsChanged = false;
        for (const ClipColor &color : std::as_const(m_clipColors)) {
            const bool isDefault = color.button->color() == tc->getDefaultClipColor(color.type);
            const QColor toStore = isDefault ? QColor(0, 0, 0, 0) : color.button->color();
            if (toStore != color.stored()) {
                color.store(toStore);
                colorsChanged = true;
            }
        }
        if (colorsChanged) {
            Q_EMIT tc->colorsChanged();
        }
    }

    if (m_tabPosition->currentIndex() != KdenliveSettings::tabposition()) {
        KdenliveSettings::setTabposition(m_tabPosition->currentIndex());
        // Reload layout to make it happen
        KDDockWidgets::LayoutSaver dockLayout(KDDockWidgets::RestoreOption_AbsoluteFloatingDockWindows);
        const QByteArray layoutData = dockLayout.serializeLayout();
        KDDockWidgets::Config::self().setTabsAtBottom(KdenliveSettings::tabposition() == 1);
        dockLayout.restoreLayout(layoutData);
    }

    if (m_transcodeUpdate->isEnabled()) {
        // The current transcoding profile has edits that were not applied with the Update button yet.
        slotUpdateTranscodingProfile();
    }

    if (m_modified) {
        // The transcoding profiles were modified, save.
        m_modified = false;
        saveTranscodeProfiles();
    }

#ifdef USE_JOGSHUTTLE
    m_shuttleModified = false;
    // Keep the actions while the device is not connected
    if (m_shuttleButtonCount > 0 && KdenliveSettings::shuttlebuttons() != shuttleActions()) {
        KdenliveSettings::setShuttlebuttons(shuttleActions());
    }
#endif

    bool restart = false;
    if (m_gpuProcessing->isChecked() != KdenliveSettings::gpu_accel()) {
        // GPU setting was changed, we need to restart Kdenlive or everything will be corrupted
        if (KMessageBox::warningContinueCancel(this, i18n("Verna Studio must be restarted to change this setting")) == KMessageBox::Continue) {
            restart = true;
        } else {
            m_gpuProcessing->setChecked(KdenliveSettings::gpu_accel());
        }
    }

    if (m_trackHeight->value() != KdenliveSettings::trackheight()) {
        KdenliveSettings::setTrackheight(m_trackHeight->value());
        Q_EMIT resetView();
    }

    if (m_autoscroll->isChecked() != KdenliveSettings::autoscroll()) {
        KdenliveSettings::setAutoscroll(m_autoscroll->isChecked());
        Q_EMIT pCore->autoScrollChanged();
    }

    if (m_centeredPlayhead->isChecked() != KdenliveSettings::centeredplayhead()) {
        KdenliveSettings::setCenteredplayhead(m_centeredPlayhead->isChecked());
        Q_EMIT pCore->centeredPlayheadChanged();
    }

    if (m_shortcutSet->currentIndex() != KdenliveSettings::shortcutset()) {
        KdenliveSettings::setShortcutset(m_shortcutSet->currentIndex());
        ShortcutSets::apply(pCore->window()->actionCollection(), KdenliveSettings::shortcutset());
        pCore->mediaBrowser()->detectShortcutConflicts();
    }

    // Nothing stored means the first item, automatic
    if (m_trackCompositing->currentIndex() != qMax(0, m_trackCompositing->findText(KdenliveSettings::preferredcomposite()))) {
        KdenliveSettings::setPreferredcomposite(m_trackCompositing->currentText());
        const int mode = pCore->currentDoc()->getSequenceProperty(pCore->window()->getCurrentTimeline()->getUuid(), QStringLiteral("compositing")).toInt();
        pCore->window()->getCurrentTimeline()->controller()->switchCompositing(mode);
        pCore->currentDoc()->setModified();
    }

    m_pluginsPage->applySettings();

    // Mimes
    if (m_addedExtensions->text() != KdenliveSettings::addedExtensions()) {
        KdenliveSettings::setAddedExtensions(m_addedExtensions->text());
        showSupportedTypes();
    }

    // proxy/transcode max concurrent jobs
    if (m_backgroundTasks->value() != KdenliveSettings::proxythreads()) {
        KdenliveSettings::setProxythreads(m_backgroundTasks->value());
        pCore->taskManager.updateConcurrency();
    }

    KConfigDialog::settingsChangedSlot();
    // KConfigDialog::updateSettings();
    if (resetConsumer) {
        Q_EMIT doResetConsumer(fullReset);
    }
    if (restart) {
        Q_EMIT restartKdenlive();
    }
    Q_EMIT checkTabPosition();

    // remembering Config dialog size
    KConfigGroup settingsGroup(KSharedConfig::openConfig(), "settings");
    settingsGroup.writeEntry("dialogSize", size());
}

void KdenliveSettingsDialog::loadTranscodeProfiles()
{
    KSharedConfigPtr config = KSharedConfig::openConfig(QStringLiteral("kdenlivetranscodingrc"), KConfig::CascadeConfig, QStandardPaths::AppDataLocation);
    KConfigGroup transConfig(config, "Transcoding");
    // read the entries
    m_transcodeList->blockSignals(true);
    m_transcodeList->clear();
    QMap<QString, QString> profiles = transConfig.entryMap();
    QMapIterator<QString, QString> i(profiles);
    while (i.hasNext()) {
        i.next();
        auto *item = new QListWidgetItem(i.key());
        QString profilestr = i.value();
        if (profilestr.contains(QLatin1Char(';'))) {
            item->setToolTip(profilestr.section(QLatin1Char(';'), 1, 1));
        }
        item->setData(Qt::UserRole, profilestr);
        m_transcodeList->addItem(item);
        // item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsEditable);
    }
    m_transcodeList->blockSignals(false);
    m_transcodeList->setCurrentRow(0);
}

void KdenliveSettingsDialog::saveTranscodeProfiles()
{
    QString transcodeFile = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/kdenlivetranscodingrc");
    KSharedConfigPtr config = KSharedConfig::openConfig(transcodeFile);
    KConfigGroup transConfig(config, "Transcoding");
    // read the entries
    transConfig.deleteGroup();
    int max = m_transcodeList->count();
    for (int i = 0; i < max; ++i) {
        QListWidgetItem *item = m_transcodeList->item(i);
        transConfig.writeEntry(item->text(), item->data(Qt::UserRole).toString());
    }
    config->sync();
}

QString KdenliveSettingsDialog::transcodeProfile() const
{
    QString profile =
        m_transcodeParameters->toPlainText() + QStringLiteral(" %1.") + m_transcodeExtension->text() + QLatin1Char(';') + m_transcodeDescription->text();
    if (m_transcodeAudioOnly->isChecked()) {
        profile.append(QStringLiteral(";audio"));
    }
    return profile;
}

void KdenliveSettingsDialog::slotAddTranscode()
{
    bool ok;
    QString presetName =
        QInputDialog::getText(this, i18nc("@title:window", "Enter Preset Name"), i18n("Enter the name of this preset:"), QLineEdit::Normal, QString(), &ok);
    if (!ok) return;
    if (!m_transcodeList->findItems(presetName, Qt::MatchExactly).isEmpty()) {
        KMessageBox::error(this, i18n("A profile with that name already exists"));
        return;
    }
    QListWidgetItem *item = new QListWidgetItem(presetName);
    item->setData(Qt::UserRole, transcodeProfile());
    m_transcodeList->addItem(item);
    m_transcodeList->setCurrentItem(item);
    slotDialogModified();
}

void KdenliveSettingsDialog::slotUpdateTranscodingProfile()
{
    QListWidgetItem *item = m_transcodeList->currentItem();
    if (!item) {
        return;
    }
    m_transcodeUpdate->setEnabled(false);
    item->setData(Qt::UserRole, transcodeProfile());
    slotDialogModified();
}

void KdenliveSettingsDialog::slotDeleteTranscode()
{
    QListWidgetItem *item = m_transcodeList->currentItem();
    if (item == nullptr) {
        return;
    }
    delete item;
    slotDialogModified();
}

void KdenliveSettingsDialog::slotEnableTranscodeUpdate()
{
    if (!m_transcodeEditor->isEnabled()) {
        return;
    }
    bool allow = true;
    if (m_transcodeExtension->text().isEmpty()) {
        allow = false;
    }
    m_transcodeUpdate->setEnabled(allow);
    KConfigDialog::updateButtons();
}

void KdenliveSettingsDialog::slotSetTranscodeProfile()
{
    m_transcodeEditor->setEnabled(false);
    m_transcodeUpdate->setEnabled(false);
    m_transcodeDescription->clear();
    m_transcodeExtension->clear();
    m_transcodeParameters->clear();
    m_transcodeAudioOnly->setChecked(false);
    QListWidgetItem *item = m_transcodeList->currentItem();
    if (!item) {
        return;
    }
    QString profilestr = item->data(Qt::UserRole).toString();
    if (profilestr.contains(QLatin1Char(';'))) {
        m_transcodeDescription->setText(profilestr.section(QLatin1Char(';'), 1, 1));
        if (profilestr.section(QLatin1Char(';'), 2, 2) == QLatin1String("audio")) {
            m_transcodeAudioOnly->setChecked(true);
        }
        profilestr = profilestr.section(QLatin1Char(';'), 0, 0).simplified();
    }
    m_transcodeExtension->setText(profilestr.section(QLatin1Char('.'), -1));
    m_transcodeParameters->setPlainText(profilestr.section(QLatin1Char(' '), 0, -2));
    m_transcodeEditor->setEnabled(true);
}

void KdenliveSettingsDialog::slotDialogModified()
{
    m_modified = true;
    KConfigDialog::updateButtons();
}

// virtual
bool KdenliveSettingsDialog::hasChanged()
{
    if (!m_ready) {
        return false;
    }
    return m_modified || m_shuttleModified || m_transcodeUpdate->isEnabled() || KdenliveSettings::defaultaudiocapture() != m_recordDevice->currentText() ||
           KdenliveSettings::audiocapturechannels() != m_recordChannels->currentData().toInt() ||
           KdenliveSettings::audiocapturesamplerate() != m_recordSampleRate->currentData().toInt() ||
           KdenliveSettings::audiocapturesampleformat() != m_recordSampleFormat->currentData().toInt() || KConfigDialog::hasChanged();
}

void KdenliveSettingsDialog::slotCheckShuttle(bool enabled)
{
#ifdef USE_JOGSHUTTLE
    m_shuttleDevices->clear();
    const QStringList names = KdenliveSettings::shuttledevicenames();
    const QStringList paths = KdenliveSettings::shuttledevicepaths();
    if (names.count() == paths.count()) {
        for (int i = 0; i < names.count(); ++i) {
            m_shuttleDevices->addItem(names.at(i), paths.at(i));
        }
    }
    const int device = m_shuttleDevices->findData(KdenliveSettings::shuttledevice());
    if (device > -1) {
        m_shuttleDevices->setCurrentIndex(device);
    }
    setupJogshuttleBtns(enabled ? m_shuttleDevices->currentData().toString() : QString());
#else
    Q_UNUSED(enabled)
#endif
}

void KdenliveSettingsDialog::slotUpdateShuttleDevice(int ix)
{
#ifdef USE_JOGSHUTTLE
    const QString device = m_shuttleDevices->itemData(ix).toString();
    setupJogshuttleBtns(device);
    m_shuttleDevice->setText(device);
#else
    Q_UNUSED(ix)
#endif
}

void KdenliveSettingsDialog::setupJogshuttleBtns(const QString &device)
{
#ifdef USE_JOGSHUTTLE
    m_shuttleButtonCount = device.isEmpty() ? 0 : qBound(0, JogShuttle::keysCount(device), int(m_shuttleButtons.count()));
    for (int i = 0; i < m_shuttleButtons.count(); ++i) {
        SettingsCard::rowOf(m_shuttleButtons.at(i))->setVisible(i < m_shuttleButtonCount);
    }
    loadShuttleActions();
#else
    Q_UNUSED(device)
#endif
}

QStringList KdenliveSettingsDialog::shuttleActionNames() const
{
    // Sorted in the language of the user
    return m_mappable_actions.keys();
}

void KdenliveSettingsDialog::loadShuttleActions()
{
#ifdef USE_JOGSHUTTLE
    const QStringList actions = JogShuttleConfig::actionMap(KdenliveSettings::shuttlebuttons());
    const QStringList names = shuttleActionNames();
    for (int i = 0; i < m_shuttleButtonCount; ++i) {
        // The first action belongs to the rest position of the knob
        const QString name = i + 1 < actions.size() ? m_mappable_actions.key(actions.at(i + 1)) : QString();
        m_shuttleButtons.at(i)->setCurrentIndex(qMax(0, int(names.indexOf(name))));
    }
#endif
}

QString KdenliveSettingsDialog::shuttleActions() const
{
#ifdef USE_JOGSHUTTLE
    QStringList actions = {QStringLiteral("monitor_pause")}; // the Job rest position action.
    for (int i = 0; i < m_shuttleButtonCount; ++i) {
        actions << m_mappable_actions.value(m_shuttleButtons.at(i)->currentText());
    }
    return JogShuttleConfig::actionMap(actions);
#else
    return QString();
#endif
}

void KdenliveSettingsDialog::slotShuttleModified()
{
    m_shuttleModified = KdenliveSettings::shuttlebuttons() != shuttleActions();
    KConfigDialog::updateButtons();
}

void KdenliveSettingsDialog::slotReloadShuttleDevices()
{
#ifdef USE_JOGSHUTTLE
    QString devDirStr = QStringLiteral("/dev/input/by-id");
    QDir devDir(devDirStr);
    if (!devDir.exists()) {
        devDirStr = QStringLiteral("/dev/input");
    }

    QStringList devNamesList;
    QStringList devPathList;
    m_shuttleDevices->clear();

    DeviceMap devMap = JogShuttle::enumerateDevices(devDirStr);
    DeviceMapIter iter = devMap.begin();
    while (iter != devMap.end()) {
        m_shuttleDevices->addItem(iter.key(), iter.value());
        devNamesList << iter.key();
        devPathList << iter.value();
        ++iter;
    }
    KdenliveSettings::setShuttledevicenames(devNamesList);
    KdenliveSettings::setShuttledevicepaths(devPathList);
    QTimer::singleShot(200, this, [this]() { slotUpdateShuttleDevice(); });
#endif // USE_JOGSHUTTLE
}

void KdenliveSettingsDialog::showHelp()
{
    pCore->window()->appHelpActivated();
}
