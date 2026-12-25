/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "renderjoblist.h"
#include "style/vernastyle.h"

#include <KLocalizedString>
#include <KMessageBox>
#include <KSqueezedTextLabel>

#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

namespace {
/** More exports can be reached by scrolling */
constexpr int VisibleRows = 3;
constexpr int Spacing = 6;
} // namespace

class RenderJobRow : public QWidget
{
public:
    explicit RenderJobRow(QWidget *parent)
        : QWidget(parent)
        , m_name(new KSqueezedTextLabel(this))
        , m_status(new KSqueezedTextLabel(this))
        , m_progress(new QProgressBar(this))
        , m_buttons(new QHBoxLayout)
    {
        m_name->setTextElideMode(Qt::ElideMiddle);
        m_status->setTextElideMode(Qt::ElideRight);
        for (QLabel *label : {m_name, m_status}) {
            // Long names must not make the panel wider
            label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        }
        QPalette colors = palette();
        colors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(colors));
        m_status->setPalette(colors);
        m_progress->setTextVisible(false);
        m_progress->setFixedHeight(4);
        m_buttons->setSpacing(0);

        auto *texts = new QVBoxLayout;
        texts->setSpacing(3);
        texts->addWidget(m_name);
        texts->addWidget(m_progress);
        texts->addWidget(m_status);
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(10, 7, 6, 7);
        layout->setSpacing(6);
        layout->addLayout(texts, 1);
        layout->addLayout(m_buttons);
    }

    void update(const RenderQueue::Job &job)
    {
        using Status = RenderQueue::Status;
        m_name->setText(QFileInfo(job.file).fileName());
        m_name->setToolTip(job.file);
        m_progress->setVisible(job.isRunning());
        m_progress->setRange(0, job.status == Status::Starting ? 0 : 100);
        m_progress->setValue(job.progress);
        switch (job.status) {
        case Status::Waiting:
            m_status->setText(i18n("Waiting"));
            break;
        case Status::Starting:
            m_status->setText(i18n("Starting…"));
            break;
        case Status::Running: {
            const qint64 remaining = job.remainingSeconds();
            m_status->setText(remaining < 0 ? i18nc("progress in percent", "%1%", job.progress)
                                            : i18nc("progress in percent and remaining time", "%1% · %2 left", job.progress, RenderQueue::durationText(remaining)));
            break;
        }
        case Status::Finished:
            m_status->setText(i18nc("%1 is a time", "Finished in %1", RenderQueue::durationText(job.seconds)));
            break;
        case Status::Failed:
            m_status->setText(i18n("The export failed"));
            break;
        case Status::Aborted:
            m_status->setText(i18n("Canceled"));
            break;
        }
    }

    void clearButtons()
    {
        while (QLayoutItem *item = m_buttons->takeAt(0)) {
            // One of them can be the reason for this
            item->widget()->hide();
            item->widget()->deleteLater();
            delete item;
        }
    }

    void addButton(const QString &icon, const QString &toolTip, const std::function<void()> &action)
    {
        auto *button = new QToolButton(this);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::TabFocus);
        button->setIcon(QIcon::fromTheme(icon));
        button->setToolTip(toolTip);
        button->setAccessibleName(toolTip);
        QObject::connect(button, &QToolButton::clicked, this, action);
        m_buttons->addWidget(button);
    }

    std::optional<RenderQueue::Status> shownStatus;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(VernaStyle::fieldColor(palette()));
        painter.drawRoundedRect(rect(), VernaStyle::CardRadius, VernaStyle::CardRadius);
    }

private:
    KSqueezedTextLabel *m_name;
    KSqueezedTextLabel *m_status;
    QProgressBar *m_progress;
    QHBoxLayout *m_buttons;
};

RenderJobList::RenderJobList(RenderQueue *queue, QWidget *parent)
    : QScrollArea(parent)
    , m_queue(queue)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *content = new QWidget(this);
    m_layout = new QVBoxLayout(content);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(Spacing);
    m_layout->addStretch(1);
    setWidget(content);

    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &RenderJobList::refresh);
    connect(m_queue, &RenderQueue::changed, this, &RenderJobList::refresh);
    connect(m_queue, &RenderQueue::progressChanged, this, &RenderJobList::refresh);
    connect(m_queue, &RenderQueue::runningChanged, this, [this](bool running) { running ? m_timer.start() : m_timer.stop(); });
    refresh();
}

