/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "assetpanel.hpp"
#include "clipframe.h"
#include "clippanel.h"
#include "core.h"
#include "definitions.h"
#include "effects/effectsrepository.hpp"
#include "effects/effectstack/model/effectitemmodel.hpp"
#include "effects/effectstack/model/effectstackmodel.hpp"
#include "effects/effectstack/view/effectstackview.hpp"
#include "effects/effectstack/view/maskmanager.hpp"
#include "kdenlivesettings.h"
#include "projectoverview.h"
#include "model/assetparametermodel.hpp"
#include "monitor/monitor.h"
#include "style/vernastyle.h"
#include "titlepanel.h"
#include "transitions/transitionsrepository.hpp"
#include "transitions/view/mixstackview.hpp"
#include "transitions/view/transitionstackview.hpp"

#include "view/assetparameterview.hpp"

#include <KColorScheme>
#include <KColorUtils>
#include <KDualAction>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>
#include <KSqueezedTextLabel>
#include <QApplication>
#include <QComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabBar>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

enum ClipTab { SettingsTab, EffectsTab };

} // namespace

AssetPanel::AssetPanel(QWidget *parent)
    : QWidget(parent)
    , m_lay(new QVBoxLayout(this))
    , m_assetTitle(new KSqueezedTextLabel(this))
    , m_container(new QWidget(this))
    , m_transitionWidget(new TransitionStackView(this))
    , m_mixWidget(new MixStackView(this))
    , m_effectStackWidget(new EffectStackView(this))
    , m_maskManager(new MaskManager(this))
{
    auto *buttonToolbar = new QToolBar(this);
    m_buttonToolbar = buttonToolbar;
    m_titleAction = buttonToolbar->addWidget(m_assetTitle);
    int size = style()->pixelMetric(QStyle::PM_SmallIconSize);
    QSize iconSize(size, size);
    buttonToolbar->setIconSize(iconSize);
    // Edit composition button
    m_switchCompoButton = new QComboBox(this);
    m_switchCompoButton->setFrame(false);
    fillTransitionsList();
    connect(m_switchCompoButton, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, [&]() {
        if (m_transitionWidget->stackOwner().type == KdenliveObjectType::TimelineComposition) {
            Q_EMIT switchCurrentComposition(m_transitionWidget->stackOwner().itemId, m_switchCompoButton->currentData().toString());
        } else if (m_mixWidget->isVisible()) {
            Q_EMIT switchCurrentComposition(m_mixWidget->stackOwner().itemId, m_switchCompoButton->currentData().toString());
        }
    });
    m_switchCompoButton->setToolTip(i18n("Change composition type"));
    m_switchAction = buttonToolbar->addWidget(m_switchCompoButton);
    m_switchAction->setVisible(false);

    // spacer
    QWidget *empty = new QWidget();
    empty->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Maximum);
    buttonToolbar->addWidget(empty);

    m_applyEffectGroups = new QMenu(this);
    m_applyEffectGroups->setIcon(QIcon::fromTheme(QStringLiteral("link")));
    QAction *applyToSameOnly = new QAction(i18n("Apply only to effects with same value"), this);
    applyToSameOnly->setCheckable(true);
    applyToSameOnly->setChecked(KdenliveSettings::applyEffectParamsToGroupWithSameValue());
    connect(applyToSameOnly, &QAction::toggled, this, [](bool enabled) { KdenliveSettings::setApplyEffectParamsToGroupWithSameValue(enabled); });
    m_applyEffectGroups->addAction(applyToSameOnly);
    m_applyEffectGroups->menuAction()->setCheckable(true);
    m_applyEffectGroups->menuAction()->setToolTip(i18n("Apply effect change to all clips in the group…"));
    m_applyEffectGroups->menuAction()->setWhatsThis(
        xi18nc("@info:whatsthis", "When enabled and the clip is in a group, all clips in this group that have the same effect will see the parameters adjusted "
                                  "as well. Deleting an effect will delete it in all clips in the group."));
    buttonToolbar->addAction(m_applyEffectGroups->menuAction());
    m_applyEffectGroups->menuAction()->setChecked(KdenliveSettings::applyEffectParamsToGroup());
    connect(m_applyEffectGroups->menuAction(), &QAction::triggered, this, [this]() {
        KdenliveSettings::setApplyEffectParamsToGroup(m_applyEffectGroups->menuAction()->isChecked());
        Q_EMIT m_effectStackWidget->updateEffectsGroupesInstances();
    });
    m_applyEffectGroups->menuAction()->setVisible(false);

    m_showMaskPanel = new QAction(QIcon::fromTheme(QStringLiteral("path-mask-edit")), QString(), this);
    m_showMaskPanel->setToolTip(i18n("Manage object masks for this clip"));
    m_showMaskPanel->setCheckable(true);
    connect(pCore.get(), &Core::switchMaskPanel, this, [this](bool show) {
        m_showMaskPanel->setChecked(show);
        slotShowMaskPanel();
    });
    m_showMaskPanel->setWhatsThis(
        xi18nc("@info:whatsthis", "This shows the mask creation panel. Masks can be used for example to remove the background in a video."));
    connect(m_showMaskPanel, &QAction::triggered, this, &AssetPanel::slotShowMaskPanel);
    buttonToolbar->addAction(m_showMaskPanel);
    m_showMaskPanel->setVisible(false);

    m_saveEffectStack = new QAction(QIcon::fromTheme(QStringLiteral("document-save-all")), QString(), this);
    m_saveEffectStack->setToolTip(i18n("Save Effect Stack…"));
    m_saveEffectStack->setWhatsThis(xi18nc("@info:whatsthis", "Saves the entire effect stack as an XML file for use in other projects."));
    connect(m_saveEffectStack, &QAction::triggered, this, &AssetPanel::slotSaveStack);
    buttonToolbar->addAction(m_saveEffectStack);
    m_saveEffectStack->setVisible(false);

    m_splitButton = new KDualAction(i18n("Normal view"), i18n("Compare effect"), this);
    m_splitButton->setActiveIcon(QIcon::fromTheme(QStringLiteral("view-right-close")));
    m_splitButton->setInactiveIcon(QIcon::fromTheme(QStringLiteral("view-split-left-right")));
    m_splitButton->setCheckable(true);
    m_splitButton->setToolTip(i18n("Compare effect"));
    m_splitButton->setWhatsThis(xi18nc(
        "@info:whatsthis",
        "Turns on or off the split view in the project and/or clip monitor: on the left the clip with effect is shown, on the right the clip without effect."));
    m_splitButton->setVisible(false);
    connect(m_splitButton, &KDualAction::activeChangedByUser, this, &AssetPanel::processSplitEffect);
    buttonToolbar->addAction(m_splitButton);

    m_enableStackButton = new KDualAction(i18n("Effects disabled"), i18n("Effects enabled"), this);
    m_enableStackButton->setWhatsThis(
        xi18nc("@info:whatsthis",
               "Toggles the effect stack to be enabled or disabled. Useful to see the difference between original and edited or to speed up scrubbing."));
    m_enableStackButton->setInactiveIcon(QIcon::fromTheme(QStringLiteral("hint")));
    m_enableStackButton->setActiveIcon(QIcon::fromTheme(QStringLiteral("visibility")));
    connect(m_enableStackButton, &KDualAction::activeChangedByUser, this, &AssetPanel::enableStack);
    m_enableStackButton->setVisible(false);
    buttonToolbar->addAction(m_enableStackButton);
    m_compositionHelpLink = new QAction(QIcon::fromTheme(QStringLiteral("help-about-symbolic"), QIcon::fromTheme(QStringLiteral("help-about"))), QString(), this);
    m_compositionHelpLink->setToolTip(i18n("Open composition documentation in browser"));
    buttonToolbar->addAction(m_compositionHelpLink);
    connect(m_compositionHelpLink, &QAction::triggered, this, [this]() { m_transitionWidget->openCompositionHelp(); });
    m_compositionHelpLink->setVisible(false);
    m_timelineButton = new KDualAction(i18n("Display keyframes in timeline"), i18n("Hide keyframes in timeline"), this);
    m_timelineButton->setWhatsThis(xi18nc("@info:whatsthis", "Toggles the display of keyframes in the clip on the timeline"));
    m_timelineButton->setInactiveIcon(QIcon::fromTheme(QStringLiteral("keyframe-disable")));
    m_timelineButton->setActiveIcon(QIcon::fromTheme(QStringLiteral("keyframe")));
    m_timelineButton->setVisible(false);
    connect(m_timelineButton, &KDualAction::activeChangedByUser, this, &AssetPanel::showKeyframes);
    buttonToolbar->addAction(m_timelineButton);
    m_lay->addWidget(buttonToolbar);
    m_clipTabs = new QTabBar(this);
    m_clipTabs->setDrawBase(false);
    m_clipTabs->setExpanding(false);
    m_clipTabs->insertTab(SettingsTab, i18nc("@title:tab settings of a clip in the timeline", "Clip"));
    m_clipTabs->insertTab(EffectsTab, i18nc("@title:tab effects of a clip in the timeline", "Effects"));
    connect(m_clipTabs, &QTabBar::currentChanged, this, [this]() {
        if (m_maskManager->isLocked()) {
            // The monitor is still used to edit a mask
            showClipEffects();
            return;
        }
        updateContent();
    });
    m_lay->addWidget(m_clipTabs);
    m_lay->setContentsMargins(0, 0, 0, 0);
    m_lay->setSpacing(0);
    auto *lay = new QVBoxLayout(m_container);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(m_transitionWidget);
    lay->addWidget(m_mixWidget);
    m_clipPanel = new ClipPanel(this);
    connect(m_clipPanel, &ClipPanel::effectDropped, this, &AssetPanel::effectDropped);
    lay->addWidget(m_clipPanel);
    m_noEffects = new QLabel(this);
    m_noEffects->setWordWrap(true);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    m_noEffects->setPalette(hintColors);
    m_noEffects->setMargin(16);
    lay->addWidget(m_noEffects);
    lay->addWidget(m_effectStackWidget);
    lay->addWidget(m_maskManager);
    m_overview = new ProjectOverview(this);
    lay->addWidget(m_overview);
    m_sc = new QScrollArea;
    m_sc->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_sc->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_sc->setFrameStyle(QFrame::NoFrame);
    m_sc->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred));
    m_container->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding));
    m_sc->setWidgetResizable(true);

    m_lay->addWidget(m_sc);
    m_infoMessage = new KMessageWidget(this);
    m_lay->addWidget(m_infoMessage);
    m_infoMessage->hide();
    m_sc->setWidget(m_container);
    m_transitionWidget->setVisible(false);
    m_mixWidget->setVisible(false);
    m_effectStackWidget->setVisible(false);
    m_maskManager->setVisible(false);
    connect(this, &AssetPanel::slotSwitchCollapseAll, m_effectStackWidget, &EffectStackView::slotSwitchCollapseAll);
    connect(m_effectStackWidget, &EffectStackView::checkScrollBar, this, &AssetPanel::slotCheckWheelEventFilter);
    connect(m_effectStackWidget, &EffectStackView::scrollView, this, &AssetPanel::scrollTo);
    connect(m_effectStackWidget, &EffectStackView::checkDragScrolling, this, &AssetPanel::checkDragScroll);
    connect(m_effectStackWidget, &EffectStackView::seekToPos, this, &AssetPanel::seekToPos);
    connect(m_effectStackWidget, &EffectStackView::reloadEffect, this, &AssetPanel::reloadEffect);
    connect(m_effectStackWidget, &EffectStackView::abortSam, m_maskManager, &MaskManager::abortPreviewByMonitor);
    connect(m_effectStackWidget, &EffectStackView::effectsCountChanged, this, [&]() {
        if (m_effectStackWidget->isEmpty()) {
            m_splitButton->setActive(false);
        }
        m_splitButton->setEnabled(!m_effectStackWidget->isEmpty());
    });
    connect(m_maskManager, &MaskManager::progressUpdate, m_effectStackWidget, &EffectStackView::updateSamProgress);
    connect(m_transitionWidget, &TransitionStackView::seekToTransPos, this, &AssetPanel::seekToPos);
    connect(m_mixWidget, &MixStackView::seekToTransPos, this, &AssetPanel::seekToPos);
    connect(m_effectStackWidget, &EffectStackView::updateEnabledState, this,
            [this]() { m_enableStackButton->setActive(m_effectStackWidget->isStackEnabled()); });

    connect(this, &AssetPanel::slotSaveStack, m_effectStackWidget, &EffectStackView::slotSaveStack);
    updateContent();
    m_dragScrollTimer.setSingleShot(true);
    m_dragScrollTimer.setInterval(200);
    connect(&m_dragScrollTimer, &QTimer::timeout, this, &AssetPanel::checkDragScroll);
}

