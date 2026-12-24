/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "layouts/workspaceshell.h"
#include "layouts/topbar.h"
#include "layouts/workspacerail.h"
#include "style/vernastyle.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QPainter>
#include <QScopedValueRollback>
#include <QToolButton>
#include <QVBoxLayout>

#include <kddockwidgets/LayoutSaver.h>
#include <kddockwidgets/core/DockWidget.h>
#include <kddockwidgets/core/Separator.h>
#include <kddockwidgets/qtwidgets/views/Group.h>

namespace {
constexpr int MinimumSideWidth = 260;

/** Names of the saved heights, see WorkspaceShell::timelineRatio() */
const std::array<QString, 4> RatioKeys{QStringLiteral("timelineRatio"), QStringLiteral("colorRatio"), QStringLiteral("colorTimelineRatio"),
                                       QStringLiteral("audioTimelineRatio")};
/** Changes when the saved arrangement of an older version does not fit any more */
constexpr int StateVersion = 2;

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
        {QStringLiteral("export_presets"), {i18nc("@action:button Short panel name", "Targets"), QStringLiteral("view-list-details"), Left}},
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
KDDockWidgets::QtWidgets::Group *groupOf(QWidget *dock)
{
    for (QWidget *w = dock; w; w = w->parentWidget()) {
        if (auto *group = qobject_cast<KDDockWidgets::QtWidgets::Group *>(w)) {
            return group;
        }
    }
    return nullptr;
}

QSize groupSize(QWidget *dock)
{
    const QWidget *group = groupOf(dock);
    return group ? group->size() : dock->size();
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
        {QStringLiteral("export"),
         i18nc("@title:tab Workspace name", "Export"),
         {QStringLiteral("export_presets")},
         {QStringLiteral("export")},
         {},
         false,
         true},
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
    docks << m_tools.values();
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
            if (!d || !m_managed || !d->isOpen() || !d->isFloating()) {
                return;
            }
            if (m_locked) {
                repairArrangement();
            } else {
                setCustom();
            }
        },
        Qt::QueuedConnection);
}

