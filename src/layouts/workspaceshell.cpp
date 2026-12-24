/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "layouts/workspaceshell.h"
#include "layouts/topbar.h"
#include "layouts/workspacerail.h"
#include "style/vernastyle.h"

#include <KLocalizedString>

#include <QHBoxLayout>
#include <QPainter>
#include <QScopedValueRollback>
#include <QToolButton>
#include <QVBoxLayout>

#include <kddockwidgets/LayoutSaver.h>
#include <kddockwidgets/core/DockWidget.h>
#include <kddockwidgets/core/DockWidget.h>
#include <kddockwidgets/qtwidgets/views/Group.h>

#include <utility>

namespace {
constexpr int MinimumSideWidth = 260;

/** Names of the saved heights, see WorkspaceShell::timelineRatio() */
const std::array<QString, 4> RatioKeys{QStringLiteral("timelineRatio"), QStringLiteral("colorRatio"), QStringLiteral("colorTimelineRatio"),
                                       QStringLiteral("audioRatio")};

struct PanelInfo
{
    QString label;
    QString icon;
    WorkspaceShell::Side side;
};

/** Short label, icon and default side of the known panels. */
PanelInfo panelInfo(const QString &id)
{
    const auto Left = WorkspaceShell::Left;
    const auto Right = WorkspaceShell::Right;
    static const QHash<QString, PanelInfo> infos = {
        {QStringLiteral("project_bin"), {i18nc("@action:button Short panel name", "Media"), QStringLiteral("folder-videos-symbolic"), Left}},
        {QStringLiteral("effect_list"), {i18nc("@action:button Short panel name", "Effects"), QStringLiteral("tools-wizard"), Left}},
        {QStringLiteral("transition_list"), {i18nc("@action:button Short panel name", "Transitions"), QStringLiteral("view-split-left-right"), Left}},
        {QStringLiteral("subtitles"), {i18nc("@action:button Short panel name", "Subtitles"), QStringLiteral("add-subtitle"), Left}},
        {QStringLiteral("library"), {i18nc("@action:button Short panel name", "Library"), QStringLiteral("folder-library-symbolic"), Left}},
        {QStringLiteral("media_browser"), {i18nc("@action:button Short panel name", "Files"), QStringLiteral("document-open-folder"), Left}},
        {QStringLiteral("onlineresources"), {i18nc("@action:button Short panel name", "Online"), QStringLiteral("internet-services"), Left}},
        {QStringLiteral("textedit"), {i18nc("@action:button Short panel name", "Speech"), QStringLiteral("draw-text"), Left}},
        {QStringLiteral("notes_widget"), {i18nc("@action:button Short panel name", "Notes"), QStringLiteral("document-edit"), Left}},
        {QStringLiteral("undo_history"), {i18nc("@action:button Short panel name", "History"), QStringLiteral("edit-undo-history"), Left}},
        {QStringLiteral("waveform"), {i18nc("@action:button Short panel name", "Waveform"), QStringLiteral("office-chart-line"), Left}},
        {QStringLiteral("rgb_parade"), {i18nc("@action:button Short panel name", "Parade"), QStringLiteral("office-chart-area"), Left}},
        {QStringLiteral("vectorscope"), {i18nc("@action:button Short panel name", "Vectors"), QStringLiteral("office-chart-polar"), Left}},
        {QStringLiteral("histogram"), {i18nc("@action:button Short panel name", "Histogram"), QStringLiteral("office-chart-bar"), Left}},
        {QStringLiteral("color_scopes"), {i18nc("@action:button Short panel name", "Scopes"), QStringLiteral("office-chart-line"), Left}},
        {QStringLiteral("audiospectrum"), {i18nc("@action:button Short panel name", "Spectrum"), QStringLiteral("view-media-equalizer"), Left}},
        {QStringLiteral("export_presets"), {i18nc("@action:button Short panel name", "Presets"), QStringLiteral("view-list-details"), Left}},
        {QStringLiteral("effect_stack"), {i18nc("@action:button Short panel name", "Settings"), QStringLiteral("adjustlevels"), Right}},
        {QStringLiteral("clip_properties"), {i18nc("@action:button Short panel name", "Clip"), QStringLiteral("documentinfo"), Right}},
        {QStringLiteral("mixer"), {i18nc("@action:button Short panel name", "Mixer"), QStringLiteral("player-volume"), Right}},
        {QStringLiteral("markers"), {i18nc("@action:button Short panel name", "Markers"), QStringLiteral("bookmarks"), Right}},
        {QStringLiteral("timeremap"), {i18nc("@action:button Short panel name", "Speed"), QStringLiteral("speedometer"), Right}},
        {QStringLiteral("export"), {i18nc("@action:button Short panel name", "Export"), QStringLiteral("document-export"), Right}},
    };
    if (!infos.contains(id) && id.startsWith(QLatin1String("project_bin"))) {
        // Secondary bins
        return infos.value(QStringLiteral("project_bin"));
    }
    return infos.value(id, {QString(), QStringLiteral("view-list-text"), Right});
}

/** The dock is inside a tab stack, itself inside the group that the layout resizes */
QSize groupSize(QWidget *dock)
{
    QWidget *w = dock;
    while (w && !qobject_cast<KDDockWidgets::QtWidgets::Group *>(w)) {
        w = w->parentWidget();
    }
    return w ? w->size() : dock->size();
}
} // namespace