void AssetPanel::setEmpty(bool empty)
{
    m_buttonToolbar->setVisible(!empty);
    m_overview->setVisible(empty);
}

void AssetPanel::updateProjectInfo()
{
    m_overview->refresh();
}

void AssetPanel::fillTransitionsList()
{
    m_switchCompoButton->clear();
    auto allTransitions = TransitionsRepository::get()->getNamesByType(m_onAudioTrack);
    for (const auto &transition : std::as_const(allTransitions)) {
        if (transition.first != QLatin1String("mix")) {
            m_switchCompoButton->addItem(transition.second, transition.first);
        }
    }
}

void AssetPanel::showTransition(int tid, const std::shared_ptr<AssetParameterModel> &transitionModel)
{
    Q_UNUSED(tid)
    ObjectId id = transitionModel->getOwnerId();
    if (m_transitionWidget->stackOwner() == id) {
        // already on this effect stack, do nothing
        return;
    }
    clear();
    if (m_onAudioTrack != transitionModel->isAudio()) {
        m_onAudioTrack = !m_onAudioTrack;
        fillTransitionsList();
    }
    m_switchCompoButton->setCurrentIndex(m_switchCompoButton->findData(transitionModel->getAssetId()));
    m_switchAction->setVisible(m_switchCompoButton->count() > 1);
    m_transitionWidget->setVisible(true);
    m_compositionHelpLink->setVisible(true);
    updateContent();
    QSize s = pCore->getCompositionSizeOnTrack(id);
    m_transitionWidget->setModel(transitionModel, s, true);
}

