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
    The Color and Audio workspaces have their tools next to the timeline, so they remember another height for them.

    This is the "managed" arrangement. Once the user unlocks the panels and drags one somewhere else, the
    arrangement becomes custom: the shell stops placing panels and remembers one layout per workspace instead.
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
        /** The other side starts collapsed in a large window too, the tools below the monitor need the attention */
        bool onlyMainSide{false};
    };

    /** Below this window width, side panels are collapsed to icons and only one can be open at a time. */
    static constexpr int CompactWidth = 1500;
    /** Part of the height used by the timeline */
    static constexpr double DefaultTimelineRatio = 0.42;
    /** Part of the height used by the tools for colors, without and with the timeline above them */
    static constexpr double DefaultColorRatio = 0.5;
    static constexpr double DefaultColorTimelineRatio = 0.64;
    /** The timeline of the Audio workspace has high sound tracks, with the tools for sound below */
    static constexpr double DefaultAudioRatio = 0.7;

    explicit WorkspaceShell(KDDockWidgets::QtWidgets::MainWindow *docks, QWidget *parent = nullptr);
    ~WorkspaceShell() override;

    /** @brief Declare the docks that never move. The first monitor is the one side panels are attached to. */
    void setCenter(Dock *timeline, const QList<Dock *> &monitors);
    /** @brief Make a dock available in the rails. Its unique name is the panel id. */
    void addPanel(Dock *dock);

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
    /** @brief Last panel used on this side of the current workspace. */
    QString preferredPanel(Side side) const;
    QString panelKey(Side side) const;
    void place(Side side, const QString &id);
    void closeSide(Side side);
    void railClicked(const QString &id);
    void dockOpenChanged(const QString &id);
    /** @brief Switch to a custom arrangement if the user moved this dock out of its place. */
    void checkDetached(Dock *dock);
    /** @brief Remember the sizes chosen by the user. */
    void storeSizes();
    /** @brief Give the timeline and side panels their remembered size, the monitor gets the rest. */
    void applySizes();
    int sideWidth(Side side) const;
    /** @brief Called once the user is done resizing the window. */
    void windowResized();
    void updateRails();
    double &timelineRatio();
    /** @brief Open the most important side of the current workspace instead of the other one, if there is not enough room for both or it only needs that one. */
    void openMainSide();
    /** @brief Undo openMainSide() before switching to another workspace. */
    void closeMainSide();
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
    /** Panel displayed on each side, empty if collapsed */
    std::array<QString, 2> m_active;
    /** Sides to open again when the window gets wide enough */
    std::array<bool, 2> m_wideOpen{true, true};
    /** Width of the side panels, in a wide and in a compact window. 0 for the default width */
    std::array<std::array<int, 2>, 2> m_width{};
    /** Height of what is below the monitor: normally, for colors, for colors together with the timeline, and for sound */
    std::array<double, 4> m_timelineRatios{DefaultTimelineRatio, DefaultColorRatio, DefaultColorTimelineRatio, DefaultAudioRatio};
    bool m_timelineInColor{false};
    /** Last used panel by workspace and side */
    QMap<QString, QString> m_lastPanel;
    /** Custom arrangement of each workspace */
    QMap<QString, QByteArray> m_customLayouts;
    QTimer m_resizeTimer;
    QTimer m_storeTimer;
    int m_updating{0};
    /** Another part of the application opened or closed a panel, and it was not handled yet */
    bool m_disturbed{false};
    bool m_arranged{false};
    bool m_managed{true};
    bool m_locked{true};
    bool m_compact{false};
    /** The sides that were open before openMainSide() changed them */
    std::optional<std::array<bool, 2>> m_openBefore;
};
