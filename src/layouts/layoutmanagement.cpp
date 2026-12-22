/*
SPDX-FileCopyrightText: 2012 Jean-Baptiste Mardelle <jb@kdenlive.org>
SPDX-FileCopyrightText: 2014 Till Theato <root@ttill.de>
SPDX-FileCopyrightText: 2020 Julius Künzel <julius.kuenzel@kde.org>
SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kdenlive_debug.h"
#include "layouts/layoutmanagement.h"
#include "core.h"
#include "doc/kdenlivedoc.h"
#include "kdenlivesettings.h"
#include "layouts/layoutmanagerdialog.h"
#include "layouts/layoutswitcher.h"
#include "layouts/workspaceshell.h"
#include "mainwindow.h"

#include <KMessageBox>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFrame>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QVBoxLayout>

#include <KColorScheme>
#include <KConfigGroup>
#include <KIconEffect>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KToolBar>
#include <KXMLGUIFactory>

LayoutManagement::LayoutManagement(QObject *parent)
    : QObject(parent)
{
    // Initialize layout categories in KDE action framework
    m_layoutCategory = new KActionCategory(i18n("Layouts"), pCore->window()->actionCollection());
    m_loadLayout = new KSelectAction(i18n("Load Layout"), pCore->window()->actionCollection());
    pCore->window()->actionCollection()->setShortcutsConfigurable(m_loadLayout, false);

    // Required to enable user to add the load layout action to toolbar
    m_layoutCategory->addAction(QStringLiteral("load_layouts"), m_loadLayout);
    connect(m_loadLayout, &KSelectAction::actionTriggered, this,
            static_cast<void (LayoutManagement::*)(QAction *)>(&LayoutManagement::slotLoadLayoutFromAction));

    QAction *saveLayout = new QAction(i18n("Save Layout…"), pCore->window()->actionCollection());
    m_layoutCategory->addAction(QStringLiteral("save_layout"), saveLayout);
    connect(saveLayout, &QAction::triggered, this, &LayoutManagement::slotSaveLayout);

    QAction *manageLayout = new QAction(i18n("Manage Layouts…"), pCore->window()->actionCollection());
    m_layoutCategory->addAction(QStringLiteral("manage_layout"), manageLayout);
    connect(manageLayout, &QAction::triggered, this, &LayoutManagement::slotManageLayouts);

    // Create 9 layout actions
    for (int i = 1; i < 10; i++) {
        QAction *load = new QAction(QIcon(), QString(), this);
        m_layoutActions << m_layoutCategory->addAction("load_layout" + QString::number(i), load);
    }

    // Create layout switcher for the menu bar
    MainWindow *main = pCore->window();
    m_container = new QWidget(main);
    m_layoutSwitcher = new LayoutSwitcher(m_container);

    auto *l1 = new QHBoxLayout;
    l1->addStretch();
    // space between the corner widget and the menu bar
    l1->setContentsMargins(6, 0, 0, 0);
    // space between the autosave label and the layout switcher
    l1->setSpacing(0);

    // Create separate containers for autosave label and layout switcher so we can apply different background colors
    m_autosaveContainer = new QWidget(m_container);
    m_autosaveContainer->setAutoFillBackground(false);
    m_switcherContainer = new QWidget(m_container);
    m_switcherContainer->setAutoFillBackground(true);

    auto *autosaveLayout = new QHBoxLayout(m_autosaveContainer);
    autosaveLayout->setContentsMargins(4, 0, 4, 0);
    autosaveLayout->setSpacing(0);

    auto *switcherLayout = new QHBoxLayout(m_switcherContainer);
    switcherLayout->setContentsMargins(0, 0, 0, 0);
    switcherLayout->setSpacing(0);

    // TODO: This autosave label & timer is not about autosaving layouts but the current project. Need to find a better location for this.
    m_autosaveLabel = new QLabel(QString(), m_autosaveContainer);
    m_autosaveLabel->setToolTip(i18n("Auto Save"));
    int iconSize = main->style()->pixelMetric(QStyle::PM_SmallIconSize);
    m_autosaveLabel->setFixedSize(iconSize, iconSize);
    m_autosaveLabel->setScaledContents(true);
    updateAutosaveIcon();
    m_autosaveLabel->hide(); // Initially hidden

    // Set fixed width for autosave container to prevent switcher from moving when icon is shown/hidden (8px for content margins)
    m_autosaveContainer->setFixedWidth(iconSize + 8);

    autosaveLayout->addWidget(m_autosaveLabel);
    switcherLayout->addWidget(m_layoutSwitcher);

    l1->addWidget(m_autosaveContainer);
    l1->addWidget(m_switcherContainer);
    m_container->setLayout(l1);

    slotUpdatePalette();
    connect(pCore.get(), &Core::updatePalette, this, &LayoutManagement::slotUpdatePalette);
    // TODO: Setting up right corner of the menu bar should also probably sit elsewhere. Wouldn't expect to find this in the layout management class.
    main->menuBar()->setCornerWidget(m_container, Qt::TopRightCorner);

    m_autosaveDisplayTimer.setInterval(2000);
    m_autosaveDisplayTimer.setSingleShot(true);
    connect(&m_autosaveDisplayTimer, &QTimer::timeout, this, &LayoutManagement::hideAutoSave);
    connect(pCore.get(), &Core::startAutoSave, this, &LayoutManagement::startAutoSave);

    // Load layouts and initialize UI
    setupWorkspaces();
    initializeLayouts();
}

void LayoutManagement::setupWorkspaces()
{
    WorkspaceShell *shell = pCore->window()->workspaceShell();
    auto *selectWorkspace = new KSelectAction(i18nc("@title:menu", "Workspace"), pCore->window()->actionCollection());
    pCore->window()->actionCollection()->setShortcutsConfigurable(selectWorkspace, false);
    m_layoutCategory->addAction(QStringLiteral("workspaces"), selectWorkspace);

    QList<QPair<QString, QString>> tabs;
    for (const auto &workspace : shell->workspaces()) {
        tabs.append(qMakePair(workspace.id, workspace.label));
        auto *action = new QAction(workspace.label, this);
        action->setCheckable(true);
        action->setChecked(workspace.id == shell->currentWorkspace());
        m_layoutCategory->addAction(QStringLiteral("workspace_") + workspace.id, action);
        selectWorkspace->addAction(action);
        connect(action, &QAction::triggered, shell, [shell, id = workspace.id]() { shell->setWorkspace(id); });
        connect(shell, &WorkspaceShell::workspaceChanged, action, [action, id = workspace.id](const QString &current) { action->setChecked(id == current); });
    }
    m_layoutSwitcher->setLayouts(tabs, shell->currentWorkspace());
    connect(m_layoutSwitcher, &LayoutSwitcher::layoutSelected, shell, &WorkspaceShell::setWorkspace);
    connect(shell, &WorkspaceShell::workspaceChanged, m_layoutSwitcher, &LayoutSwitcher::setCurrentLayout);
    connect(shell, &WorkspaceShell::managedChanged, this, [this](bool managed) {
        if (managed) {
            m_currentLayoutId.clear();
        }
    });

    auto *reset = new QAction(QIcon::fromTheme(QStringLiteral("view-restore")), i18nc("@action", "Reset Panels"), this);
    m_layoutCategory->addAction(QStringLiteral("reset_panels"), reset);
    connect(reset, &QAction::triggered, shell, [shell]() {
        shell->resetArrangement(true);
        shell->setLocked(true);
        Q_EMIT pCore->hideBars(pCore->titleBarsHidden());
    });
}

void LayoutManagement::startAutoSave()
{
    m_autosaveContainer->setAutoFillBackground(true);
    m_autosaveLabel->show();
    m_autosaveDisplayTimer.start();
}

void LayoutManagement::hideAutoSave()
{
    m_autosaveLabel->hide();
    m_autosaveContainer->setAutoFillBackground(false);
}

void LayoutManagement::initializeLayouts()
{
    if (m_loadLayout == nullptr) {
        return;
    }

    MainWindow *main = pCore->window();

    // Load layouts from config
    m_layoutCollection.loadLayouts();

    const QList<LayoutInfo> allLayouts = m_layoutCollection.getAllLayouts();

    // Clear and recreate the menu actions
    m_loadLayout->removeAllActions();

    // Set up actions
    for (int i = 0; i < allLayouts.count(); i++) {
        const LayoutInfo &layout = allLayouts.at(i);
        QAction *load = nullptr;

        if (i >= m_layoutActions.count()) {
            load = new QAction(QIcon(), QString(), this);
            m_layoutActions << m_layoutCategory->addAction("load_layout" + QString::number(i + 1), load);
        } else {
            load = m_layoutActions.at(i);
        }

        if (layout.internalId.isEmpty()) {
            load->setText(QString());
            load->setIcon(QIcon());
        } else {
            load->setText(i18n("Layout %1: %2", i + 1, layout.displayName));
        }

        load->setData(layout.internalId);

        if (!layout.internalId.isEmpty()) {
            load->setEnabled(true);
            m_loadLayout->addAction(load);
        } else {
            load->setEnabled(false);
        }
    }

    // Required to trigger a refresh of the container buttons
    main->menuBar()->resize(main->menuBar()->sizeHint());
}

void LayoutManagement::slotLoadLayoutFromAction(QAction *action)
{
    if (!action) return;
    const QString layoutId = action->data().toString();
    if (layoutId.isEmpty()) return;
    slotLoadLayoutById(layoutId);
}

bool LayoutManagement::slotLoadLayoutById(const QString &layoutId)
{
    // Get the layout from our collection
    LayoutInfo layout = m_layoutCollection.getLayout(layoutId);
    return slotLoadLayout(layout);
}

bool LayoutManagement::slotLoadLayout(const LayoutInfo &layout)
{
    if (!layout.isValid()) {
        // Layout not found or has no data
        return false;
    }

    QString path = layout.path;
    if (path.isEmpty() || (pCore->isVertical() && !layout.verticalPath.isEmpty())) {
        path = layout.verticalPath;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || !pCore->window()->workspaceShell()->loadArrangement(file.readAll())) {
        pCore->displayBinMessage(i18n("The layout %1 could not be restored, should be removed and recreated.", layout.displayName), KMessageWidget::Warning);
        return false;
    }
    m_currentLayoutId = layout.internalId;
    if (pCore->titleBarsHidden()) {
        Q_EMIT pCore->hideBars(true);
    }
    return true;
}

void LayoutManagement::adjustLayoutToDar()
{
    if (!m_currentLayoutId.isEmpty()) {
        LayoutInfo lay = m_layoutCollection.getLayout(m_currentLayoutId);
        if (lay.isValid()) {
            if (lay.hasHorizontalData() && lay.hasVerticalData()) {
                slotLoadLayoutById(lay.internalId);
            }
        }
    }
}

void LayoutManagement::slotSaveLayout()
{
    // Get a suggested name for the layout
    QString saveName = m_layoutCollection.getTranslatedName(m_currentLayoutId);

    // Ask user for a name
    saveName = QInputDialog::getText(pCore->window(), i18nc("@title:window", "Save Layout"), i18n("Layout name:"), QLineEdit::Normal, saveName);
    if (saveName.isEmpty()) {
        return;
    }
    // Ensure the layout directory exists
    QDir layoutsFolder(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    layoutsFolder.mkdir(QStringLiteral("layouts"));
    if (!layoutsFolder.cd(QStringLiteral("layouts"))) {
        return;
    }
    LayoutInfo layout(saveName, saveName);
    // Get current window state
    QString fileName = saveName;
    if (pCore->isVertical()) {
        fileName.append(QStringLiteral("_vertical"));
    }
    fileName = layoutsFolder.absoluteFilePath(fileName + QStringLiteral(".json"));
    if (QFile::exists(fileName)) {
        if (KMessageBox::questionTwoActions(pCore->window(), i18n("The layout %1 already exists. Do you want to replace it?", saveName), {},
                                            KStandardGuiItem::overwrite(), KStandardGuiItem::cancel()) != KMessageBox::PrimaryAction) {
            return;
        }
    }
    KDDockWidgets::LayoutSaver dockLayout(KDDockWidgets::RestoreOption_RelativeToMainWindow);
    if (pCore->isVertical()) {
        layout.verticalPath = fileName;
    } else {
        layout.path = fileName;
    }
    const QByteArray layoutData = dockLayout.serializeLayout();
    QJsonParseError jsonError;
    QJsonDocument doc = QJsonDocument::fromJson(layoutData, &jsonError);
    QJsonArray info;
    QJsonObject kdenliveData;
    kdenliveData.insert(QLatin1String("displayName"), QJsonValue(saveName));
    kdenliveData.insert(QLatin1String("layoutVersion"), QJsonValue(1));
    kdenliveData.insert(QLatin1String("vertical"), QJsonValue(pCore->isVertical()));
    info.push_back(kdenliveData);
    bool ok;
    if (doc.isObject()) {
        QJsonObject updatedObject = doc.object();
        qCDebug(KDENLIVE_LOG) << "JSON INSERTED INFO: " << info.toVariantList();
        updatedObject.insert(QStringLiteral("kdenliveInfo"), info);
        QJsonDocument updatedDoc(updatedObject);
        QFile jsonFile(fileName);
        ok = jsonFile.open(QFile::WriteOnly);
        if (ok) {
            ok = jsonFile.write(updatedDoc.toJson());
            jsonFile.close();
        }
    } else {
        ok = false;
        qCDebug(KDENLIVE_LOG) << "JSON IS NOT AN OBJECT. IS ARRAY: " << doc.isArray();
    }
    if (!ok) {
        KMessageBox::error(QApplication::activeWindow(), i18n("Could not save layout to file: %1", fileName));
    }

    // Update UI if saved successfully
    m_currentLayoutId = layout.internalId;
    if (m_layoutCollection.hasLayout(layout.internalId)) {
        LayoutInfo currentLayout = m_layoutCollection.getLayout(layout.internalId);
        if (pCore->isVertical()) {
            currentLayout.verticalPath = fileName;
        } else {
            currentLayout.path = fileName;
        }
        m_layoutCollection.addLayout(currentLayout);
    } else {
        m_layoutCollection.addLayout(layout);
    }
    initializeLayouts();
}

void LayoutManagement::slotManageLayouts()
{
    LayoutManagerDialog dlg(pCore->window(), m_layoutCollection, m_currentLayoutId);
    dlg.exec();
    dlg.updateOrder();
    initializeLayouts();
}

void LayoutManagement::slotUpdatePalette()
{
    MainWindow *main = pCore->window();
    QPalette pal = m_switcherContainer->palette();
    KColorScheme scheme(main->palette().currentColorGroup(), KColorScheme::Button);
    QColor bg = scheme.background(KColorScheme::AlternateBackground).color();
    pal.setColor(QPalette::Active, QPalette::Button, bg);
    m_switcherContainer->setPalette(pal);

    pal = m_autosaveContainer->palette();
    // Create similar but more muted version of the same color
    QColor mutedBg = bg;
    mutedBg.setHsv(mutedBg.hue(), qMax(0, mutedBg.saturation() - 30), qMin(255, mutedBg.value() + 20));
    pal.setColor(QPalette::Active, QPalette::Button, mutedBg);
    m_autosaveContainer->setPalette(pal);

    updateAutosaveIcon();
}

void LayoutManagement::updateAutosaveIcon()
{
    MainWindow *main = pCore->window();
    qreal dpr = main->devicePixelRatioF();
    int iconSize = main->style()->pixelMetric(QStyle::PM_SmallIconSize);

    QSize iconPxSize = QSize(iconSize, iconSize) * dpr;
    QIcon icon = QIcon::fromTheme(QStringLiteral("document-save"));
    QPixmap iconPixmap = icon.pixmap(iconPxSize);
    iconPixmap.setDevicePixelRatio(dpr);

    m_autosaveLabel->setPixmap(iconPixmap);
}
