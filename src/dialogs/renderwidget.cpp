/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "renderwidget.h"
#include "audiomixer/mixermanager.hpp"
#include "bin/bin.h"
#include "bin/model/markerlistmodel.hpp"
#include "bin/projectitemmodel.h"
#include "core.h"
#include "doc/kdenlivedoc.h"
#include "exportdestinations.h"
#include "kdenlivesettings.h"
#include "mainwindow.h"
#include "monitor/monitor.h"
#include "profiles/profilemodel.hpp"
#include "render/renderqueue.h"
#include "render/renderrequest.h"
#include "renderjoblist.h"
#include "renderpresets/renderpresetrepository.hpp"
#include "style/vernastyle.h"
#include "timeline2/model/timelineitemmodel.hpp"
#include "timeline2/view/timelinecontroller.h"
#include "timeline2/view/timelinewidget.h"
#include "widgets/markercategorychooser.h"
#include "wizard.h"

#include <KIO/Global>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KMemoryInfo>
#include <KMessageBox>
#include <KNotification>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <algorithm>

using FileType = ExportSettings::FileType;
using Shape = ExportSettings::Shape;
using Background = ExportSettings::Background;
using Quality = ExportSettings::Quality;

namespace {

constexpr int PanelMargin = 12;

/** The mouse wheel scrolls the panel and does not change a value by accident */
class ChoiceBox : public QComboBox
{
public:
    using QComboBox::QComboBox;

protected:
    void wheelEvent(QWheelEvent *event) override
    {
        event->ignore();
    }
};

QLabel *createHint(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setWordWrap(true);
    QPalette colors = label->palette();
    colors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(colors));
    label->setPalette(colors);
    return label;
}

QString sizeText(const QSize &size)
{
    return QStringLiteral("%1 × %2").arg(size.width()).arg(size.height());
}

QString frameRateText(double framesPerSecond)
{
    return i18nc("frames per second", "%1 fps", QLocale().toString(framesPerSecond, 'g', 4));
}

QString encoderMessage(const ExportSettings &settings)
{
    const QStringList available = RenderPresetRepository::vcodecs() + RenderPresetRepository::acodecs();
    if (available.isEmpty()) {
        // It was not possible to ask, so try it
        return QString();
    }
    const QStringList needed = settings.encoders();
    for (const QString &encoder : needed) {
        if (!available.contains(encoder)) {
            return i18n("The encoder %1 for this file type is not installed, choose another file type", encoder);
        }
    }
    return QString();
}

} // namespace