WorkspaceShell::WorkspaceShell(KDDockWidgets::QtWidgets::MainWindow *docks, QWidget *parent)
    : QWidget(parent)
    , m_docks(docks)
    , m_topBar(new TopBar(this))
    , m_rails{new WorkspaceRail(Qt::LeftEdge, this), new WorkspaceRail(Qt::RightEdge, this)}
{
    m_workspaces = {
        {QStringLiteral("edit"),
         i18nc("@title:tab Workspace name", "Edit"),
         {QStringLiteral("project_bin"), QStringLiteral("effect_list"), QStringLiteral("transition_list"), QStringLiteral("subtitles"), QStringLiteral("library")},
         {QStringLiteral("effect_stack"), QStringLiteral("clip_properties"), QStringLiteral("markers")},
         {}},
        {QStringLiteral("color"),
         i18nc("@title:tab Workspace name", "Color"),
         {QStringLiteral("color_scopes"), QStringLiteral("effect_list")},
         {QStringLiteral("effect_stack"), QStringLiteral("clip_properties")},
         Left},
        {QStringLiteral("audio"),
         i18nc("@title:tab Workspace name", "Audio"),
         {QStringLiteral("project_bin"), QStringLiteral("effect_list"), QStringLiteral("audiospectrum")},
         {QStringLiteral("mixer"), QStringLiteral("effect_stack")},
         Right,
         true},
        {QStringLiteral("export"), i18nc("@title:tab Workspace name", "Export"), {QStringLiteral("export_presets")}, {QStringLiteral("export")}, Right},
    };

    auto *panels = new QHBoxLayout;
    panels->setContentsMargins(0, 0, 0, 0);
    panels->setSpacing(0);
    panels->addWidget(m_rails[Left]);
    panels->addWidget(m_docks, 1);
    panels->addWidget(m_rails[Right]);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, VernaStyle::CardGap);
    layout->setSpacing(0);
    layout->addWidget(m_topBar);
    layout->addLayout(panels, 1);

    for (WorkspaceRail *rail : m_rails) {
        connect(rail, &WorkspaceRail::clicked, this, &WorkspaceShell::railClicked);
    }

    QToolButton *lock = m_rails[Right]->addFooterButton();
    lock->setObjectName(QStringLiteral("rail_lock"));
    auto updateLock = [this, lock]() {
        lock->setIcon(QIcon::fromTheme(m_locked ? QStringLiteral("object-locked") : QStringLiteral("object-unlocked")));
        lock->setText(m_locked ? i18nc("@action:button Panels cannot be moved", "Locked") : i18nc("@action:button Panels can be moved", "Unlocked"));
        const QString toolTip = m_locked ? i18nc("@info:tooltip", "Unlock panels to move them") : i18nc("@info:tooltip", "Lock panels in place");
        lock->setToolTip(toolTip);
        lock->setAccessibleName(toolTip);
    };
    updateLock();
    connect(this, &WorkspaceShell::lockedChanged, lock, updateLock);
    connect(lock, &QToolButton::clicked, this, [this]() { setLocked(!m_locked); });

    // Do not rearrange panels continuously while the user is resizing the window
    m_resizeTimer.setSingleShot(true);
    m_resizeTimer.setInterval(120);
    connect(&m_resizeTimer, &QTimer::timeout, this, &WorkspaceShell::windowResized);
    m_storeTimer.setSingleShot(true);
    m_storeTimer.setInterval(150);
    connect(&m_storeTimer, &QTimer::timeout, this, &WorkspaceShell::storeSizes);
}