void RenderJobList::refresh()
{
    using Status = RenderQueue::Status;
    const QList<RenderQueue::Job> &jobs = m_queue->jobs();
    const QList<int> shown = m_rows.keys();
    for (int id : shown) {
        if (std::none_of(jobs.cbegin(), jobs.cend(), [id](const RenderQueue::Job &job) { return job.id == id; })) {
            RenderJobRow *row = m_rows.take(id);
            row->hide();
            m_layout->removeWidget(row);
            row->deleteLater();
        }
    }
    bool isNew = false;
    for (const RenderQueue::Job &job : jobs) {
        RenderJobRow *&row = m_rows[job.id];
        if (!row) {
            row = new RenderJobRow(widget());
            m_layout->insertWidget(0, row);
            row->show();
            isNew = true;
        }
        row->update(job);
        if (row->shownStatus && (*row->shownStatus == job.status || (job.isRunning() && *row->shownStatus == Status::Starting))) {
            // The same buttons, keep them while the mouse is there
            continue;
        }
        row->shownStatus = job.status;
        row->clearButtons();
        const int id = job.id;
        const QString file = job.file;
        if (job.isPending()) {
            row->addButton(QStringLiteral("dialog-cancel"), i18nc("@info:tooltip", "Cancel"), [this, id]() { m_queue->abort(id); });
            continue;
        }
        if (job.status == Status::Finished) {
            row->addButton(QStringLiteral("media-playback-start"), i18n("Play"), [this, file]() { Q_EMIT playRequested(file); });
            row->addButton(QStringLiteral("folder-open"), i18n("Show in Folder"), [this, file]() { Q_EMIT showFolderRequested(file); });
            row->addButton(QStringLiteral("list-add"), i18n("Add to Project"), [this, file]() { Q_EMIT addToProjectRequested(file); });
        } else if (job.status == Status::Failed) {
            row->addButton(QStringLiteral("help-about"), i18n("What happened?"), [this, id]() { showError(id); });
        }
        row->addButton(QStringLiteral("edit-delete-remove"), i18n("Remove from the list, the file stays"), [this, id]() { m_queue->remove(id); });
    }
    // The current one is at the top, then those that wait, and then what was finished last
    QList<int> order;
    for (const RenderQueue::Job &job : jobs) {
        if (job.isPending()) {
            order << job.id;
        }
    }
    for (auto job = jobs.crbegin(); job != jobs.crend(); ++job) {
        if (!job->isPending()) {
            order << job->id;
        }
    }
    for (int i = 0; i < order.size(); i++) {
        RenderJobRow *row = m_rows.value(order.at(i));
        if (m_layout->indexOf(row) != i) {
            m_layout->removeWidget(row);
            m_layout->insertWidget(i, row);
        }
    }
    updateHeight();
    if (isNew) {
        ensureVisible(0, 0);
    }
}

void RenderJobList::updateHeight()
{
    int height = 0;
    int count = 0;
    for (int i = 0; i < m_layout->count() && count < VisibleRows; i++) {
        if (QWidget *row = m_layout->itemAt(i)->widget()) {
            height += row->sizeHint().height() + (count > 0 ? Spacing : 0);
            count++;
        }
    }
    setFixedHeight(height);
    setVisible(count > 0);
}

void RenderJobList::showError(int id)
{
    const QList<RenderQueue::Job> &jobs = m_queue->jobs();
    const auto job = std::find_if(jobs.cbegin(), jobs.cend(), [id](const RenderQueue::Job &other) { return other.id == id; });
    if (job == jobs.cend()) {
        return;
    }
    KMessageBox::detailedError(window(), i18n("The file <b>%1</b> could not be exported. Choose another file type or restart the program, and try again.", job->file),
                               job->error.isEmpty() ? i18n("There is no more information") : job->error);
}