RenderWidget::RenderWidget(QWidget *parent)
    : QWidget(parent)
    , m_queue(new RenderQueue(this))
    , m_destinations(new ExportDestinations(this))
{
    // The program was updated or moved
    if (!QFile::exists(KdenliveSettings::kdenliverendererpath())) {
        Wizard::fixKdenliveRenderPath();
    }

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(scroll);
    auto *sections = new QVBoxLayout(content);
    sections->setContentsMargins(PanelMargin, PanelMargin, PanelMargin, PanelMargin);
    sections->setSpacing(18);

    // File
    createSection(sections, i18nc("@title:group", "File"), m_fileRows);
    m_name = new QLineEdit(content);
    m_name->setPlaceholderText(i18n("Name of the file"));
    m_fileRows->addRow(i18nc("@label:textbox name of a file", "Name"), m_name);
    m_folderButton = new QToolButton(content);
    m_folderButton->setIcon(QIcon::fromTheme(QStringLiteral("folder-open")));
    m_folderButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_fileRows->addRow(i18nc("@label folder of a file", "Folder"), m_folderButton);
    m_fileType = createChoice();
    m_fileType->addItem(i18nc("@item:inlistbox file type", "MP4, plays everywhere"), int(FileType::Mp4));
    m_fileType->addItem(i18nc("@item:inlistbox file type", "Smaller MP4 (H.265)"), int(FileType::SmallMp4));
    m_fileType->addItem(i18nc("@item:inlistbox file type", "WebM, for web pages"), int(FileType::WebM));
    m_fileType->addItem(i18nc("@item:inlistbox file type", "GIF, without sound"), int(FileType::Gif));
    m_fileType->addItem(i18nc("@item:inlistbox file type", "MP3, only sound"), int(FileType::Mp3));
    m_fileType->addItem(i18nc("@item:inlistbox file type", "WAV, only sound"), int(FileType::Wav));
    m_fileRows->addRow(i18nc("@label:listbox", "File Type"), m_fileType);
    m_quality = createChoice(i18n("A better quality needs a larger file"));
    m_quality->addItem(i18nc("@item:inlistbox quality", "Small file"), int(Quality::Small));
    m_quality->addItem(i18nc("@item:inlistbox quality", "Good"), int(Quality::Good));
    m_quality->addItem(i18nc("@item:inlistbox quality", "High"), int(Quality::High));
    m_quality->addItem(i18nc("@item:inlistbox quality", "Best"), int(Quality::Best));
    m_fileRows->addRow(i18nc("@label:listbox", "Quality"), m_quality);

    // Picture
    m_picture = createSection(sections, i18nc("@title:group", "Picture"), m_pictureRows);
    m_shape = createChoice();
    m_shape->addItem(i18nc("@item:inlistbox shape of a picture", "As in the project"), int(Shape::Project));
    m_shape->addItem(i18nc("@item:inlistbox shape of a picture", "Horizontal 16:9"), int(Shape::Horizontal));
    m_shape->addItem(i18nc("@item:inlistbox shape of a picture", "Vertical 9:16"), int(Shape::Vertical));
    m_shape->addItem(i18nc("@item:inlistbox shape of a picture", "Portrait 4:5"), int(Shape::Portrait));
    m_shape->addItem(i18nc("@item:inlistbox shape of a picture", "Square 1:1"), int(Shape::Square));
    m_pictureRows->addRow(i18nc("@label:listbox shape of a picture", "Format"), m_shape);
    m_background = createChoice(i18n("What is shown where the video does not cover the new format"));
    m_background->addItem(i18nc("@item:inlistbox", "Blurred picture"), int(Background::Blur));
    m_background->addItem(i18nc("@item:inlistbox", "Black bars"), int(Background::Black));
    m_background->addItem(i18nc("@item:inlistbox", "None, crop the picture"), int(Background::Crop));
    m_pictureRows->addRow(i18nc("@label:listbox what is next to the picture", "Empty Space"), m_background);
    m_size = createChoice();
    m_pictureRows->addRow(i18nc("@label:listbox size of a picture", "Size"), m_size);
    m_frameRate = createChoice(i18n("Frames per second. The speed of the video and the sound stay the same."));
    m_pictureRows->addRow(i18nc("@label:listbox", "Frame Rate"), m_frameRate);
    m_graphicsCard = new QCheckBox(content);
    m_graphicsCard->setProperty("switch", true);
    m_graphicsCard->setChecked(KdenliveSettings::exportWithGraphicsCard());
    m_pictureRows->addRow(i18nc("@option:check encode with the graphics card", "Graphics Card"), m_graphicsCard);
    m_graphicsCardHint = createHint(content);
    m_pictureRows->addRow(m_graphicsCardHint);

    // Range
    QFormLayout *rangeRows = nullptr;
    createSection(sections, i18nc("@title:group which part of the video is exported", "Range"), rangeRows);
    m_rangeType = createChoice(i18n("Drag the handles below the preview to export only a part"));
    m_rangeType->addItem(i18nc("@item:inlistbox", "Whole video"));
    m_rangeType->addItem(i18nc("@item:inlistbox", "Selected part"));
    rangeRows->addRow(i18nc("@label:listbox what is exported", "Export"), m_rangeType);
    m_rangeText = createHint(content);
    m_rangeText->setWordWrap(false);
    rangeRows->addRow(m_rangeText);

    // The controls of all sections are below each other
    int labelWidth = 0;
    const auto forEachLabel = [this, rangeRows](const std::function<void(QWidget *)> &apply) {
        for (const QFormLayout *rows : {m_fileRows, m_pictureRows, rangeRows}) {
            for (int i = 0; i < rows->rowCount(); i++) {
                if (const QLayoutItem *label = rows->itemAt(i, QFormLayout::LabelRole)) {
                    apply(label->widget());
                }
            }
        }
    };
    forEachLabel([&labelWidth](QWidget *label) { labelWidth = qMax(labelWidth, label->sizeHint().width()); });
    forEachLabel([&labelWidth](QWidget *label) { label->setMinimumWidth(labelWidth); });

    sections->addWidget(createAdvanced());
    sections->addStretch(1);
    scroll->setWidget(content);
    layout->addWidget(scroll, 1);

    // Always visible: the exports, problems and the button
    auto *bottom = new QVBoxLayout;
    bottom->setContentsMargins(PanelMargin, 8, PanelMargin, PanelMargin);
    bottom->setSpacing(8);
    auto *jobs = new RenderJobList(m_queue, this);
    bottom->addWidget(jobs);
    m_checks = new QWidget(this);
    auto *checksLayout = new QVBoxLayout(m_checks);
    checksLayout->setContentsMargins(0, 0, 0, 0);
    checksLayout->setSpacing(6);
    bottom->addWidget(m_checks);
    m_summary = createHint(this);
    m_summary->setAlignment(Qt::AlignCenter);
    bottom->addWidget(m_summary);
    m_exportButton = new QPushButton(this);
    m_exportButton->setProperty("accent", true);
    m_exportButton->setMinimumHeight(36);
    bottom->addWidget(m_exportButton);
    layout->addLayout(bottom);
    const QList<QAbstractButton *> buttons = findChildren<QAbstractButton *>();
    for (QAbstractButton *button : buttons) {
        button->setFocusPolicy(Qt::TabFocus);
    }

    const auto onChoice = [this](QComboBox *box, const std::function<void(ExportSettings &, int)> &change) {
        connect(box, &QComboBox::activated, this, [this, box, change]() {
            ExportSettings settings = m_settings;
            change(settings, box->currentData().toInt());
            changeSettings(settings);
        });
    };
    connect(m_destinations, &ExportDestinations::chosen, this, &RenderWidget::changeSettings);
    connect(m_fileType, &QComboBox::activated, this, [this]() { changeFileType(FileType(m_fileType->currentData().toInt())); });
    onChoice(m_quality, [](ExportSettings &settings, int value) { settings.quality = Quality(value); });
    onChoice(m_shape, [](ExportSettings &settings, int value) { settings.shape = Shape(value); });
    onChoice(m_background, [](ExportSettings &settings, int value) { settings.background = Background(value); });
    onChoice(m_size, [](ExportSettings &settings, int value) { settings.size = value; });
    onChoice(m_frameRate, [](ExportSettings &settings, int value) { settings.frameRate = value; });
    connect(m_graphicsCard, &QCheckBox::clicked, this, [this](bool checked) {
        KdenliveSettings::setExportWithGraphicsCard(checked);
        updateControls();
    });
    connect(m_name, &QLineEdit::textEdited, this, &RenderWidget::updateChecks);
    connect(m_name, &QLineEdit::editingFinished, this, &RenderWidget::saveSettings);
    connect(m_folderButton, &QToolButton::clicked, this, &RenderWidget::chooseFolder);
    connect(m_rangeType, &QComboBox::activated, this, [this](int index) {
        m_useZone = index == 1;
        saveSettings();
        refresh();
    });
    connect(m_exportButton, &QPushButton::clicked, this, &RenderWidget::startExport);

    connect(jobs, &RenderJobList::showFolderRequested, this, [](const QString &file) { pCore->highlightFileInExplorer({QUrl::fromLocalFile(file)}); });
    connect(jobs, &RenderJobList::addToProjectRequested, this, [](const QString &file) { pCore->activeBin()->slotAddClipToProject(QUrl::fromLocalFile(file)); });
    const auto play = [this](const QString &file) {
        auto *job = new KIO::OpenUrlJob(QUrl::fromLocalFile(file));
        job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, this));
        job->start();
    };
    connect(jobs, &RenderJobList::playRequested, this, play);
    connect(m_queue, &RenderQueue::abortRequested, this, &RenderWidget::abortProcess);
    connect(m_queue, &RenderQueue::changed, this, &RenderWidget::updateChecks);
    connect(m_queue, &RenderQueue::runningChanged, this, [this](bool running) {
        pCore->window()->mPowerInterface.setPreventSleep(running);
        m_warnedAboutMemory = false;
        running || isVisible() ? m_checkTimer.start() : m_checkTimer.stop();
    });
    connect(m_queue, &RenderQueue::finished, this, [play](const QString &file) {
        switch (AfterExport(KdenliveSettings::afterExport())) {
        case AfterExport::ShowFolder:
            pCore->highlightFileInExplorer({QUrl::fromLocalFile(file)});
            break;
        case AfterExport::Play:
            play(file);
            break;
        case AfterExport::AddToProject:
            pCore->activeBin()->slotAddClipToProject(QUrl::fromLocalFile(file));
            break;
        default:
            break;
        }
    });
    connect(m_queue, &RenderQueue::allFinished, this, [this]() {
        const auto action = AfterExport(m_afterExport->currentData().toInt());
        if (action == AfterExport::Close) {
            Q_EMIT closeAfterRender();
        } else if (action == AfterExport::ShutDown) {
            Q_EMIT shutdown();
        }
    });

    m_checkTimer.setInterval(3000);
    connect(&m_checkTimer, &QTimer::timeout, this, &RenderWidget::updateChecks);
}