void WorkspaceShell::repairArrangement()
{
    const std::array<QString, 2> active = m_active;
    const std::optional<std::array<bool, 2>> openBefore = m_openBefore;
    resetArrangement();
    for (Side side : {Left, Right}) {
        if (active[side].isEmpty()) {
            closeSide(side);
        } else {
            place(side, active[side]);
        }
    }
    m_openBefore = openBefore;
    updateRails();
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

void WorkspaceShell::addTools(const QString &workspace, Dock *dock)
{
    m_tools.insert(workspace, dock);
    dock->installEventFilter(this);
    connect(dock, &Dock::isFloatingChanged, this, [this, dock]() { checkDetached(dock); });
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

WorkspaceShell::Dock *WorkspaceShell::tools() const
{
    return m_tools.value(workspace().id).data();
}

WorkspaceShell::Dock *WorkspaceShell::neighbour(Side side) const
{
    Dock *toolDock = tools();
    if (side == Right && toolDock && toolDock->isOpen() && toolDock->dockWidget()->isInMainWindow()) {
        return toolDock;
    }
    Dock *monitor = m_monitors.isEmpty() ? nullptr : m_monitors.constFirst().data();
    return monitor && monitor->dockWidget()->isInMainWindow() ? monitor : nullptr;
}

QString WorkspaceShell::panelKey(Side side) const
{
    return workspace().id + (side == Left ? QStringLiteral(".left") : QStringLiteral(".right"));
}

QString WorkspaceShell::preferredPanel(Side side) const
{
    const QString last = m_lastPanel.value(panelKey(side));
    // Where only one side is open, it always starts with its main panel
    if (!workspace().onlyMainSide && dock(last) && sideOf(last) == side) {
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

int WorkspaceShell::toolsWidth() const
{
    return qRound(m_docks->width() * m_toolsRatio);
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

int WorkspaceShell::timelineHeight() const
{
    if (workspace().withoutTimeline) {
        // Only what it needs. The layout doesn't make it smaller than its minimum size.
        const KDDockWidgets::QtWidgets::Group *group = groupOf(m_timeline);
        return m_timeline->widget()->minimumSizeHint().height() + (group ? group->nonContentsHeight() : 0);
    }
    return qRound(m_docks->height() * const_cast<WorkspaceShell *>(this)->timelineRatio());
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
    if (!m_resizedByUser || !m_arranged || !m_managed || m_disturbed || m_updating > 0 || !isVisible() || m_resizeTimer.isActive()) {
        return;
    }
    m_resizedByUser = false;
    const Sizes applied = m_applied;
    updateApplied();
    for (Side side : {Left, Right}) {
        // Do not forget a larger width that only does not fit at the moment
        if (m_applied.sides[side] > 0 && qAbs(m_applied.sides[side] - applied.sides[side]) > 1) {
            m_width[m_compact ? 1 : 0][side] = m_applied.sides[side];
        }
    }
    if (m_docks->width() > 0 && m_applied.tools > 0 && qAbs(m_applied.tools - applied.tools) > 1) {
        m_toolsRatio = qBound(0.15, double(m_applied.tools) / m_docks->width(), 0.8);
    }
    if (!workspace().withoutTimeline && m_docks->height() > 0 && m_applied.timeline > 0 && qAbs(m_applied.timeline - applied.timeline) > 1) {
        timelineRatio() = qBound(0.15, double(m_applied.timeline) / m_docks->height(), 0.8);
    }
    if (workspace().withoutTimeline) {
        // More height would only be empty
        applySizes();
    }
}

void WorkspaceShell::updateApplied()
{
    const auto openSize = [](Dock *dock) { return dock && dock->isOpen() ? groupSize(dock) : QSize(); };
    for (Side side : {Left, Right}) {
        m_applied.sides[side] = openSize(dock(m_active[side])).width();
    }
    m_applied.tools = openSize(tools()).width();
    m_applied.timeline = openSize(m_timeline).height();
}

void WorkspaceShell::applySizes()
{
    if (!m_managed || !m_timeline || !m_timeline->dockWidget()->isInMainWindow() || m_monitors.isEmpty() || !m_monitors.constFirst()) {
        return;
    }
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    const auto minimumSize = [](const QWidget *w) { return w->minimumSizeHint().expandedTo(w->minimumSize()); };
    // The monitor gives or takes the space, but never gets smaller than its minimum size
    QWidget *monitor = m_monitors.constFirst();
    const QSize minimum = minimumSize(monitor);
    const int timelineGrowth = timelineHeight() - groupSize(m_timeline).height();
    m_timeline->dockWidget()->resizeInLayout(0, qMin(timelineGrowth, qMax(0, groupSize(monitor).height() - minimum.height())), 0, 0);

    struct Item
    {
        Dock *dock;
        int width;
        bool growsToLeft;
    };
    QList<Item> items;
    // The room shared by everything beside the timeline
    int available = groupSize(monitor).width() - minimum.width();
    const auto addItem = [&items, &available](Dock *d, int width, bool growsToLeft) {
        if (d && d->isOpen() && d->dockWidget()->isInMainWindow()) {
            items.append({d, width, growsToLeft});
            available += groupSize(d).width();
        }
    };
    addItem(dock(m_active[Left]), sideWidth(Left), false);
    addItem(dock(m_active[Right]), sideWidth(Right), true);
    // In a small window the tools get what the sides leave, but at least what they need
    addItem(tools(), toolsWidth(), true);
    for (qsizetype i = 0; i < items.size(); i++) {
        int others = 0;
        for (qsizetype j = i + 1; j < items.size(); j++) {
            others += minimumSize(items.at(j).dock).width();
        }
        items[i].width = qMin(items.at(i).width, qMax(minimumSize(items.at(i).dock).width(), available - others));
        available -= items.at(i).width;
    }
    // Make room first. The neighbour of a panel gets or loses the difference, which can be the tools.
    for (int step = 0; step < 3; step++) {
        for (const Item &item : std::as_const(items)) {
            const int growth = item.width - groupSize(item.dock).width();
            if (growth != 0 && (growth < 0 || step > 0)) {
                item.dock->dockWidget()->resizeInLayout(item.growsToLeft ? growth : 0, 0, item.growsToLeft ? 0 : growth, 0);
            }
        }
    }
    updateApplied();
}

bool WorkspaceShell::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize && m_updating == 0 && KDDockWidgets::Core::Separator::isResizing()) {
        m_resizedByUser = true;
        m_storeTimer.start();
    }
    return QWidget::eventFilter(watched, event);
}

void WorkspaceShell::place(Side side, const QString &id)
{
    Dock *target = dock(id);
    Dock *next = neighbour(side);
    if (!target || !next) {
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
        m_docks->addDockWidget(target, side == Left ? KDDockWidgets::Location_OnLeft : KDDockWidgets::Location_OnRight, next, option);
    }
    m_active[side] = id;
    applySizes();
}

void WorkspaceShell::placeTools()
{
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    Dock *current = tools();
    for (const auto &other : std::as_const(m_tools)) {
        if (other && other != current && other->isOpen()) {
            other->close();
        }
    }
    if (!current || current->isOpen()) {
        return;
    }
    if (Dock *monitor = neighbour(Left)) {
        KDDockWidgets::InitialOption option(KDDockWidgets::Size(toolsWidth(), 0));
        option.neighbourSqueezeStrategy = KDDockWidgets::NeighbourSqueezeStrategy::ImmediateNeighboursFirst;
        m_docks->addDockWidget(current, KDDockWidgets::Location_OnRight, monitor, option);
    } else {
        current->open();
    }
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
        m_toolsRatio = DefaultToolsRatio;
        m_wideOpen = {true, true};
        m_lastPanel.clear();
    }
    m_resizedByUser = false;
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
        for (const auto &t : std::as_const(m_tools)) {
            if (t) {
                t->close();
            }
        }
        m_timeline->close();
        m_active = {};
        m_docks->addDockWidget(monitor, KDDockWidgets::Location_OnTop);
        m_docks->addDockWidget(m_timeline, KDDockWidgets::Location_OnBottom, monitor,
                               KDDockWidgets::InitialOption(KDDockWidgets::Size(0, timelineHeight())));
        for (const auto &m : std::as_const(m_monitors)) {
            if (m && m != monitor) {
                monitor->addDockWidgetAsTab(m);
            }
        }
        monitor->setAsCurrentTab();
        placeTools();
        openSides(m_compact ? std::array<bool, 2>{} : m_wideOpen);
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
        updatePlaced();
        m_managed = false;
        m_active = {};
        m_openBefore.reset();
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
        if (restored) {
            // The layout can be from another workspace
            placeTools();
            updatePlaced();
        }
    }
    if (!restored && wasManaged) {
        resetArrangement();
    }
    updateRails();
    return restored;
}

void WorkspaceShell::enterWorkspace(int index)
{
    m_current = index;
    Q_EMIT workspaceEntered(workspace().id);
    // The new minimum size of the timeline has to be known before anything is arranged. Every widget around it remembers the old one.
    const QWidget *group = m_timeline ? groupOf(m_timeline) : nullptr;
    for (QWidget *w = group ? m_timeline->widget() : nullptr; w && w != group; w = w->parentWidget()) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        w->updateGeometry();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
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
        enterWorkspace(index);
        Q_EMIT workspaceChanged(id);
        return;
    }
    m_docks->setUpdatesEnabled(false);
    if (m_managed) {
        // The height below the monitor can belong to another workspace from now on
        storeSizes();
        QScopedValueRollback<int> guard(m_updating, m_updating + 1);
        // Collapsed sides stay collapsed, so that the monitor and timeline keep their exact size
        const std::array<bool, 2> open = m_openBefore.value_or(std::array<bool, 2>{!m_active[Left].isEmpty(), !m_active[Right].isEmpty()});
        enterWorkspace(index);
        placeTools();
        openSides(open);
        applySizes();
    } else {
        QScopedValueRollback<int> guard(m_updating, m_updating + 1);
        KDDockWidgets::LayoutSaver saver(KDDockWidgets::RestoreOption_RelativeToMainWindow);
        m_customLayouts.insert(workspace().id, saver.serializeLayout());
        enterWorkspace(index);
        const QByteArray layout = m_customLayouts.value(id);
        if (!layout.isEmpty()) {
            saver.restoreLayout(layout);
            placeTools();
            updatePlaced();
        } else {
            // First visit, start from the current arrangement
            placeTools();
            for (Side side : {Left, Right}) {
                openInCustom(preferredPanel(side));
            }
        }
    }
    m_docks->setUpdatesEnabled(true);
    updateRails();
    Q_EMIT workspaceChanged(id);
}