WorkspaceShell::~WorkspaceShell()
{
    // The docks are deleted later, together with the child widgets
    QList<QPointer<Dock>> docks = m_monitors;
    docks << m_timeline;
    for (const Panel &panel : std::as_const(m_panels)) {
        docks << panel.dock;
    }
    for (const auto &dock : std::as_const(docks)) {
        if (dock) {
            dock->removeEventFilter(this);
            disconnect(dock, nullptr, this, nullptr);
        }
    }
}

void WorkspaceShell::setCenter(Dock *timeline, const QList<Dock *> &monitors)
{
    m_timeline = timeline;
    m_monitors.clear();
    for (Dock *monitor : monitors) {
        m_monitors << monitor;
    }
    QList<Dock *> center = monitors;
    center << timeline;
    for (Dock *dock : std::as_const(center)) {
        dock->installEventFilter(this);
        connect(dock, &Dock::isFloatingChanged, this, [this, dock]() { checkDetached(dock); });
    }
}

void WorkspaceShell::checkDetached(Dock *dock)
{
    if (!m_arranged || !m_managed || m_updating > 0) {
        return;
    }
    // The signal is also emitted while a dock is being closed, so look at the final state
    QMetaObject::invokeMethod(
        this,
        [this, d = QPointer<Dock>(dock)]() {
            if (d && m_managed && d->isOpen() && d->isFloating()) {
                setCustom();
            }
        },
        Qt::QueuedConnection);
}

void WorkspaceShell::addPanel(Dock *dock)
{
    const QString id = dock->uniqueName();
    const PanelInfo info = panelInfo(id);
    const bool isSecondaryBin = id != QLatin1String("project_bin") && id.startsWith(QLatin1String("project_bin"));
    m_panels.insert(id, {dock, info.label.isEmpty() || isSecondaryBin ? dock->title() : info.label, QIcon::fromTheme(info.icon), info.side, dock});
    m_panelOrder.removeAll(id);
    m_panelOrder << id;

    dock->installEventFilter(this);
    connect(dock, &Dock::isOpenChanged, this, [this, id]() {
        if (m_updating == 0 && m_arranged) {
            // Sizes are not the ones chosen by the user until the dock is put in place
            m_disturbed = true;
            // Wait until the docking library is done before moving anything
            QMetaObject::invokeMethod(this, [this, id]() { dockOpenChanged(id); }, Qt::QueuedConnection);
        }
    });
    connect(dock, &Dock::isFloatingChanged, this, [this, id, dock]() {
        // Closed panels can float when they are reopened, they will be put back in place
        if (m_active[Left] == id || m_active[Right] == id) {
            checkDetached(dock);
        }
    });
    connect(dock, &QObject::destroyed, this, [this, id, removed = static_cast<QObject *>(dock)]() {
        const auto it = m_panels.constFind(id);
        if (it != m_panels.constEnd() && it->object != removed) {
            // Already replaced by another dock with the same name
            return;
        }
        m_panels.remove(id);
        m_panelOrder.removeAll(id);
        for (QString &active : m_active) {
            if (active == id) {
                active.clear();
            }
        }
        if (m_arranged) {
            applySizes();
        }
        updateRails();
    });
    if (m_arranged) {
        updateRails();
    }
}

TopBar *WorkspaceShell::topBar() const
{
    return m_topBar;
}

void WorkspaceShell::paintEvent(QPaintEvent *)
{
    // Visible behind the rounded corners of the panels
    QPainter p(this);
    p.fillRect(rect(), VernaStyle::canvasColor(palette()));
}

const QList<WorkspaceShell::Workspace> &WorkspaceShell::workspaces() const
{
    return m_workspaces;
}

