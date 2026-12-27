/*
SPDX-FileCopyrightText: 2016 Jean-Baptiste Mardelle <jb@kdenlive.org>
This file is part of Kdenlive. See www.kdenlive.org.

SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "titletemplatedialog.h"
#include "doc/kthumb.h"
#include "kdenlivesettings.h"

#include "klocalizedstring.h"
#include <KComboBox>
#include <QDir>
#include <QStandardPaths>
#include <QPushButton>
#include <QScreen>

TitleTemplateDialog::TitleTemplateDialog(const QString &folder, QWidget *parent)
    : QDialog(parent)
{
    m_view.setupUi(this);
    const int unit = fontMetrics().lineSpacing();
    m_view.gridLayout_2->setContentsMargins(unit, unit, unit, unit);
    m_view.preview->setBackgroundRole(QPalette::Base);
    m_view.preview->setAutoFillBackground(true);
    m_view.errorMessage->hide();
    resize(QSize(unit * 46, unit * 22).boundedTo(screen()->availableSize() * 0.9));
    // Get the list of existing templates
    const QStringList filter = {QStringLiteral("*.verna-title"), QStringLiteral("*.kdenlivetitle")};
    const QString path = folder + QStringLiteral("/titles/");

    // Project templates
    QDir dir(path);
    const QStringList templateFiles = dir.entryList(filter, QDir::Files);
    for (const QString &fname : templateFiles) {
        m_view.template_list->comboBox()->addItem(fname, dir.absoluteFilePath(fname));
    }

    // System templates
    QStringList titleTemplates = QStandardPaths::locateAll(QStandardPaths::AppLocalDataLocation, QStringLiteral("titles/"), QStandardPaths::LocateDirectory);
    titleTemplates.removeDuplicates();
    for (const QString &folderpath : std::as_const(titleTemplates)) {
        QDir sysdir(folderpath);
        const QStringList filenames = sysdir.entryList(filter, QDir::Files);
        for (const QString &fname : filenames) {
            m_view.template_list->comboBox()->addItem(fname, sysdir.absoluteFilePath(fname));
        }
    }

    if (m_view.template_list->comboBox()->count() > 0) {
        m_view.description->setFocus();
    }
    int current = m_view.template_list->comboBox()->findText(KdenliveSettings::selected_template());
    if (current > -1) {
        m_view.template_list->comboBox()->setCurrentIndex(current);
    }
    m_view.template_list->setNameFilter(filter.join(QLatin1Char(' ')));
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(100);
    connect(&m_previewTimer, &QTimer::timeout, this, &TitleTemplateDialog::updatePreview);
    connect(m_view.template_list->comboBox(), &QComboBox::currentTextChanged, this, &TitleTemplateDialog::templateChanged);
    connect(m_view.template_list->comboBox(), &QComboBox::currentIndexChanged, this, &TitleTemplateDialog::templateChanged);
    connect(m_view.description, &QTextEdit::textChanged, this, [this]() { m_previewTimer.start(); });
    connect(this, &QDialog::accepted, this, [this]() { KdenliveSettings::setSelected_template(m_view.template_list->comboBox()->currentText()); });
    templateChanged();
}

QString TitleTemplateDialog::selectedTemplate() const
{
    const auto *combo = m_view.template_list->comboBox();
    // Editing a custom path can leave the old item's index selected.
    const QString path = combo->currentData().toString();
    if (!path.isEmpty() && combo->currentText() == combo->itemText(combo->currentIndex())) {
        return path;
    }
    return m_view.template_list->url().toLocalFile();
}

QString TitleTemplateDialog::selectedText() const
{
    return m_view.description->toPlainText();
}

void TitleTemplateDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    m_previewTimer.start();
}

void TitleTemplateDialog::templateChanged()
{
    m_checkedTemplate.clear();
    m_view.preview->setText(i18n("No Preview"));
    m_view.errorMessage->hide();
    m_view.buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
    m_previewTimer.start();
}

void TitleTemplateDialog::updatePreview()
{
    const QString path = selectedTemplate();
    if (path.isEmpty()) {
        return;
    }
    if (path != m_checkedTemplate) {
        QFile file(path);
        const QString name = QFileInfo(path).fileName().toHtmlEscaped();
        if (!QFileInfo(path).isFile() || !file.open(QFile::ReadOnly | QFile::Text)) {
            m_view.errorMessage->setText(i18n("Cannot read file %1.", name));
            m_view.errorMessage->show();
            return;
        }
        if (file.size() < 120000 && !file.readAll().contains("%s")) {
            m_view.errorMessage->setText(i18n("Template %1 does not contain the <b>%s</b> keyword required to replace the text.", name));
            m_view.errorMessage->show();
        }
        m_checkedTemplate = path;
        m_view.buttonBox->button(QDialogButtonBox::Ok)->setEnabled(true);
    }
    const QMap<QString, QString> params{{QStringLiteral("templatetext"), selectedText()}};
    const QPixmap pix = KThumb::getImageWithParams(QUrl::fromLocalFile(path), params, qBound(1, m_view.preview->width(), 1280));
    if (pix.isNull()) {
        m_view.preview->setText(i18n("No Preview"));
    } else {
        m_view.preview->setPixmap(pix.scaled(m_view.preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}