void WorkspaceShell::openSides(std::array<bool, 2> open)
{
    if (workspace().mainSide && (m_compact || workspace().onlyMainSide)) {
        m_openBefore = open;
        open = {};
        open[*workspace().mainSide] = true;
    } else if (workspace().withoutTimeline) {
        m_openBefore = open;
        open = {true, true};
    } else {
        m_openBefore.reset();
    }
    for (Side side : {Left, Right}) {
        if (!open[side] || preferredPanel(side).isEmpty()) {
            closeSide(side);
        }
    }
    for (Side side : {Left, Right}) {
        if (open[side]) {
            place(side, preferredPanel(side));
        }
    }
}

void WorkspaceShell::openMainSideAgain()
{
    if (workspace().onlyMainSide && workspace().mainSide && m_active[*workspace().mainSide].isEmpty()) {
        place(*workspace().mainSide, preferredPanel(*workspace().mainSide));
    }
}

std::array<bool, 2> WorkspaceShell::sidesToRemember() const
{
    // The other workspaces get back what this one collapsed
    return m_openBefore.value_or(std::array<bool, 2>{!m_active[Left].isEmpty(), !m_active[Right].isEmpty()});
}

void WorkspaceShell::updatePlaced()
{
    m_placed.clear();
    for (auto it = m_panels.cbegin(); it != m_panels.cend(); ++it) {
        if (it->dock && it->dock->isOpen()) {
            m_placed.insert(it.key());
        }
    }
}