const WorkspaceShell::Workspace &WorkspaceShell::workspace() const
{
    return m_workspaces.at(m_current);
}

QString WorkspaceShell::currentWorkspace() const
{
    return workspace().id;
}

QString WorkspaceShell::currentPanel(Side side) const
{
    return m_active[side];
}

bool WorkspaceShell::isCompact() const
{
    return m_compact;
}

bool WorkspaceShell::isArranged() const
{
    return m_arranged;
}

bool WorkspaceShell::isManaged() const
{
    return m_managed;
}

bool WorkspaceShell::isLocked() const
{
    return m_locked;
}

const QStringList &WorkspaceShell::panelsOf(Side side) const
{
    return side == Left ? workspace().left : workspace().right;
}

WorkspaceShell::Side WorkspaceShell::sideOf(const QString &id) const
{
    if (workspace().left.contains(id)) {
        return Left;
    }
    if (workspace().right.contains(id)) {
        return Right;
    }
    return m_panels.value(id).side;
}

WorkspaceShell::Dock *WorkspaceShell::dock(const QString &id) const
{
    const auto it = m_panels.constFind(id);
    return it == m_panels.constEnd() ? nullptr : it->dock.data();
}

QString WorkspaceShell::panelKey(Side side) const
{
    return workspace().id + (side == Left ? QStringLiteral(".left") : QStringLiteral(".right"));
}

QString WorkspaceShell::preferredPanel(Side side) const
{
    const QString last = m_lastPanel.value(panelKey(side));
    if (dock(last) && sideOf(last) == side) {
        return last;
    }
    for (const QString &id : panelsOf(side)) {
        if (dock(id)) {
            return id;
        }
    }
    return QString();
}

int WorkspaceShell::sideWidth(Side side) const
{
    // Never take more than about a third of the window from the monitor
    const int maximum = qMax(MinimumSideWidth, m_docks->width() * 36 / 100);
    const int stored = m_width[m_compact ? 1 : 0][side];
    const int wanted = stored > 0 ? stored : m_docks->width() * 22 / 100;
    return qBound(MinimumSideWidth, wanted, maximum);
}

double &WorkspaceShell::timelineRatio()
{
    if (workspace().id == QLatin1String("audio")) {
        return m_timelineRatios[3];
    }
    if (workspace().id != QLatin1String("color")) {
        return m_timelineRatios[0];
    }
    return m_timelineRatios[m_timelineInColor ? 2 : 1];
}

void WorkspaceShell::setTimelineInColor(bool visible)
{
    if (visible == m_timelineInColor) {
        return;
    }
    storeSizes();
    m_timelineInColor = visible;
    if (m_arranged) {
        applySizes();
    }
}

void WorkspaceShell::storeSizes()
{
    if (!m_arranged || !m_managed || m_disturbed || m_updating > 0 || !isVisible() || m_resizeTimer.isActive()) {
        return;
    }
    for (Side side : {Left, Right}) {
        Dock *active = dock(m_active[side]);
        if (active && active->isOpen()) {
            const int width = groupSize(active).width();
            // Do not forget a larger width that only does not fit at the moment
            if (width != sideWidth(side)) {
                m_width[m_compact ? 1 : 0][side] = width;
            }
        }
    }
    if (m_timeline && m_timeline->isOpen() && m_docks->height() > 0) {
        const int height = groupSize(m_timeline).height();
        double &ratio = timelineRatio();
        // Ignore rounding differences, they would add up
        if (qAbs(height - qRound(m_docks->height() * ratio)) > 1) {
            ratio = qBound(0.15, double(height) / m_docks->height(), 0.8);
        }
    }
}