RenderWidget::~RenderWidget() = default;

QComboBox *RenderWidget::createChoice(const QString &toolTip)
{
    auto *box = new ChoiceBox(this);
    box->setToolTip(toolTip);
    // Keys like space still belong to the playback after a click
    box->setFocusPolicy(Qt::TabFocus);
    // The panel can be narrow
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(8);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return box;
}

QWidget *RenderWidget::createSection(QVBoxLayout *layout, const QString &title, QFormLayout *&rows)
{
    auto *section = new QWidget(this);
    auto *sectionLayout = new QVBoxLayout(section);
    sectionLayout->setContentsMargins(0, 0, 0, 0);
    sectionLayout->setSpacing(8);
    if (!title.isEmpty()) {
        auto *label = new QLabel(title, section);
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
        sectionLayout->addWidget(label);
    }
    rows = new QFormLayout;
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setHorizontalSpacing(12);
    rows->setVerticalSpacing(8);
    rows->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    rows->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    sectionLayout->addLayout(rows);
    layout->addWidget(section);
    return section;
}

QWidget *RenderWidget::createAdvanced()
{
    auto *advanced = new QWidget(this);
    auto *layout = new QVBoxLayout(advanced);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    auto *header = new QToolButton(advanced);
    header->setText(i18nc("@action:button show rarely needed settings", "Advanced"));
    header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header->setArrowType(Qt::RightArrow);
    header->setAutoRaise(true);
    layout->addWidget(header, 0, Qt::AlignLeft);

    QFormLayout *rows = nullptr;
    QWidget *content = createSection(layout, QString(), rows);
    // The labels are longer than the others
    rows->setRowWrapPolicy(QFormLayout::WrapLongRows);
    const auto createSwitch = [content]() {
        auto *box = new QCheckBox(content);
        box->setProperty("switch", true);
        return box;
    };

    m_split = createSwitch();
    m_split->setToolTip(i18n("Creates one file for each part between two markers"));
    rows->addRow(i18nc("@option:check export several files", "Split at Markers"), m_split);
    m_splitCategory = new MarkerCategoryChooser(content);
    m_splitCategory->setAllowAll(true);
    m_splitCategory->setOnlyUsed(true);
    m_splitCategory->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    rows->addRow(i18nc("@label:listbox category of the markers", "Markers"), m_splitCategory);
    rows->setRowVisible(m_splitCategory, false);
    connect(m_split, &QCheckBox::toggled, this, [this, rows](bool checked) {
        rows->setRowVisible(m_splitCategory, checked);
        updateChecks();
    });

    auto *metadata = new QHBoxLayout;
    m_metadata = createSwitch();
    m_metadata->setChecked(KdenliveSettings::exportMetadata());
    m_metadata->setToolTip(i18n("Save title, author and copyright in the file"));
    connect(m_metadata, &QCheckBox::toggled, this, &KdenliveSettings::setExportMetadata);
    metadata->addWidget(m_metadata);
    metadata->addStretch(1);
    auto *editMetadata = new QToolButton(content);
    editMetadata->setText(i18nc("@action:button title, author and copyright", "Edit…"));
    connect(editMetadata, &QToolButton::clicked, this, []() { pCore->window()->slotEditProjectSettings(3); });
    metadata->addWidget(editMetadata);
    rows->addRow(i18nc("@option:check save title, author and copyright in the file", "Title and Author"), metadata);

    m_afterExport = createChoice();
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Do nothing"), int(AfterExport::Nothing));
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Show the file in its folder"), int(AfterExport::ShowFolder));
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Play the file"), int(AfterExport::Play));
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Add the file to the project"), int(AfterExport::AddToProject));
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Close the program"), int(AfterExport::Close));
    m_afterExport->addItem(i18nc("@item:inlistbox after the export", "Turn off the computer"), int(AfterExport::ShutDown));
    m_afterExport->setCurrentIndex(qMax(0, m_afterExport->findData(KdenliveSettings::afterExport())));
    connect(m_afterExport, &QComboBox::activated, this, [this]() {
        // Do not turn off the computer the next time only because it was useful once
        const int action = m_afterExport->currentData().toInt();
        KdenliveSettings::setAfterExport(action < int(AfterExport::Close) ? action : int(AfterExport::Nothing));
    });
    rows->addRow(i18nc("@label:listbox what to do then", "After the Export"), m_afterExport);

    auto *save = new QPushButton(i18nc("@action:button", "Save as Own Tile…"), content);
    save->setToolTip(i18n("Use these settings again with one click"));
    connect(save, &QPushButton::clicked, this, &RenderWidget::saveTile);
    rows->addRow(save);

    content->hide();
    connect(header, &QToolButton::clicked, this, [header, content]() {
        const bool open = content->isHidden();
        content->setVisible(open);
        header->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    });
    return advanced;
}