void AssetPanel::showMix(int cid, const std::shared_ptr<AssetParameterModel> &transitionModel, bool refreshOnly)
{
    if (cid == -1) {
        clear();
        return;
    }
    ObjectId id(KdenliveObjectType::TimelineMix, cid, transitionModel->getOwnerId().uuid);
    if (refreshOnly) {
        if (m_mixWidget->stackOwner() != id) {
            // item not currently displayed, ignore
            return;
        }
    } else {
        if (m_mixWidget->stackOwner() == id) {
            // already on this effect stack, do nothing
            return;
        }
    }
    clear();
    // There is only 1 audio composition, so hide switch combobox
    m_switchAction->setVisible(transitionModel->getAssetId() != QLatin1String("mix"));
    m_mixWidget->setVisible(true);
    updateContent();
    m_switchCompoButton->setCurrentIndex(m_switchCompoButton->findData(transitionModel->getAssetId()));
    m_mixWidget->setModel(transitionModel, QSize(), true);
}

void AssetPanel::showEffectStack(const QString &itemName, const std::shared_ptr<EffectStackModel> &effectsModel, QSize frameSize, bool showKeyframes)
{
    if (m_maskManager->isLocked()) {
        if (!effectsModel || m_waitingFeedback || pCore->projectCloseRequested()) {
            // Don't clear stack
            return;
        }
        const ObjectId id = effectsModel->getOwnerId();
        if (currentStackOwner() == id) {
            // Nothing to do
            return;
        }
        // Check if we are trying to display the bin clip for this timeline clip
        if (pCore->isParentBinClip(currentStackOwner(), id)) {
            return;
        }
        m_waitingFeedback = true;
        // Ensure the qml click event triggering this is processed
        qApp->processEvents(QEventLoop::AllEvents);
        if (KMessageBox::warningContinueCancel(this, i18n("Exit Mask Mode ?")) != KMessageBox::Continue) {
            m_waitingFeedback = false;
            return;
        }
        m_waitingFeedback = false;
        m_maskManager->abortPreviewByMonitor();
    }
    if (effectsModel == nullptr) {
        // Item is not ready
        if (!m_effectsModel.expired()) {
            clear();
        }
        return;
    }
    ObjectId id = effectsModel->getOwnerId();
    if (currentStackOwner() == id) {
        // already on this effect stack, do nothing
        // Disable split effect in case clip was moved
        if (id.type == KdenliveObjectType::TimelineClip && m_splitButton->isActive()) {
            m_splitButton->setActive(false);
            processSplitEffect(false);
        }
        return;
    }
    clear();
    m_assetTitle->setText(id.type == KdenliveObjectType::TimelineTrack ? i18n("Track %1 effects", itemName) : itemName);
    m_enableStackButton->setActive(effectsModel->isStackEnabled());
    m_timelineButton->setActive(showKeyframes);
    m_effectsModel = effectsModel;
    m_effectsFrameSize = frameSize;
    for (auto change : {&QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved}) {
        connect(effectsModel.get(), change, this, &AssetPanel::updateNoEffects, Qt::UniqueConnection);
    }
    m_maskManager->setOwner(id);
    if (id.type == KdenliveObjectType::TimelineClip) {
        m_clipPanel->selection()->setMainClip(id.itemId);
    }
    updateContent();
}