void WorkspaceShell::applySizes()
{
    if (!m_managed || !m_timeline || !m_timeline->dockWidget()->isInMainWindow() || m_monitors.isEmpty() || !m_monitors.constFirst()) {
        return;
    }
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    // The monitor gives or takes the space, but never gets smaller than its minimum size
    QWidget *monitor = m_monitors.constFirst();
    const QSize minimum = monitor->minimumSizeHint().expandedTo(monitor->minimumSize());
    const QSize available = groupSize(monitor) - minimum;
    const int timelineGrowth = qRound(m_docks->height() * timelineRatio()) - groupSize(m_timeline).height();
    m_timeline->dockWidget()->resizeInLayout(0, qMin(timelineGrowth, qMax(0, available.height())), 0, 0);
    int availableWidth = qMax(0, available.width());
    for (Side side : {Left, Right}) {
        Dock *active = dock(m_active[side]);
        if (active && active->dockWidget()->isInMainWindow()) {
            const int growth = qMin(sideWidth(side) - groupSize(active).width(), availableWidth);
            availableWidth -= growth;
            active->dockWidget()->resizeInLayout(side == Right ? growth : 0, 0, side == Left ? growth : 0, 0);
        }
    }
}

bool WorkspaceShell::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize && m_updating == 0) {
        // Most likely the user dragging a separator
        m_storeTimer.start();
    }
    return QWidget::eventFilter(watched, event);
}

void WorkspaceShell::place(Side side, const QString &id)
{
    Dock *target = dock(id);
    Dock *monitor = m_monitors.isEmpty() ? nullptr : m_monitors.constFirst().data();
    if (!target || !monitor) {
        return;
    }
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    m_lastPanel.insert(panelKey(side), id);
    if (m_active[side] == id && target->isOpen()) {
        return;
    }
    const Side other = side == Left ? Right : Left;
    if (m_active[other] == id) {
        m_active[other].clear();
    }
    Dock *previous = dock(m_active[side]);
    if (previous == target || (previous && !previous->isOpen())) {
        previous = nullptr;
    }
    if (target->isOpen()) {
        // Opened by another part of the application at its last position
        target->close();
    }
    if (previous) {
        // Join the group before closing the previous panel, so that nothing around it moves
        previous->addDockWidgetAsTab(target);
        target->setAsCurrentTab();
        previous->close();
    } else {
        KDDockWidgets::InitialOption option(KDDockWidgets::Size(sideWidth(side), 0));
        // Take the space from the monitor only, not from the panel on the other side
        option.neighbourSqueezeStrategy = KDDockWidgets::NeighbourSqueezeStrategy::ImmediateNeighboursFirst;
        m_docks->addDockWidget(target, side == Left ? KDDockWidgets::Location_OnLeft : KDDockWidgets::Location_OnRight, monitor, option);
    }
    m_active[side] = id;
    applySizes();
}

void WorkspaceShell::closeSide(Side side)
{
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    if (Dock *active = dock(m_active[side])) {
        active->close();
    }
    m_active[side].clear();
    applySizes();
}

void WorkspaceShell::resetArrangement(bool defaultSizes)
{
    Dock *monitor = m_monitors.isEmpty() ? nullptr : m_monitors.constFirst().data();
    if (!m_timeline || !monitor) {
        return;
    }
    const bool wasCustom = !m_managed;
    if (wasCustom) {
        m_customLayouts.clear();
    }
    if (defaultSizes) {
        m_width = {};
        m_timelineRatios = {DefaultTimelineRatio, DefaultColorRatio, DefaultColorTimelineRatio, DefaultAudioRatio};
        m_wideOpen = {true, true};
        m_lastPanel.clear();
    }
    m_compact = width() < CompactWidth;
    m_docks->setUpdatesEnabled(false);
    {
        QScopedValueRollback<int> guard(m_updating, m_updating + 1);
        const QStringList ids = m_panelOrder;
        for (const QString &id : ids) {
            if (Dock *d = dock(id)) {
                d->close();
            }
        }
        for (const auto &m : std::as_const(m_monitors)) {
            if (m) {
                m->close();
            }
        }
        m_timeline->close();
        m_active = {};
        m_docks->addDockWidget(monitor, KDDockWidgets::Location_OnTop);
        const int timelineHeight = qRound(m_docks->height() * timelineRatio());
        m_docks->addDockWidget(m_timeline, KDDockWidgets::Location_OnBottom, monitor,
                               KDDockWidgets::InitialOption(KDDockWidgets::Size(0, timelineHeight)));
        for (const auto &m : std::as_const(m_monitors)) {
            if (m && m != monitor) {
                monitor->addDockWidgetAsTab(m);
            }
        }
        monitor->setAsCurrentTab();
        if (!m_compact) {
            for (Side side : {Left, Right}) {
                if (m_wideOpen[side]) {
                    place(side, preferredPanel(side));
                }
            }
        }
        m_openBefore.reset();
        openMainSide();
    }
    m_arranged = true;
    m_disturbed = false;
    m_managed = true;
    updateRails();
    layout()->activate();
    applySizes();
    m_docks->setUpdatesEnabled(true);
    if (wasCustom) {
        Q_EMIT managedChanged(true);
    }
    updateRails();
}