QWidget *RenderWidget::destinationsPanel() const
{
    return m_destinations;
}

const ExportSettings &RenderWidget::settings() const
{
    return m_settings;
}

QPoint RenderWidget::range() const
{
    const int duration = pCore->projectDuration();
    if (m_useZone) {
        const QPoint zone(qBound(0, m_zone.x(), duration), qBound(0, m_zone.y(), duration));
        if (zone.y() > zone.x()) {
            return zone;
        }
    }
    return QPoint(0, duration);
}

double RenderWidget::framesPerSecond() const
{
    return m_settings.frameRate > 0 ? m_settings.frameRate : pCore->getCurrentFps();
}

QSize RenderWidget::pictureSize() const
{
    const std::unique_ptr<ProfileModel> &profile = pCore->getCurrentProfile();
    return m_settings.frameSize(QSize(qRound(profile->height() * profile->dar()), profile->height()));
}

QString RenderWidget::graphicsCardEncoder() const
{
    return KdenliveSettings::exportWithGraphicsCard() ? m_settings.graphicsCardEncoder(KdenliveSettings::supportedHWCodecs()) : QString();
}

void RenderWidget::changeSettings(const ExportSettings &settings)
{
    m_settings = settings;
    updateControls();
    saveSettings();
    Q_EMIT settingsChanged(m_settings);
}

void RenderWidget::changeFileType(FileType type)
{
    ExportSettings settings = m_settings;
    if ((type == FileType::Gif) != (settings.fileType == FileType::Gif)) {
        // A large GIF with many frames would be huge, and other files do not need its small picture
        const ExportSettings defaults = ExportSettings::forDestination(type == FileType::Gif ? QStringLiteral("gif") : QStringLiteral("youtube"));
        settings.size = defaults.size;
        settings.frameRate = defaults.frameRate;
    }
    settings.fileType = type;
    changeSettings(settings);
}

