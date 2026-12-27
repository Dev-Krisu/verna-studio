/*
    SPDX-FileCopyrightText: 2011 Jean-Baptiste Mardelle <jb@kdenlive.org>

SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "backupwidget.h"
#include "core.h"

#include <QDir>
#include <QImageReader>
#include <QResizeEvent>
#include <QScreen>
#include <QPushButton>
#include <QStandardPaths>
#include <algorithm>
#include <utility>

BackupWidget::BackupWidget(const QUrl &projectUrl, QUrl projectFolder, const QString &projectId, QWidget *parent)
    : QDialog(parent)
    , m_projectFolder(std::move(projectFolder))
{
    setupUi(this);
    setWindowTitle(i18nc("@title:window", "Restore Backup File"));

    const int unit = fontMetrics().lineSpacing();
    gridLayout->setContentsMargins(unit, unit, unit, unit);
    backup_preview->setBackgroundRole(QPalette::Base);
    backup_preview->setAutoFillBackground(true);
    resize(QSize(unit * 46, unit * 22).boundedTo(screen()->availableSize() * 0.9));
    if (!projectUrl.isValid()) {
        // No url, means we opened the backup dialog from an empty project
        info_label->setText(i18n("Showing all backup files in folder"));
        m_projectWildcard = QLatin1Char('*');
    } else {
        info_label->setText(i18n("Showing backup files for %1", projectUrl.fileName()));
        m_projectWildcard = projectUrl.fileName().section(QLatin1Char('.'), 0, -2);
        if (!projectId.isEmpty()) {
            m_projectWildcard.append(QLatin1Char('-') + projectId);
        } else {
            // No project id, it was lost, add wildcard
            m_projectWildcard.append(QLatin1Char('*'));
        }
    }

    m_projectWildcard.append(QStringLiteral("-??"));
    m_projectWildcard.append(QStringLiteral("??"));
    m_projectWildcard.append(QStringLiteral("-??"));
    m_projectWildcard.append(QStringLiteral("-??"));
    m_projectWildcard.append(QStringLiteral("-??"));
    m_projectWildcard.append(QStringLiteral("-??"));
    QAction *openContainingFolder = new QAction(QIcon::fromTheme(QStringLiteral("edit-find-symbolic"), QIcon::fromTheme(QStringLiteral("edit-find"))), i18n("Open Containing Folder"), this);
    connect(openContainingFolder, &QAction::triggered, [&]() {
        if (backup_list->currentItem()) {
            const QString fileName = backup_list->currentItem()->data(Qt::UserRole).toString();
            pCore->highlightFileInExplorer({QUrl::fromLocalFile(fileName)});
        }
    });
    backup_list->addAction(openContainingFolder);
    backup_list->setContextMenuPolicy(Qt::ActionsContextMenu);
    slotParseBackupFiles();
    search_list->setEnabled(backup_list->count() > 0);
    connect(search_list, &QLineEdit::textChanged, this, [this](const QString &query) {
        int first = -1;
        for (int row = 0; row < backup_list->count(); ++row) {
            auto *item = backup_list->item(row);
            const bool match = item->text().contains(query, Qt::CaseInsensitive);
            item->setHidden(!match);
            if (match && first < 0) {
                first = row;
            }
        }
        // Never allow Open to restore a previously selected, now hidden file.
        if (!backup_list->currentItem() || backup_list->currentItem()->isHidden()) {
            backup_list->setCurrentRow(first);
        }
    });
    connect(backup_list, &QListWidget::currentRowChanged, this, &BackupWidget::slotDisplayBackupPreview);
    if (backup_list->count()) {
        backup_list->setCurrentRow(0);
    } else {
        slotDisplayBackupPreview();
    }
    backup_list->setMinimumHeight(unit * 8);
}

BackupWidget::~BackupWidget() = default;

void BackupWidget::slotParseBackupFiles()
{
    QLocale locale;
    const QStringList filter{m_projectWildcard + QStringLiteral(".verna"), m_projectWildcard + QStringLiteral(".kdenlive")};
    backup_list->clear();

    const QDir backupFolder(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/.backup"));
    QFileInfoList backups = backupFolder.entryInfoList(filter, QDir::Files, QDir::Time);
    if (!m_projectFolder.toLocalFile().isEmpty()) {
        const QDir legacy(m_projectFolder.toLocalFile() + QStringLiteral("/.backup"));
        if (legacy.exists() && legacy != backupFolder) {
            backups.append(legacy.entryInfoList(filter, QDir::Files, QDir::Time));
        }
    }
    std::stable_sort(backups.begin(), backups.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() > b.lastModified(); });
    for (const QFileInfo &file : std::as_const(backups)) {
        QString label = getDateFromName(locale, file.completeBaseName());
        if (label.isEmpty()) {
            label = locale.toString(file.lastModified(), QLocale::ShortFormat);
        }
        if (m_projectWildcard.startsWith(QLatin1Char('*'))) {
            label.prepend(file.fileName().section(QLatin1Char('-'), 0, -7) + QLatin1Char('.') + file.suffix() + QStringLiteral(" - "));
        }
        auto *item = new QListWidgetItem(label, backup_list);
        item->setData(Qt::UserRole, file.absoluteFilePath());
        item->setToolTip(file.absoluteFilePath());
    }
}

const QString BackupWidget::getDateFromName(const QLocale locale, const QString &fileName)
{
    QStringList dateData = fileName.section(QLatin1Char('-'), -5).split(QLatin1Char('-'));
    QString label;
    if (dateData.size() == 5) {
        QDate date(dateData.at(0).toInt(), dateData.at(1).toInt(), dateData.at(2).toInt());
        QTime time(dateData.at(3).toInt(), dateData.at(4).toInt());
        QDateTime dt(date, time);
        if (dt.isValid()) {
            label = locale.toString(dt, QLocale::ShortFormat);
        }
    }
    return label;
}

void BackupWidget::slotDisplayBackupPreview()
{
    const QString path = selectedFile();
    buttonBox->button(QDialogButtonBox::Open)->setEnabled(!path.isEmpty());
    m_preview = QPixmap();
    if (path.isEmpty()) {
        backup_preview->setText(i18n("No backups found"));
        return;
    }
    QImageReader reader(path + QStringLiteral(".jpg"));
    const QSize size = reader.size();
    if (size.isValid() && (size.width() > 1280 || size.height() > 720)) {
        reader.setScaledSize(size.scaled(1280, 720, Qt::KeepAspectRatio));
    }
    m_preview = QPixmap::fromImage(reader.read());
    fitPreview();
}

void BackupWidget::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    fitPreview();
}

void BackupWidget::fitPreview()
{
    if (!m_preview.isNull()) {
        backup_preview->setPixmap(m_preview.scaled(backup_preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else if (!selectedFile().isEmpty()) {
        backup_preview->setText(i18n("No Preview"));
    }
}

QString BackupWidget::selectedFile() const
{
    const auto *item = backup_list->currentItem();
    return item && !item->isHidden() ? item->data(Qt::UserRole).toString() : QString();
}