void WorkspaceShell::setCustom()
{
    m_arranged = true;
    if (m_managed) {
        m_managed = false;
        m_active = {};
        Q_EMIT managedChanged(false);
    }
    updateRails();
}

bool WorkspaceShell::loadArrangement(const QByteArray &layout)
{
    const bool wasManaged = m_managed;
    setCustom();
    bool restored = false;
    {
        QScopedValueRollback<int> guard(m_updating, m_updating + 1);
        KDDockWidgets::LayoutSaver saver(KDDockWidgets::RestoreOption_RelativeToMainWindow);
        restored = !layout.isEmpty() && saver.restoreLayout(layout);
    }
    if (!restored && wasManaged) {
        resetArrangement();
    }
    updateRails();
    return restored;
}

void WorkspaceShell::setWorkspace(const QString &id)
{
    int index = -1;
    for (int i = 0; i < m_workspaces.size(); ++i) {
        if (m_workspaces.at(i).id == id) {
            index = i;
        }
    }
    if (index < 0 || index == m_current) {
        return;
    }
    if (!m_arranged) {
        m_current = index;
        Q_EMIT workspaceChanged(id);
        return;
    }
    m_docks->setUpdatesEnabled(false);
    if (m_managed) {
        // The height below the monitor can belong to another workspace from now on
        storeSizes();
        closeMainSide();
        m_current = index;
        openMainSide();
        // Collapsed sides stay collapsed, so that the monitor and timeline keep their exact size
        for (Side side : {Left, Right}) {
            if (!m_active[side].isEmpty()) {
                const QString panel = preferredPanel(side);
                if (panel.isEmpty()) {
                    closeSide(side);
                } else {
                    place(side, panel);
                }
            }
        }
        applySizes();
    } else {
        QScopedValueRollback<int> guard(m_updating, m_updating + 1);
        KDDockWidgets::LayoutSaver saver(KDDockWidgets::RestoreOption_RelativeToMainWindow);
        m_customLayouts.insert(workspace().id, saver.serializeLayout());
        m_current = index;
        const QByteArray layout = m_customLayouts.value(id);
        if (!layout.isEmpty()) {
            saver.restoreLayout(layout);
        } else {
            // First visit, start from the current arrangement
            for (Side side : {Left, Right}) {
                if (Dock *d = dock(preferredPanel(side))) {
                    d->open();
                    d->setAsCurrentTab();
                }
            }
        }
    }
    m_docks->setUpdatesEnabled(true);
    updateRails();
    Q_EMIT workspaceChanged(id);
}

void WorkspaceShell::openMainSide()
{
    if (!workspace().mainSide || (!m_compact && !workspace().onlyMainSide)) {
        return;
    }
    const Side side = *workspace().mainSide;
    const Side other = side == Left ? Right : Left;
    if (!m_active[side].isEmpty() && m_active[other].isEmpty()) {
        return;
    }
    m_openBefore = {!m_active[Left].isEmpty(), !m_active[Right].isEmpty()};
    closeSide(other);
    place(side, preferredPanel(side));
}

void WorkspaceShell::closeMainSide()
{
    if (!m_openBefore) {
        return;
    }
    const Side side = *workspace().mainSide;
    const Side other = side == Left ? Right : Left;
    const std::array<bool, 2> openBefore = *std::exchange(m_openBefore, std::nullopt);
    if (!openBefore[side]) {
        closeSide(side);
    }
    if (openBefore[other] && m_active[other].isEmpty()) {
        place(other, preferredPanel(other));
    }
}

std::array<bool, 2> WorkspaceShell::sidesToRemember() const
{
    std::array<bool, 2> open{!m_active[Left].isEmpty(), !m_active[Right].isEmpty()};
    if (m_openBefore) {
        // The other workspaces get back what this one collapsed
        open[Left] = open[Left] || (*m_openBefore)[Left];
        open[Right] = open[Right] || (*m_openBefore)[Right];
    }
    return open;
}