void RenderWidget::updateControls()
{
    m_updating = true;
    const auto select = [](QComboBox *box, int value) { box->setCurrentIndex(box->findData(value)); };
    select(m_fileType, int(m_settings.fileType));
    select(m_quality, int(m_settings.quality));
    m_fileRows->setRowVisible(m_quality, m_settings.hasQuality());
    m_picture->setVisible(m_settings.hasPicture());
    select(m_shape, int(m_settings.shape));
    select(m_background, int(m_settings.background));

    const std::unique_ptr<ProfileModel> &profile = pCore->getCurrentProfile();
    const QSize project(qRound(profile->height() * profile->dar()), profile->height());
    const QSize picture = pictureSize();
    m_pictureRows->setRowVisible(m_background, qAbs(picture.width() * project.height() - picture.height() * project.width()) > 2 * project.width());

    // The choices show the real size, which depends on the format
    m_size->clear();
    QList<int> sizes{0, 2160, 1440, 1080, 720, 480, 360};
    if (!sizes.contains(m_settings.size)) {
        sizes << m_settings.size;
    }
    for (int size : std::as_const(sizes)) {
        ExportSettings settings = m_settings;
        settings.size = size;
        const QString text = sizeText(settings.frameSize(project));
        m_size->addItem(size == 0 ? i18nc("@item:inlistbox size of a picture", "Project, %1", text)
                                  : i18nc("@item:inlistbox short name of a size and the size", "%1p, %2", size, text),
                        size);
    }
    select(m_size, m_settings.size);

    m_frameRate->clear();
    m_frameRate->addItem(i18nc("@item:inlistbox frame rate", "As the project, %1", frameRateText(pCore->getCurrentFps())), 0);
    QList<int> rates = m_settings.fileType == FileType::Gif ? QList<int>{10, 12, 15, 20, 25} : QList<int>{24, 25, 30, 50, 60};
    if (m_settings.frameRate > 0 && !rates.contains(m_settings.frameRate)) {
        rates << m_settings.frameRate;
        std::sort(rates.begin(), rates.end());
    }
    for (int rate : std::as_const(rates)) {
        m_frameRate->addItem(frameRateText(rate), rate);
    }
    select(m_frameRate, m_settings.frameRate);

    const QStringList available = KdenliveSettings::supportedHWCodecs();
    const bool canUseGraphicsCard = !m_settings.graphicsCardEncoder(available).isEmpty();
    m_graphicsCard->setEnabled(canUseGraphicsCard);
    m_graphicsCard->setChecked(canUseGraphicsCard && KdenliveSettings::exportWithGraphicsCard());
    m_graphicsCardHint->setText(canUseGraphicsCard ? i18n("Faster, but the file gets larger with the same quality")
                                                   : (available.isEmpty() ? i18n("No graphics card that can write videos was found")
                                                                          : i18n("The graphics card cannot write this file type")));
    m_destinations->setCurrent(m_settings);
    m_updating = false;
    refresh();
}

void RenderWidget::refresh()
{
    if (!pCore->currentDoc() || m_updating) {
        return;
    }
    const QPoint frames = range();
    const auto time = [](int frame) { return pCore->timecode().getDisplayTimecodeFromFrames(frame, false); };
    m_rangeType->setCurrentIndex(m_useZone ? 1 : 0);
    m_rangeText->setText(QStringLiteral("%1 – %2").arg(time(frames.x()), time(frames.y())));
    updateSummary();
    updateChecks();
    Q_EMIT rangeChanged(frames);
}

void RenderWidget::updateSummary()
{
    const QPoint frames = range();
    const double seconds = (frames.y() - frames.x()) / pCore->getCurrentFps();
    const double size = m_settings.estimatedFileSize(pictureSize(), framesPerSecond(), seconds);
    const QString separator = QStringLiteral(" · ");
    QString text = RenderQueue::durationText(qRound64(seconds)) + separator +
                   i18nc("%1 is a rough file size", "about %1", KIO::convertSize(KIO::filesize_t(size)));
    if (m_settings.hasPicture()) {
        text.prepend(sizeText(pictureSize()) + separator + frameRateText(framesPerSecond()) + QLatin1Char('\n'));
    }
    m_summary->setText(text);
}

int RenderWidget::emptyPlace() const
{
    TimelineWidget *timeline = pCore->window()->getCurrentTimeline();
    const std::shared_ptr<TimelineItemModel> model = timeline ? timeline->model() : nullptr;
    if (!model) {
        return -1;
    }
    const QPoint frames = range();
    QList<std::pair<int, int>> clips;
    const QList<int> tracks = model->getTracksIds(false);
    for (int track : tracks) {
        if (model->getTrackProperty(track, QStringLiteral("hide")).toInt() & 1) {
            continue;
        }
        const std::unordered_set<int> items = model->getItemsInRange(track, frames.x(), frames.y(), false);
        for (int clip : items) {
            const int start = model->getClipPosition(clip);
            clips.append({start, start + model->getClipPlaytime(clip)});
        }
    }
    std::sort(clips.begin(), clips.end());
    int covered = frames.x();
    for (const auto &[start, end] : std::as_const(clips)) {
        if (start > covered) {
            break;
        }
        covered = qMax(covered, end);
    }
    return covered < frames.y() ? covered : -1;
}

QString RenderWidget::memoryProblem() const
{
    const KMemoryInfo memory;
    if (!isRendering() || memory.isNull()) {
        return QString();
    }
    constexpr qint64 MegaByte = 1024 * 1024;
    // Free swap can be used too
    const qint64 available = qint64(memory.availablePhysical() + memory.freeSwapFile()) / MegaByte;
    qint64 needed = KdenliveSettings::lowMemoryThreshold();
    if (needed <= 0) {
        // The encoder gets up to 25 frames in advance
        const QSize frame = pictureSize();
        needed = qMax(qint64(1000), qint64(frame.width()) * frame.height() * 4 * 26 / MegaByte);
    }
    return available < needed ? i18n("Only %1 MB of memory are free, close other programs", available) : QString();
}

