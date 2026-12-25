/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QHash>
#include <QIcon>
#include <QList>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <array>
#include <optional>

#include <kddockwidgets/DockWidget.h>
#include <kddockwidgets/MainWindow.h>

class TopBar;
class WorkspaceRail;

/** @class WorkspaceShell
    @brief Arranges the panels of the main window around the monitor and the timeline.

    The monitor and the timeline never move. Each workspace (Edit, Color, Audio, Export) only decides which panels
    are offered on the left and on the right of the monitor. Each side shows one panel at a time, chosen from the
    icon rail at the edge of the window. When the window is narrow both sides start collapsed to their rail.
    A workspace can also have its own tools, between the monitor and the panel on the right. They are not in the rail.

    This is the "managed" arrangement. Once the user unlocks the panels and drags one somewhere else, the
    arrangement becomes custom: the shell stops placing panels and remembers one layout per workspace instead.
    While the panels are locked, one that gets loose is put back in its place.
 */
class WorkspaceShell : public QWidget
{
    Q_OBJECT

public:
    using Dock = KDDockWidgets::QtWidgets::DockWidget;
    enum Side { Left = 0, Right = 1 };

    struct Workspace
    {
        QString id;
        QString label;
        /** Panel ids, the first one available is shown by default */
        QStringList left;
        QStringList right;
        /** Side that is also opened in a small window, because the workspace is not useful without it */
        std::optional<Side> mainSide;
        /** Never open both sides, not even in a large window. The main one comes back when the other one is closed. */
        bool onlyMainSide{false};
        /** The timeline is replaced by something low, which leaves enough space for both sides. They are always open at first. */
        bool withoutTimeline{false};
    };

    /** Below this window width, side panels are collapsed to icons and only one can be open at a time. */
    static constexpr int CompactWidth = 1500;
    /** Part of the height used by the timeline */
    static constexpr double DefaultTimelineRatio = 0.42;
    /** Part of the height used by the tools for colors, without and with the timeline above them */
    static constexpr double DefaultColorRatio = 0.5;
    static constexpr double DefaultColorTimelineRatio = 0.64;
    /** The timeline of the Audio workspace has high sound tracks */
    static constexpr double DefaultAudioRatio = 0.58;
    /** Part of the width used by the tools next to the monitor */
    static constexpr double DefaultToolsRatio = 0.46;

    explicit WorkspaceShell(KDDockWidgets::QtWidgets::MainWindow *docks, QWidget *parent = nullptr);
    ~WorkspaceShell() override;

    /** @brief Declare the docks that never move. The first monitor is the one side panels are attached to. */
    void setCenter(Dock *timeline, const QList<Dock *> &monitors);
    /** @brief Make a dock available in the rails. Its unique name is the panel id. */
    void addPanel(Dock *dock);
    /** @brief Show this dock between the monitor and the panel on the right, only in one workspace. */
    void addTools(const QString &workspace, Dock *dock);

    /** @brief The bar above the panels. */
    TopBar *topBar() const;
    const QList<Workspace> &workspaces() const;
    QString currentWorkspace() const;
    /** @brief The panel displayed on a side, empty if that side is collapsed. */
    QString currentPanel(Side side) const;
    bool isCompact() const;
    /** @brief True once the first arrangement is in place. */
    bool isArranged() const;
    /** @brief False once the user has moved panels around. */
    bool isManaged() const;
    bool isLocked() const;
    /** @brief The Color workspace can show the timeline above its tools, which needs more height. */
    void setTimelineInColor(bool visible);

    /** @brief Leave the managed arrangement, keeping panels where they are. */
    void setCustom();
    /** @brief Use this layout, in the format of the docking library, as a custom arrangement.
        @return false if it cannot be restored, the managed arrangement stays in place in that case */
    bool loadArrangement(const QByteArray &layout);
    /** @brief Put the monitor, timeline and side panels in their managed place.
        @param defaultSizes also forget sizes and panels chosen by the user */
    void resetArrangement(bool defaultSizes = false);

    QMap<QString, QString> saveState();
    /** @brief Restore the arrangement from saveState() data, an empty state gives the default one. */
    void restoreState(const QMap<QString, QString> &state);

public Q_SLOTS:
    void setWorkspace(const QString &id);
    /** @brief Open a panel on its side of the monitor. */
    void showPanel(const QString &id);
    /** @brief Switch to a panel only if it is the main one of a side that is open, so that a collapsed side stays collapsed. */
    void preferPanel(const QString &id);
    void collapse(WorkspaceShell::Side side);
    void setLocked(bool locked);

Q_SIGNALS:
    /** @brief This is the current workspace now, but its panels are not in place yet.
        Whatever changes the minimum size of the timeline has to be done here. */
    void workspaceEntered(const QString &id);
    void workspaceChanged(const QString &id);
    void lockedChanged(bool locked);
    void managedChanged(bool managed);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Panel
    {
        QPointer<Dock> dock;
        QString label;
        QIcon icon;
        Side side;
        /** Only used to compare, the dock may be gone */
        QObject *object;
    };