void WorkspaceShell::showPanel(const QString &id)
{
    Dock *d = dock(id);
    if (!d) {
        return;
    }
    if (!m_managed || !m_arranged) {
        d->open();
        d->setAsCurrentTab();
        updateRails();
        return;
    }
    const Side side = sideOf(id);
    storeSizes();
    m_docks->setUpdatesEnabled(false);
    if (m_compact) {
        closeSide(side == Left ? Right : Left);
    }
    place(side, id);
    m_docks->setUpdatesEnabled(true);
    updateRails();
}

void WorkspaceShell::preferPanel(const QString &id)
{
    Dock *d = dock(id);
    if (!d) {
        return;
    }
    if (!m_managed) {
        d->setAsCurrentTab();
        return;
    }
    const Side side = sideOf(id);
    if (m_active[side].isEmpty()) {
        return;
    }
    // Only where this is the main panel. For example, do not replace the mixer when a clip is selected.
    for (const QString &main : panelsOf(side)) {
        if (dock(main)) {
            if (main == id) {
                showPanel(id);
            }
            return;
        }
    }
}

void WorkspaceShell::collapse(Side side)
{
    storeSizes();
    closeSide(side);
    updateRails();
}

void WorkspaceShell::railClicked(const QString &id)
{
    Dock *d = dock(id);
    if (!d) {
        return;
    }
    if (m_managed) {
        const Side side = sideOf(id);
        if (m_active[side] == id) {
            collapse(side);
        } else {
            showPanel(id);
        }
    } else if (d->isOpen() && d->isVisible()) {
        d->close();
        updateRails();
    } else {
        showPanel(id);
    }
}

void WorkspaceShell::dockOpenChanged(const QString &id)
{
    Dock *d = dock(id);
    if (!d) {
        return;
    }
    if (m_managed) {
        const Side side = sideOf(id);
        if (d->isOpen() && m_active[side] != id) {
            showPanel(id);
        } else if (!d->isOpen() && m_active[side] == id) {
            m_active[side].clear();
        }
        applySizes();
    }
    m_disturbed = false;
    updateRails();
}

void WorkspaceShell::setLocked(bool locked)
{
    if (locked != m_locked) {
        m_locked = locked;
        Q_EMIT lockedChanged(locked);
    }
}

void WorkspaceShell::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_arranged) {
        m_resizeTimer.start();
    }
}

void WorkspaceShell::windowResized()
{
    // Sizes changed because of the window, not because the user moved a separator
    m_storeTimer.stop();
    const bool compact = width() < CompactWidth;
    if (compact == m_compact) {
        // The docking library scales everything. Panels keep their size instead, only the monitor changes.
        applySizes();
        return;
    }
    if (m_managed) {
        m_docks->setUpdatesEnabled(false);
        if (compact) {
            m_wideOpen = sidesToRemember();
        }
        for (Side side : {Left, Right}) {
            closeSide(side);
        }
        m_openBefore.reset();
        m_compact = compact;
        // The rails change the space available for the docks
        updateRails();
        layout()->activate();
        for (Side side : {Left, Right}) {
            if (!compact && m_wideOpen[side]) {
                place(side, preferredPanel(side));
            }
        }
        openMainSide();
        m_docks->setUpdatesEnabled(true);
    }
    m_compact = compact;
    updateRails();
}

void WorkspaceShell::updateRails()
{
    if (!m_arranged) {
        return;
    }
    for (Side side : {Left, Right}) {
        QString current = m_active[side];
        QList<WorkspaceRail::Item> items;
        QList<WorkspaceRail::Item> others;
        auto item = [this](const QString &id) {
            const Panel panel = m_panels.value(id);
            return WorkspaceRail::Item{id, panel.label, panel.dock->title(), panel.icon};
        };
        for (const QString &id : panelsOf(side)) {
            if (Dock *d = dock(id)) {
                items << item(id);
                if (!m_managed && d->isOpen() && d->isVisible()) {
                    current = id;
                }
            }
        }
        for (const QString &id : std::as_const(m_panelOrder)) {
            if (!dock(id) || panelsOf(side).contains(id) || sideOf(id) != side) {
                continue;
            }
            if (id == m_active[side]) {
                // Keep a visible button to close it
                items << item(id);
            } else {
                others << item(id);
            }
        }
        m_rails[side]->setCompact(m_compact);
        m_rails[side]->setItems(items, others, current);
    }
}

