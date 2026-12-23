/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "projectoverview.h"
#include "core.h"
#include "mainwindow.h"
#include "profiles/profilemodel.hpp"
#include "style/vernastyle.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

ProjectOverview::ProjectOverview(QWidget *parent)
    : QWidget(parent)
    , m_resolution(new QLabel(this))
    , m_frameRate(new QLabel(this))
    , m_length(new QLabel(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    auto *title = new QLabel(i18n("Project"), this);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->addRow(i18n("Resolution:"), m_resolution);
    form->addRow(i18n("Frame rate:"), m_frameRate);
    form->addRow(i18n("Length:"), m_length);
    layout->addLayout(form);

    auto *settings = new QPushButton(i18n("Project Settings…"), this);
    connect(settings, &QPushButton::clicked, this, [this]() {
        pCore->window()->actionCollection()->action(QStringLiteral("project_settings"))->trigger();
        refresh();
    });
    layout->addWidget(settings, 0, Qt::AlignLeft);

    auto *hint = new QLabel(i18n("Select a clip in the timeline to edit it."), this);
    hint->setWordWrap(true);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    hint->setPalette(hintColors);
    layout->addSpacing(8);
    layout->addWidget(hint);
    layout->addStretch();
}

void ProjectOverview::refresh()
{
    if (!pCore->currentDoc()) {
        return;
    }
    const QSize size = pCore->getCurrentFrameSize();
    m_resolution->setText(QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
    m_frameRate->setText(i18nc("@info frames per second", "%1 fps", QLocale().toString(pCore->getCurrentFps(), 'g', 4)));
    m_length->setText(pCore->timecode().getTimecodeFromFrames(pCore->projectDuration()));
}

void ProjectOverview::showEvent(QShowEvent *event)
{
    refresh();
    QWidget::showEvent(event);
}