QList<RenderWidget::Check> RenderWidget::checks() const
{
    QList<Check> result;
    const auto error = [&result](const QString &text) { result.append({text, true, {}, {}}); };
    const auto warning = [&result](const QString &text, const QString &action = {}, const std::function<void()> &run = {}) {
        result.append({text, false, action, run});
    };

    if (pCore->projectDuration() < 2) {
        error(i18n("Add a clip to the timeline first"));
        return result;
    }
    if (!QFile::exists(KdenliveSettings::meltpath()) || !QFile::exists(KdenliveSettings::kdenliverendererpath())) {
        error(i18n("The program for the export was not found, install it again"));
    }
    if (m_name->text().trimmed().isEmpty()) {
        error(i18n("Enter a name for the file"));
    }
    if (graphicsCardEncoder().isEmpty()) {
        if (const QString message = encoderMessage(m_settings); !message.isEmpty()) {
            error(message);
        }
    }
    // The folder is created when it is needed
    QDir folder(m_folder);
    while (!folder.exists() && !folder.isRoot()) {
        const QString parent = QFileInfo(folder.absolutePath()).absolutePath();
        if (parent == folder.absolutePath()) {
            break;
        }
        folder.setPath(parent);
    }
    if (!QFileInfo(folder.absolutePath()).isWritable()) {
        error(i18n("It is not possible to save files in this folder, choose another one"));
    } else {
        const QStorageInfo storage(folder);
        const QPoint frames = range();
        const double size = m_settings.estimatedFileSize(pictureSize(), framesPerSecond(), (frames.y() - frames.x()) / pCore->getCurrentFps());
        if (storage.isValid() && storage.isReady() && storage.bytesAvailable() < size * 1.2) {
            warning(i18n("There is only %1 of free space, the file might not fit", KIO::convertSize(KIO::filesize_t(storage.bytesAvailable()))));
        }
    }
    if (m_missingClips > 0) {
        warning(i18np("The file of 1 clip is missing, it will not be visible", "The files of %1 clips are missing, they will not be visible", m_missingClips));
    }
    if (m_settings.hasPicture()) {
        if (const int frame = emptyPlace(); frame != -1) {
            warning(i18n("There is no clip at %1, the picture is black there", pCore->timecode().getDisplayTimecodeFromFrames(frame, false)),
                    i18nc("@action:button jump to this place", "Show"), [frame]() { pCore->getMonitor(Kdenlive::ProjectMonitor)->requestSeek(frame); });
        }
    }
    if (m_settings.hasSound()) {
        if (pCore->mixer() && pCore->mixer()->isMasterMute()) {
            warning(i18n("The sound of the whole project is turned off"), i18nc("@action:button", "Open Mixer"), []() { pCore->window()->raiseMixer(); });
        }
        if (pCore->bin()->usesVariableFpsClip()) {
            warning(i18n("Some clips have a changing frame rate, sound and picture can drift apart"), i18nc("@action:button convert clips", "Convert"),
                    []() { pCore->bin()->transcodeUsedClips(); });
        }
    }
    if (m_split->isChecked()) {
        const std::shared_ptr<MarkerListModel> guides = m_guides.lock();
        if (!guides || guides->getAllMarkers().isEmpty()) {
            warning(i18n("There are no markers, so the video is not split"));
        }
    }
    if (const QString message = memoryProblem(); !message.isEmpty()) {
        warning(message);
    }
    return result;
}