ObjectId AssetPanel::currentStackOwner() const
{
    const auto model = m_effectsModel.lock();
    return model ? model->getOwnerId() : ObjectId();
}

void AssetPanel::updateContent()
{
    const auto model = m_effectsModel.lock();
    const ObjectId owner = currentStackOwner();
    const bool isTransition = m_transitionWidget->isVisibleTo(m_container);
    const bool isMix = m_mixWidget->isVisibleTo(m_container);
    const QList<int> clips = m_clipPanel->selection()->clips();
    const bool isClip = !isTransition && !isMix && (model ? owner.type == KdenliveObjectType::TimelineClip && clips.contains(owner.itemId) : !clips.isEmpty());
    const bool showSettings = isClip && m_clipTabs->currentIndex() == SettingsTab;
    const bool showStack = model && !showSettings;
    const bool showMasks = showStack && m_showMaskPanel->isChecked();

    // Both the settings and the effects of a clip use the monitor, so only one of them can be active
    if (!showSettings) {
        m_clipPanel->frame()->hide();
    }
    if (!showStack) {
        if (m_splitButton->isActive()) {
            m_splitButton->setActive(false);
            processSplitEffect(false);
        }
        m_effectStackWidget->unsetModel();
    } else if (m_effectStackWidget->stackOwner() != owner) {
        m_effectStackWidget->setModel(model, m_effectsFrameSize);
        m_splitButton->setEnabled(model->rowCount() > 0);
    }

    setEmpty(!model && !isTransition && !isMix && !isClip);
    m_clipTabs->setVisible(isClip);
    m_clipPanel->setVisible(showSettings);
    m_effectStackWidget->setVisible(showStack && !showMasks);
    m_maskManager->setVisible(showMasks);
    updateNoEffects();

    if (isClip && !model) {
        m_assetTitle->setText(i18n("Selected clips"));
    }
    m_titleAction->setVisible(model || isClip);
    m_applyEffectGroups->menuAction()->setVisible(showStack);
    m_saveEffectStack->setVisible(showStack);
    m_splitButton->setVisible(showStack && (owner.type == KdenliveObjectType::TimelineClip || owner.type == KdenliveObjectType::BinClip));
    // Only show on item with video
    m_showMaskPanel->setVisible(showStack && pCore->assetHasAV(owner).second);
    m_enableStackButton->setVisible(showStack && owner.type != KdenliveObjectType::TimelineComposition);
    // TODO: track keyframes
    m_timelineButton->setVisible(
        isTransition || (showStack && (owner.type == KdenliveObjectType::TimelineClip || owner.type == KdenliveObjectType::TimelineComposition)));
}