    const Workspace &workspace() const;
    const QStringList &panelsOf(Side side) const;
    Side sideOf(const QString &id) const;
    Dock *dock(const QString &id) const;
    /** @brief The tools of the current workspace, if it has some. */
    Dock *tools() const;
    /** @brief The dock on this side can be attached to, nullptr if the monitor is not in the main window. */
    Dock *neighbour(Side side) const;
    void enterWorkspace(int index);
    /** @brief Last panel used on this side of the current workspace. */
    QString preferredPanel(Side side) const;
    QString panelKey(Side side) const;
    void place(Side side, const QString &id);
    void closeSide(Side side);
    /** @brief Open the tools of the current workspace and close the other ones. */
    void placeTools();
    /** @brief Open these sides and collapse the others, or only the main side if the current workspace wants that. */
    void openSides(std::array<bool, 2> open);
    /** @brief Show the main side again when there is nothing instead of it. */
    void openMainSideAgain();
    /** @brief Open a panel in a custom arrangement. */
    void openInCustom(const QString &id);
    /** @brief Remember which panels the user can see, their place is the right one in a custom arrangement. */
    void updatePlaced();
    /** @brief Put everything back in place, with the same panels. */
    void repairArrangement();
    void railClicked(const QString &id);
    void dockOpenChanged(const QString &id);
    /** @brief React to a dock that is not in its place any more. */
    void checkDetached(Dock *dock);
    /** @brief Remember the sizes chosen by the user. */
    void storeSizes();
    /** @brief Give the timeline and side panels their remembered size, the monitor gets the rest. */
    void applySizes();
    int sideWidth(Side side) const;
    int toolsWidth() const;
    /** @brief Remember the current sizes, only what the user changes from here on is stored. */
    void updateApplied();
    /** @brief Called once the user is done resizing the window. */
    void windowResized();
    void updateRails();
    double &timelineRatio();
    /** @brief The wanted height below the monitor. */
    int timelineHeight() const;
    /** @brief The sides that should be open the next time in a large window. */
    std::array<bool, 2> sidesToRemember() const;

    KDDockWidgets::QtWidgets::MainWindow *m_docks;
    TopBar *m_topBar;
    std::array<WorkspaceRail *, 2> m_rails;
    QList<Workspace> m_workspaces;
    int m_current{0};
    QHash<QString, Panel> m_panels;
    QStringList m_panelOrder;
    QPointer<Dock> m_timeline;
    QList<QPointer<Dock>> m_monitors;
    /** Tools by workspace */
    QHash<QString, QPointer<Dock>> m_tools;
    /** Panel displayed on each side, empty if collapsed */
    std::array<QString, 2> m_active;
    /** Sides to open again when the window gets wide enough */
    std::array<bool, 2> m_wideOpen{true, true};
    /** Width of the side panels, in a wide and in a compact window. 0 for the default width */
    std::array<std::array<int, 2>, 2> m_width{};
    double m_toolsRatio{DefaultToolsRatio};
    /** Height of what is below the monitor: normally, for colors, for colors together with the timeline, and for sound */
    std::array<double, 4> m_timelineRatios{DefaultTimelineRatio, DefaultColorRatio, DefaultColorTimelineRatio, DefaultAudioRatio};
    bool m_timelineInColor{false};
    /** Last used panel by workspace and side */
    QMap<QString, QString> m_lastPanel;
    /** Custom arrangement of each workspace */
    QMap<QString, QByteArray> m_customLayouts;
    /** Panels that already have a place in the custom arrangement */
    QSet<QString> m_placed;
    QTimer m_resizeTimer;
    QTimer m_storeTimer;
    int m_updating{0};
    struct Sizes
    {
        std::array<int, 2> sides{};
        int tools{0};
        int timeline{0};
    };
    /** Sizes given by applySizes(), they can differ from the wanted ones in a small window */
    Sizes m_applied;
    /** The user dragged a separator since the sizes were stored */
    bool m_resizedByUser{false};
    /** Another part of the application opened or closed a panel, and it was not handled yet */
    bool m_disturbed{false};
    bool m_arranged{false};
    bool m_managed{true};
    bool m_locked{true};
    bool m_compact{false};
    /** The sides to open again after leaving a workspace that only shows its main one */
    std::optional<std::array<bool, 2>> m_openBefore;
};