void RenderWidget::updateChecks()
{
    // This looks at all clips, but only when somebody needs it
    const bool isNeeded = isVisible() || isRendering();
    if (!isNeeded || m_updating || !pCore->currentDoc() || !pCore->window() || !pCore->window()->getCurrentTimeline()) {
        return;
    }
    const QList<Check> current = checks();
    const bool isPossible = std::none_of(current.cbegin(), current.cend(), [](const Check &check) { return check.isError; });
    m_exportButton->setEnabled(isPossible);
    m_exportButton->setText(isRendering() ? i18nc("@action:button export after the other files", "Add to Queue") : i18nc("@action:button", "Export"));
    if (const QString message = memoryProblem(); !message.isEmpty() && !m_warnedAboutMemory) {
        // The window can be behind others during a long export
        m_warnedAboutMemory = true;
        auto *notification = new KNotification(QStringLiteral("ErrorMessage"));
        notification->setText(message);
        notification->sendEvent();
    }

    QStringList texts;
    for (const Check &check : current) {
        texts << check.text;
    }
    if (texts == m_shownChecks) {
        return;
    }
    m_shownChecks = texts;
    while (QLayoutItem *item = m_checks->layout()->takeAt(0)) {
        // A button in there can be the reason for this
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    for (const Check &check : current) {
        auto *row = new QWidget(m_checks);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(8);
        auto *icon = new QLabel(row);
        const int iconSize = style()->pixelMetric(QStyle::PM_SmallIconSize);
        icon->setPixmap(QIcon::fromTheme(check.isError ? QStringLiteral("data-error") : QStringLiteral("data-warning")).pixmap(iconSize));
        rowLayout->addWidget(icon, 0, Qt::AlignTop);
        auto *text = new QLabel(check.text, row);
        text->setWordWrap(true);
        rowLayout->addWidget(text, 1);
        if (!check.action.isEmpty()) {
            auto *button = new QToolButton(row);
            button->setText(check.action);
            connect(button, &QToolButton::clicked, this, check.run);
            rowLayout->addWidget(button, 0, Qt::AlignVCenter);
        }
        m_checks->layout()->addWidget(row);
    }
    m_checks->setVisible(!current.isEmpty());
}

void RenderWidget::setGuides(std::weak_ptr<MarkerListModel> guidesModel)
{
    if (const std::shared_ptr<MarkerListModel> previous = m_guides.lock()) {
        disconnect(previous.get(), nullptr, this, nullptr);
    }
    m_guides = std::move(guidesModel);
    const std::shared_ptr<MarkerListModel> guides = m_guides.lock();
    m_splitCategory->setMarkerModel(guides.get());
    if (guides) {
        const auto update = [this]() {
            const int category = m_splitCategory->currentCategory();
            m_splitCategory->setMarkerModel(m_guides.lock().get());
            m_splitCategory->setCurrentIndex(qMax(0, m_splitCategory->findData(category)));
            updateChecks();
        };
        connect(guides.get(), &MarkerListModel::modelChanged, this, update);
    }
    refresh();
}

QString RenderWidget::exportFile() const
{
    return QDir(m_folder).absoluteFilePath(m_name->text().trimmed() + QLatin1Char('.') + m_settings.extension());
}

void RenderWidget::setExportFile(const QString &file)
{
    KdenliveDoc *project = pCore->currentDoc();
    QString path = file.isEmpty() ? project->url().fileName() : file;
    if (QFileInfo(path).fileName().isEmpty()) {
        path = i18nc("name of a file", "untitled");
    }
    const QFileInfo info(path);
    m_folder = file.isEmpty() || info.path() == QLatin1String(".") ? project->projectRenderFolder()
                                                                 : QDir(project->documentRoot()).absoluteFilePath(info.path());
    // Only remove what is really a file type, names can contain dots
    static const QStringList extensions{QStringLiteral("kdenlive"), QStringLiteral("mp4"), QStringLiteral("webm"), QStringLiteral("gif"),
                                        QStringLiteral("mp3"),      QStringLiteral("wav"), QStringLiteral("mkv"),  QStringLiteral("mov")};
    m_name->setText(extensions.contains(info.suffix(), Qt::CaseInsensitive) ? info.completeBaseName() : info.fileName());
    constexpr int MaximumFolderWidth = 140;
    m_folderButton->setText(m_folderButton->fontMetrics().elidedText(QDir(m_folder).dirName(), Qt::ElideMiddle, MaximumFolderWidth));
    m_folderButton->setToolTip(QDir::toNativeSeparators(m_folder));
}

void RenderWidget::chooseFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(this, i18nc("@title:window", "Folder for Exported Files"), m_folder);
    if (!folder.isEmpty()) {
        m_folder = folder;
        setExportFile(exportFile());
        saveSettings();
        updateChecks();
    }
}

void RenderWidget::resetRenderPath(const QString &path)
{
    const QFileInfo project(path);
    setExportFile(QDir(pCore->currentDoc()->projectRenderFolder(project.absolutePath())).absoluteFilePath(project.completeBaseName() + QLatin1Char('.') + m_settings.extension()));
    saveSettings();
    updateChecks();
}

void RenderWidget::updateDocumentPath()
{
    setExportFile(QDir(pCore->currentDoc()->projectRenderFolder()).absoluteFilePath(QFileInfo(exportFile()).fileName()));
    updateChecks();
}

void RenderWidget::updateMissingClipsCount(int, int used)
{
    m_missingClips = used;
    updateChecks();
}

void RenderWidget::setRenderProfile(const QMap<QString, QString> &properties)
{
    m_settings = ExportSettings::fromProperties(properties);
    m_zone = pCore->getMonitor(Kdenlive::ProjectMonitor)->getZoneInfo();
    m_useZone = properties.value(QStringLiteral("rendermode")).toInt() == 1;
    setExportFile(properties.value(QStringLiteral("renderurl")));
    updateControls();
    Q_EMIT settingsChanged(m_settings);
}

void RenderWidget::saveSettings()
{
    QMap<QString, QString> properties = m_settings.toProperties();
    properties.insert(QStringLiteral("renderurl"), exportFile());
    properties.insert(QStringLiteral("rendermode"), QString::number(m_useZone ? 1 : 0));
    Q_EMIT selectedRenderProfile(properties);
}

void RenderWidget::zoneDurationChanged()
{
    const QPoint zone = pCore->getMonitor(Kdenlive::ProjectMonitor)->getZoneInfo();
    if (zone == m_zone) {
        return;
    }
    m_zone = zone;
    if (isVisible()) {
        // The user set the start or end with the keyboard while looking at the export
        m_useZone = true;
    }
    refresh();
}