void AssetPanel::updateNoEffects()
{
    const auto model = m_effectsModel.lock();
    bool hasEffects = false;
    for (int i = 0; model && i < model->rowCount() && !hasEffects; i++) {
        hasEffects = !std::static_pointer_cast<EffectItemModel>(model->getEffectStackRow(i))->hideFromStack();
    }
    const bool severalClips = !model && m_clipTabs->isVisibleTo(this) && !showsClipSettings();
    m_noEffects->setText(severalClips ? i18n("Click one of the clips to see its effects.")
                                      : i18n("No effects yet. Drag an effect here, or double click it in the list of effects."));
    m_noEffects->setVisible(severalClips || (m_effectStackWidget->isVisibleTo(m_container) && !hasEffects));
}

void AssetPanel::setSelectedClips(const std::shared_ptr<TimelineItemModel> &timeline, const QList<int> &clips)
{
    if (!m_clipPanel->selection()->setClips(timeline, clips) || m_maskManager->isLocked()) {
        return;
    }
    const ObjectId owner = currentStackOwner();
    if (owner.type == KdenliveObjectType::TimelineClip ? clips.contains(owner.itemId) : clips.isEmpty()) {
        updateContent();
    } else {
        // Something else was displayed
        clear();
    }
}

ClipSelection *AssetPanel::clipSelection() const
{
    return m_clipPanel->selection();
}