void WorkspaceShell::openInCustom(const QString &id)
{
    Dock *target = dock(id);
    if (!target) {
        return;
    }
    if (m_placed.contains(id)) {
        target->open();
        target->setAsCurrentTab();
        return;
    }
    // The docking library only knows where it was when the application started, which can be anywhere
    QScopedValueRollback<int> guard(m_updating, m_updating + 1);
    const Side side = sideOf(id);
    Dock *next = neighbour(side);
    Dock *sameSide = nullptr;
    for (const QString &other : std::as_const(m_placed)) {
        Dock *d = other == id ? nullptr : dock(other);
        if (d && d->isOpen() && d->dockWidget()->isInMainWindow() && sideOf(other) == side) {
            sameSide = d;
        }
    }
    if (target->isOpen()) {
        target->close();
    }
    if (sameSide) {
        sameSide->addDockWidgetAsTab(target);
    } else {
        // Without the monitor, at the edge of the window
        m_docks->addDockWidget(target, side == Left ? KDDockWidgets::Location_OnLeft : KDDockWidgets::Location_OnRight, next,
                               KDDockWidgets::InitialOption(KDDockWidgets::Size(sideWidth(side), 0)));
    }
    target->setAsCurrentTab();
    m_placed.insert(id);
}

void WorkspaceShell::showPanel(const QString &id)
{
    Dock *d = dock(id);
    if (!d) {
        return;
    }
    if (!m_arranged) {
        d->open();
        d->setAsCurrentTab();
        return;
    }
    if (!m_managed) {
        openInCustom(id);
        updateRails();
        return;
    }
    const Side side = sideOf(id);
    storeSizes();
    m_docks->setUpdatesEnabled(false);
    if ((m_compact && !workspace().withoutTimeline) || workspace().onlyMainSide) {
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
    m_docks->setUpdatesEnabled(false);
    closeSide(side);
    if (side != workspace().mainSide) {
        openMainSideAgain();
    }
    m_docks->setUpdatesEnabled(true);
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
            if (side != workspace().mainSide) {
                openMainSideAgain();
            }
        }
        applySizes();
    } else if (d->isOpen() && !m_placed.contains(id)) {
        openInCustom(id);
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
        m_compact = compact;
        // The rails change the space available for the docks
        updateRails();
        layout()->activate();
        openSides(compact ? std::array<bool, 2>{} : m_wideOpen);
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
    state.insert(QStringLiteral("version"), QString::number(StateVersion));
    state.insert(QStringLiteral("workspace"), workspace().id);
    state.insert(QStringLiteral("managed"), QString::number(int(m_managed)));
    state.insert(QStringLiteral("locked"), QString::number(int(m_locked)));
    state.insert(QStringLiteral("leftOpen"), QString::number(int(m_wideOpen[Left])));
    state.insert(QStringLiteral("rightOpen"), QString::number(int(m_wideOpen[Right])));
    state.insert(QStringLiteral("leftWidth"), QString::number(m_width[0][Left]));
    state.insert(QStringLiteral("rightWidth"), QString::number(m_width[0][Right]));
    state.insert(QStringLiteral("toolsRatio"), QString::number(m_toolsRatio));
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
    // Older versions could save heights and custom arrangements that the user did not choose
    const bool isCurrent = state.value(QStringLiteral("version")).toInt() == StateVersion;
    m_wideOpen = {flag("leftOpen"), flag("rightOpen")};
    m_width[0] = {state.value(QStringLiteral("leftWidth")).toInt(), state.value(QStringLiteral("rightWidth")).toInt()};
    for (size_t i = 0; i < m_timelineRatios.size(); i++) {
        const double ratio = state.value(RatioKeys.at(i)).toDouble();
        if (isCurrent && ratio >= 0.15 && ratio <= 0.8) {
            m_timelineRatios[i] = ratio;
        }
    }
    const double toolsRatio = state.value(QStringLiteral("toolsRatio")).toDouble();
    if (toolsRatio >= 0.15 && toolsRatio <= 0.8) {
        m_toolsRatio = toolsRatio;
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
            m_lastPanel.insert(key, it.value());
        } else if (isCurrent && it.key().startsWith(layoutPrefix)) {
            m_customLayouts.insert(it.key().mid(layoutPrefix.size()), qUncompress(QByteArray::fromBase64(it.value().toLatin1())));
        }
    }
    setLocked(!isCurrent || flag("locked"));
    for (int i = 0; i < m_workspaces.size(); ++i) {
        if (i != m_current && m_workspaces.at(i).id == state.value(QStringLiteral("workspace"))) {
            enterWorkspace(i);
            Q_EMIT workspaceChanged(workspace().id);
            break;
        }
    }
    if (!isCurrent || flag("managed") || !loadArrangement(m_customLayouts.value(workspace().id))) {
        m_customLayouts.clear();
        resetArrangement();
    }
}