QMap<QString, QString> WorkspaceShell::saveState()
{
    storeSizes();
    if (m_managed && !m_compact) {
        m_wideOpen = sidesToRemember();
    }
    QMap<QString, QString> state;
    state.insert(QStringLiteral("workspace"), workspace().id);
    state.insert(QStringLiteral("managed"), QString::number(int(m_managed)));
    state.insert(QStringLiteral("locked"), QString::number(int(m_locked)));
    state.insert(QStringLiteral("leftOpen"), QString::number(int(m_wideOpen[Left])));
    state.insert(QStringLiteral("rightOpen"), QString::number(int(m_wideOpen[Right])));
    state.insert(QStringLiteral("leftWidth"), QString::number(m_width[0][Left]));
    state.insert(QStringLiteral("rightWidth"), QString::number(m_width[0][Right]));
    for (size_t i = 0; i < m_timelineRatios.size(); i++) {
        state.insert(RatioKeys.at(i), QString::number(m_timelineRatios[i]));
    }
    for (auto it = m_lastPanel.cbegin(); it != m_lastPanel.cend(); ++it) {
        state.insert(QStringLiteral("panel.") + it.key(), it.value());
    }
    if (!m_managed) {
        KDDockWidgets::LayoutSaver saver(KDDockWidgets::RestoreOption_RelativeToMainWindow);
        m_customLayouts.insert(workspace().id, saver.serializeLayout());
        for (auto it = m_customLayouts.cbegin(); it != m_customLayouts.cend(); ++it) {
            state.insert(QStringLiteral("layout.") + it.key(), QString::fromLatin1(qCompress(it.value()).toBase64()));
        }
    }
    return state;
}

void WorkspaceShell::restoreState(const QMap<QString, QString> &state)
{
    auto flag = [&state](const char *key) { return state.value(QLatin1String(key), QStringLiteral("1")).toInt() != 0; };
    m_wideOpen = {flag("leftOpen"), flag("rightOpen")};
    m_width[0] = {state.value(QStringLiteral("leftWidth")).toInt(), state.value(QStringLiteral("rightWidth")).toInt()};
    for (size_t i = 0; i < m_timelineRatios.size(); i++) {
        const double ratio = state.value(RatioKeys.at(i)).toDouble();
        if (ratio >= 0.15 && ratio <= 0.8) {
            m_timelineRatios[i] = ratio;
        }
    }
    const QString panelPrefix = QStringLiteral("panel.");
    const QString layoutPrefix = QStringLiteral("layout.");
    m_customLayouts.clear();
    for (auto it = state.cbegin(); it != state.cend(); ++it) {
        if (it.key().startsWith(panelPrefix)) {
            const QString key = it.key().mid(panelPrefix.size());
            if (key == QLatin1String("color.left") && !state.contains(RatioKeys.at(1))) {
                // Saved before there was a panel for all scopes, which is the main one now
                continue;
            }
            if (key.startsWith(QLatin1String("audio.")) && !state.contains(RatioKeys.at(3))) {
                // Saved before the Audio workspace had its own tools
                continue;
            }
            m_lastPanel.insert(key, it.value());
        } else if (it.key().startsWith(layoutPrefix)) {
            m_customLayouts.insert(it.key().mid(layoutPrefix.size()), qUncompress(QByteArray::fromBase64(it.value().toLatin1())));
        }
    }
    setLocked(flag("locked"));
    for (int i = 0; i < m_workspaces.size(); ++i) {
        if (i != m_current && m_workspaces.at(i).id == state.value(QStringLiteral("workspace"))) {
            m_current = i;
            Q_EMIT workspaceChanged(workspace().id);
            break;
        }
    }
    if (flag("managed") || !loadArrangement(m_customLayouts.value(workspace().id))) {
        m_customLayouts.clear();
        resetArrangement();
    }
}