ClipFrame *AssetPanel::clipFrame() const
{
    return m_clipPanel->frame();
}

void AssetPanel::setProjectMonitor(Monitor *monitor)
{
    m_clipPanel->setMonitor(monitor);
}

void AssetPanel::showClipSettings()
{
    m_clipTabs->setCurrentIndex(SettingsTab);
}

void AssetPanel::showClipEffects()
{
    m_clipTabs->setCurrentIndex(EffectsTab);
}

void AssetPanel::editTitle(int clip)
{
    // This request is queued while the title loads. Selection may have changed.
    if (clipSelection()->titles().value(0, -1) != clip) {
        return;
    }
    showClipSettings();
    m_clipPanel->frame()->show(clip);
    m_sc->verticalScrollBar()->setValue(0);
    m_clipPanel->title()->editText();
}

bool AssetPanel::showsClipSettings() const
{
    return m_clipPanel->isVisibleTo(m_container);
}

void AssetPanel::clearAssetPanel(int itemId)
{
    if (m_maskManager->isLocked()) {
        return;
    }
    if (itemId == -1) {
        // reset panel
        clear();
        return;
    }
    ObjectId id = currentStackOwner();
    if (id.type == KdenliveObjectType::TimelineClip && id.itemId == itemId) {
        clear();
        return;
    }
    id = m_transitionWidget->stackOwner();
    if (id.type == KdenliveObjectType::TimelineComposition && id.itemId == itemId) {
        clear();
        return;
    }
    id = m_mixWidget->stackOwner();
    if (id.type == KdenliveObjectType::TimelineMix && id.itemId == itemId) {
        clear();
    }
}

void AssetPanel::clear()
{
    if (m_maskManager->isLocked()) {
        return;
    }
    if (m_splitButton->isActive()) {
        m_splitButton->setActive(false);
        processSplitEffect(false);
    }
    m_switchAction->setVisible(false);
    m_transitionWidget->setVisible(false);
    m_transitionWidget->unsetModel();
    m_mixWidget->setVisible(false);
    m_mixWidget->unsetModel();
    m_compositionHelpLink->setVisible(false);
    if (const auto model = m_effectsModel.lock()) {
        disconnect(model.get(), nullptr, this, nullptr);
    }
    m_effectsModel.reset();
    m_maskManager->setOwner(ObjectId(KdenliveObjectType::NoItem, {}));
    m_assetTitle->clear();
    updateContent();
}

void AssetPanel::processSplitEffect(bool enable)
{
    KdenliveObjectType id = currentStackOwner().type;
    if (id == KdenliveObjectType::TimelineClip) {
        Q_EMIT doSplitEffect(enable);
    } else if (id == KdenliveObjectType::BinClip) {
        Q_EMIT doSplitBinEffect(enable);
    }
}