void RenderWidget::setRange(const QPoint &range, bool finished)
{
    const bool isWhole = range.x() <= 0 && range.y() >= pCore->projectDuration();
    m_useZone = !isWhole;
    m_zone = range;
    if (finished) {
        if (m_useZone) {
            // Nothing in the project changes, so there is nothing to undo
            pCore->window()->getCurrentTimeline()->controller()->setZone(range, false);
        }
        saveSettings();
    }
    refresh();
}

void RenderWidget::saveTile()
{
    const QString name = QInputDialog::getText(this, i18nc("@title:window", "Save as Own Tile"), i18n("Name of the tile:")).trimmed();
    if (!name.isEmpty()) {
        m_destinations->saveTile(name, m_settings);
    }
}

void RenderWidget::startExport()
{
    updateChecks();
    if (!m_exportButton->isEnabled()) {
        return;
    }
    QString file = exportFile();
    const bool isSplit = m_split->isChecked();
    // Never replace a clip while the project reads it
    bool isTaken = m_queue->isPending(file) || !pCore->projectItemModel()->getClipByUrl(QFileInfo(file)).isEmpty();
    if (!isSplit && !isTaken && QFile::exists(file)) {
        const auto answer = KMessageBox::warningTwoActionsCancel(this, i18n("The file <b>%1</b> already exists.", QFileInfo(file).fileName()),
                                                                 i18nc("@title:window", "Replace the File?"), KGuiItem(i18nc("@action:button", "Replace")),
                                                                 KGuiItem(i18nc("@action:button keep the old and the new file", "Keep Both")));
        if (answer == KMessageBox::Cancel) {
            return;
        }
        isTaken = answer == KMessageBox::SecondaryAction;
    }
    if (isTaken) {
        const QString name = m_name->text().trimmed();
        for (int number = 2; m_queue->isPending(file) || QFile::exists(file); number++) {
            m_name->setText(QStringLiteral("%1 (%2)").arg(name).arg(number));
            file = exportFile();
        }
    }
    const QString folder = QFileInfo(file).absolutePath();
    if (!QDir().mkpath(folder)) {
        KMessageBox::error(this, i18n("The folder %1 could not be created.", folder));
        return;
    }
    saveSettings();

    RenderRequest request;
    request.setOutputFile(file);
    request.setExportSettings(m_settings, graphicsCardEncoder(), m_metadata->isChecked());
    request.setGuideParams(m_guides, isSplit, m_splitCategory->currentCategory());
    const QPoint frames = range();
    request.setBounds(frames.x(), frames.y() - 1);
    const std::vector<RenderRequest::RenderJob> jobs = request.process();
    if (!request.errorMessages().isEmpty()) {
        KMessageBox::errorList(this, i18n("The export could not be started"), request.errorMessages());
    }
    if (isSplit) {
        QStringList replaced;
        for (const RenderRequest::RenderJob &job : jobs) {
            if (QFile::exists(job.outputPath) || m_queue->isPending(job.outputPath)) {
                replaced << QFileInfo(job.outputPath).fileName();
            }
        }
        if (!replaced.isEmpty() && KMessageBox::warningContinueCancelList(this, i18n("These files will be replaced:"), replaced,
                                                                          i18nc("@title:window", "Replace Files?"),
                                                                          KGuiItem(i18nc("@action:button", "Replace"))) != KMessageBox::Continue) {
            for (const RenderRequest::RenderJob &job : jobs) {
                QFile::remove(job.playlistPath);
                for (const QString &temporary : job.temporaryFiles) {
                    QFile::remove(temporary);
                }
            }
            return;
        }
    }
    for (const RenderRequest::RenderJob &job : jobs) {
        m_queue->add(job.outputPath, RenderRequest::argsByJob(job), QStringList{job.playlistPath} + job.temporaryFiles);
    }
    m_queue->start();
}

void RenderWidget::setRenderProgress(const QString &file, int progress)
{
    m_queue->setProgress(file, progress);
}

void RenderWidget::setRenderStatus(const QString &file, int status, const QString &error)
{
    m_queue->setStatus(file, status, error);
}

int RenderWidget::waitingJobsCount() const
{
    return m_queue->waitingCount();
}

int RenderWidget::runningJobsCount() const
{
    return m_queue->isRunning() ? 1 : 0;
}

bool RenderWidget::isRendering() const
{
    return m_queue->isRunning();
}

bool RenderWidget::startWaitingRenderJobs()
{
    if (m_queue->startInBackground()) {
        return true;
    }
    KMessageBox::error(this, i18n("The waiting exports could not be started"));
    return false;
}

void RenderWidget::removeWaitingRenderJobs()
{
    const QList<RenderQueue::Job> jobs = m_queue->jobs();
    for (const RenderQueue::Job &job : jobs) {
        if (job.status == RenderQueue::Status::Waiting) {
            m_queue->remove(job.id);
        }
    }
}

void RenderWidget::slotAbortCurrentJob()
{
    const QList<RenderQueue::Job> &jobs = m_queue->jobs();
    const auto running = std::find_if(jobs.cbegin(), jobs.cend(), [](const RenderQueue::Job &job) { return job.isRunning(); });
    if (running != jobs.cend()) {
        m_queue->abort(running->id);
    }
}

void RenderWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_checkTimer.start();
    refresh();
}

void RenderWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (!isRendering()) {
        m_checkTimer.stop();
    }
}