void AssetPanel::showKeyframes(bool enable)
{
    if (m_effectStackWidget->isVisible()) {
        pCore->showClipKeyframes(m_effectStackWidget->stackOwner(), enable);
    } else if (m_transitionWidget->isVisible()) {
        pCore->showClipKeyframes(m_transitionWidget->stackOwner(), enable);
    }
}

ObjectId AssetPanel::effectStackOwner()
{
    if (m_clipPanel->isVisible()) {
        return currentStackOwner();
    }
    if (m_effectStackWidget->isVisible()) {
        return m_effectStackWidget->stackOwner();
    }
    if (m_transitionWidget->isVisible()) {
        return m_transitionWidget->stackOwner();
    }
    if (m_mixWidget->isVisible()) {
        return m_mixWidget->stackOwner();
    }
    if (m_maskManager->isVisible()) {
        return m_maskManager->stackOwner();
    }
    return ObjectId();
}

bool AssetPanel::addEffect(const QString &effectId)
{
    if (!m_effectStackWidget->isVisible()) {
        return false;
    }
    return m_effectStackWidget->addEffect(effectId);
}

void AssetPanel::enableStack(bool enable)
{
    if (!m_effectStackWidget->isVisible()) {
        return;
    }
    m_effectStackWidget->enableStack(enable);
}

void AssetPanel::deleteCurrentEffect()
{
    if (m_effectStackWidget->isVisible()) {
        Q_EMIT m_effectStackWidget->removeCurrentEffect();
    }
}

void AssetPanel::collapseCurrentEffect()
{
    if (m_effectStackWidget->isVisible()) {
        m_effectStackWidget->switchCollapsed();
    }
}

void AssetPanel::scrollTo(QRect rect)
{
    // Ensure the scrollview widget adapted its height to the effectstackview height change
    m_sc->widget()->adjustSize();
    if (rect.y() < m_sc->verticalScrollBar()->value()) {
        m_sc->ensureVisible(0, rect.y(), 0, 0);
    } else {
        m_sc->ensureVisible(0, rect.y() + qMin(m_sc->height(), rect.height()), 0, 0);
    }
}

void AssetPanel::checkDragScroll()
{
    if (m_effectStackWidget->dragPos.isNull()) {
        return;
    }
    int dragYPos = m_effectStackWidget->dragPos.y();
    int mousePos = m_effectStackWidget->mapTo(m_sc, m_effectStackWidget->dragPos).y();
    int viewPos = m_sc->verticalScrollBar()->value();
    if (viewPos > 0 && mousePos < 15) {
        m_sc->verticalScrollBar()->setValue(qMax(0, viewPos - m_sc->verticalScrollBar()->singleStep()));
        viewPos -= m_sc->verticalScrollBar()->value();
        m_effectStackWidget->dragPos.setY(dragYPos - viewPos);
        m_dragScrollTimer.start();
    } else if (m_sc->height() - mousePos < 15) {
        m_sc->verticalScrollBar()->setValue(viewPos + m_sc->verticalScrollBar()->singleStep());
        viewPos -= m_sc->verticalScrollBar()->value();
        m_effectStackWidget->dragPos.setY(dragYPos - viewPos);
        m_dragScrollTimer.start();
    }
}

void AssetPanel::slotCheckWheelEventFilter()
{
    // If the effect stack widget has no scrollbar, we will not filter the
    // mouse wheel events, so that user can easily adjust effect params
    bool blockWheel = false;
    if (m_sc->verticalScrollBar() && m_sc->verticalScrollBar()->isVisible()) {
        // widget has scroll bar,
        blockWheel = true;
    }
    Q_EMIT m_effectStackWidget->blockWheelEvent(blockWheel);
}

void AssetPanel::assetPanelWarning(const QString &service, const QString &message, const QString &log)
{
    QString finalMessage;
    if (!service.isEmpty() && EffectsRepository::get()->exists(service)) {
        QString effectName = EffectsRepository::get()->getName(service);
        if (!effectName.isEmpty()) {
            finalMessage = QStringLiteral("<b>") + effectName + QStringLiteral("</b><br />");
        }
    }
    m_infoMessage->clearActions();
    if (!log.isEmpty()) {
        QAction *showLog = new QAction(i18n("Show log"), m_infoMessage);
        m_infoMessage->addAction(showLog);
        connect(showLog, &QAction::triggered, showLog, [log]() { KMessageBox::detailedError(QApplication::activeWindow(), i18n("Detailed log"), log); });
    }
    finalMessage.append(message);
    m_infoMessage->setText(finalMessage);
    m_infoMessage->setWordWrap(message.length() > 35);
    m_infoMessage->setCloseButtonVisible(true);
    m_infoMessage->setMessageType(KMessageWidget::Warning);
    m_infoMessage->animatedShow();
}

void AssetPanel::slotAddRemoveKeyframe()
{
    if (m_clipPanel->isVisible()) {
        m_clipPanel->toggleKeyframe();
    } else if (m_effectStackWidget->isVisible()) {
        m_effectStackWidget->addRemoveKeyframe();
    } else if (m_transitionWidget->isVisible()) {
        Q_EMIT m_transitionWidget->addRemoveKeyframe();
    } else if (m_mixWidget->isVisible()) {
        Q_EMIT m_mixWidget->addRemoveKeyframe();
    }
}

void AssetPanel::slotNextKeyframe()
{
    if (m_clipPanel->isVisible()) {
        m_clipPanel->seekToKeyframe(true);
    } else if (m_effectStackWidget->isVisible()) {
        m_effectStackWidget->slotGoToKeyframe(true);
    } else if (m_transitionWidget->isVisible()) {
        Q_EMIT m_transitionWidget->nextKeyframe();
    } else if (m_mixWidget->isVisible()) {
        Q_EMIT m_mixWidget->nextKeyframe();
    }
}

void AssetPanel::slotPreviousKeyframe()
{
    if (m_clipPanel->isVisible()) {
        m_clipPanel->seekToKeyframe(false);
    } else if (m_effectStackWidget->isVisible()) {
        m_effectStackWidget->slotGoToKeyframe(false);
    } else if (m_transitionWidget->isVisible()) {
        Q_EMIT m_transitionWidget->previousKeyframe();
    } else if (m_mixWidget->isVisible()) {
        Q_EMIT m_mixWidget->previousKeyframe();
    }
}

void AssetPanel::updateAssetPosition(int itemId, const QUuid uuid)
{
    if (m_effectStackWidget->isVisible()) {
        ObjectId id(KdenliveObjectType::TimelineClip, itemId, uuid);
        if (m_effectStackWidget->stackOwner() == id) {
            Q_EMIT pCore->getMonitor(Kdenlive::ProjectMonitor)->seekPosition(pCore->getMonitorPosition());
        }
    } else if (m_transitionWidget->isVisible()) {
        ObjectId id(KdenliveObjectType::TimelineComposition, itemId, uuid);
        if (m_transitionWidget->stackOwner() == id) {
            Q_EMIT pCore->getMonitor(Kdenlive::ProjectMonitor)->seekPosition(pCore->getMonitorPosition());
        }
    }
}

void AssetPanel::sendStandardCommand(int command)
{
    if (m_effectStackWidget->isVisible()) {
        m_effectStackWidget->sendStandardCommand(command);
    } else if (m_transitionWidget->isVisible()) {
        Q_EMIT m_transitionWidget->sendStandardCommand(command);
    }
}

void AssetPanel::slotShowMaskPanel()
{
    if (m_showMaskPanel->isChecked()) {
        showClipEffects();
    }
    updateContent();
}

bool AssetPanel::hasRunningTask() const
{
    if (m_maskManager->jobRunning()) {
        if (KMessageBox::questionTwoActions(QApplication::activeWindow(), i18n("You have a mask job running. Abort the task ?"), {},
                                            KGuiItem(i18nc("@action:button", "Abort Mask Task")), KStandardGuiItem::cancel()) != KMessageBox::PrimaryAction) {
            return true;
        }
        // Abort mask mode
        m_maskManager->abortPreviewByMonitor();
    }
    return false;
}

bool AssetPanel::launchObjectMask()
{
    return m_maskManager->launchSimpleSam();
}
