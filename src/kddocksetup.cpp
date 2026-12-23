/*
    SPDX-FileCopyrightText: 2025 Jean-Baptiste Mardelle <jb@kdenlive.org>

SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "kddocksetup.h"
#include "core.h"
#include "kdenlivesettings.h"
#include "mainwindow.h"
#include "style/vernastyle.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QLayout>
#include <QMimeData>
#include <QObject>
#include <QTabBar>

#include <QPainter>
#include <QProxyStyle>
#include <QStyleFactory>

#include <functional>

class DockTabDragHandler : public QObject
{
public:
    explicit DockTabDragHandler(KDDockWidgets::Core::DockWidget *coreDock, KDDockWidgets::Core::TabBar *coreTabBar, KDDockWidgets::QtWidgets::TabBar *qtTabBar,
                                std::function<void()> onDragEnteredTab = {}, std::function<bool(const QMimeData *)> mimeHandler = {}, QObject *parent = nullptr)
        : QObject(parent)
        , m_coreDock(coreDock)
        , m_coreTabBar(coreTabBar)
        , m_qtTabBar(qtTabBar)
        , m_onDragEnteredTab(std::move(onDragEnteredTab))
        , m_mimeHandler(std::move(mimeHandler))
    {
        qtTabBar->setAcceptDrops(true);
        qtTabBar->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (obj != m_qtTabBar || !m_coreTabBar) {
            return QObject::eventFilter(obj, event);
        }

        switch (event->type()) {
        case QEvent::DragEnter: {
            auto *e = static_cast<QDragEnterEvent *>(event);
            e->accept();
            return true;
        }
        case QEvent::DragMove: {
            auto *e = static_cast<QDragMoveEvent *>(event);
            const int idx = m_qtTabBar->tabAt(e->position().toPoint());
            if (idx >= 0) {
                if (m_mimeHandler && m_mimeHandler(e->mimeData()) && m_coreTabBar->dockWidgetAt(idx) == m_coreDock && m_onDragEnteredTab) {
                    m_onDragEnteredTab();
                }
                e->ignore();
            }
            return true;
            break;
        }
        default:
            break;
        }

        return QObject::eventFilter(obj, event);
    }

private:
    KDDockWidgets::Core::DockWidget *m_coreDock = nullptr;
    KDDockWidgets::Core::TabBar *m_coreTabBar = nullptr;
    KDDockWidgets::QtWidgets::TabBar *m_qtTabBar = nullptr;
    std::function<void()> m_onDragEnteredTab;
    std::function<bool(const QMimeData *)> m_mimeHandler;
};

class KdenliveDockTabBar : public KDDockWidgets::QtWidgets::TabBar
{
public:
    explicit KdenliveDockTabBar(KDDockWidgets::Core::TabBar *controller, KDDockWidgets::Core::View *parent = nullptr)
        : KDDockWidgets::QtWidgets::TabBar(controller, KDDockWidgets::QtCommon::View_qt::asQWidget(parent))
    {
        auto parentWidget = KDDockWidgets::QtCommon::View_qt::asQWidget(parent);
        setProperty("_breeze_force_frame", false);
        setDocumentMode(true);
        parentWidget->setProperty("_breeze_force_frame", false);
        setContextMenuPolicy(Qt::CustomContextMenu);
        // The constructor of KDDockWidgets::QtWidgets::TabBar makes a QProxyStyle
        // that ends up taking ownership of the style for the entire application!
        if (QProxyStyle *proxy_style = qobject_cast<QProxyStyle *>(style())) {
            proxy_style->baseStyle()->setParent(qApp);
            proxy_style->setBaseStyle(QStyleFactory::create(qApp->style()->name()));
        }
        setPalette(qApp->palette());

        connect(this, &QWidget::customContextMenuRequested, []() { Q_EMIT pCore.get()->switchTitleBars(); });
        connect(this, &KDDockWidgets::QtWidgets::TabBar::countChanged, [&]() {
            if (pCore->titleBarsHidden()) {
                pCore->startHideBarsTimer();
            }
        });
        connect(this, &KDDockWidgets::QtWidgets::TabBar::dockWidgetInserted, [&, this, controller](int index) {
            auto dock = controller->dockWidgetAt(index);
            if (dock && dock->view() && dock->uniqueName() == QStringLiteral("project_bin")) {
                KDDockWidgets::QtWidgets::DockWidget *qtDock = dynamic_cast<KDDockWidgets::QtWidgets::DockWidget *>(dock->view());
                new DockTabDragHandler(
                    dock, controller, this,
                    [qtDock]() {
                        pCore->window()->showDock(qtDock);
                        qtDock->setFocus(Qt::OtherFocusReason);
                    },
                    [](const QMimeData *mime) { return mime && (mime->hasFormat("application/x-kdenlive-clip") || mime->hasUrls() || mime->hasText()); }, this);
            }
        });
    }
};

/** Each group of docks is a rounded card on the darker canvas of the main window */
class KdenliveDockGroup : public KDDockWidgets::QtWidgets::Group
{
public:
    explicit KdenliveDockGroup(KDDockWidgets::Core::Group *controller, KDDockWidgets::Core::View *parent = nullptr)
        : KDDockWidgets::QtWidgets::Group(controller, KDDockWidgets::QtCommon::View_qt::asQWidget(parent))
    {
    }

    void init() override
    {
        KDDockWidgets::QtWidgets::Group::init();
        QWidget::layout()->setContentsMargins(VernaStyle::CardInset, VernaStyle::CardInset, VernaStyle::CardInset, VernaStyle::CardInset);
    }

    int nonContentsHeight() const override { return KDDockWidgets::QtWidgets::Group::nonContentsHeight() + 2 * VernaStyle::CardInset; }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(QWidget::rect(), VernaStyle::canvasColor(palette()));
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::Window));
        p.drawRoundedRect(QWidget::rect(), VernaStyle::CardRadius, VernaStyle::CardRadius);
    }
};

class KdenliveDockStack : public KDDockWidgets::QtWidgets::Stack
{
public:
    explicit KdenliveDockStack(KDDockWidgets::Core::Stack *controller, KDDockWidgets::Core::View *parent = nullptr)
        : KDDockWidgets::QtWidgets::Stack(controller, KDDockWidgets::QtCommon::View_qt::asQWidget(parent))
    {
    }
    void paintEvent(QPaintEvent *) override {}
};

class KdenliveDockTitleBar : public KDDockWidgets::QtWidgets::TitleBar
{
public:
    explicit KdenliveDockTitleBar(KDDockWidgets::Core::TitleBar *controller, KDDockWidgets::Core::View *parent = nullptr)
        : KDDockWidgets::QtWidgets::TitleBar(controller, parent)
        , m_controller(controller)
    {
        connect(pCore.get(), &Core::hideBars, this, [this](bool hide) {
            if (hide) {
#if defined(Q_OS_WIN)
                auto parentWidget = m_controller->view()->parentView();
                if (parentWidget && parentWidget->asFloatingWindowController() != nullptr) {
                    // Floating window, don't show as we already have the widget titlebar
                    return;
                }
#endif
            } else {
                if (m_controller->dockWidgets().size() > 1) {
                    // Don't show title bar when there are tabbed widgets
                    return;
                }
                auto parentWidget = m_controller->view()->parentView();
                if (parentWidget && parentWidget->asFloatingWindowController() != nullptr) {
                    // Floating window, don't show as we already have the widget titlebar
                    return;
                }
            }
            setVisible(!hide);
        });
    }

    void setVisible(bool visible) override
    {
        if (visible && pCore->titleBarsHidden()) {
            // The docking library shows the title bar each time a dock is moved
            const auto parentWidget = m_controller->view()->parentView();
            if (!parentWidget || parentWidget->asFloatingWindowController() == nullptr) {
                visible = false;
            }
        }
        KDDockWidgets::QtWidgets::TitleBar::setVisible(visible);
    }

private:
    KDDockWidgets::Core::TitleBar *const m_controller;
};

class KdenliveDockSeparator : public KDDockWidgets::QtWidgets::Separator
{
public:
    explicit KdenliveDockSeparator(KDDockWidgets::Core::Separator *controller, KDDockWidgets::Core::View *parent)
        : KDDockWidgets::QtWidgets::Separator(controller, parent)
        , m_controller(controller)
    {
    }

    ~KdenliveDockSeparator() override;

    void enterEvent(KDDockWidgets::Qt5Qt6Compat::QEnterEvent *event) override
    {
        hovered = true;
        KDDockWidgets::QtWidgets::Separator::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent *event) override
    {
        hovered = false;
        KDDockWidgets::QtWidgets::Separator::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        // The gap between two cards, with a grip under the mouse
        QPainter p(this);
        p.fillRect(QWidget::rect(), VernaStyle::canvasColor(palette()));
        if (hovered) {
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(palette().highlight());
            const QPointF center = QRectF(QWidget::rect()).center();
            const QSizeF size = m_controller->isVertical() ? QSizeF(48, 3) : QSizeF(3, 48);
            p.drawRoundedRect(QRectF(center.x() - size.width() / 2, center.y() - size.height() / 2, size.width(), size.height()), 1.5, 1.5);
        }
    }

private:
    KDDockWidgets::Core::Separator *const m_controller;
    bool hovered{false};
};

KdenliveDockSeparator::~KdenliveDockSeparator() = default;

KDDockWidgets::Core::View *CustomWidgetFactory::createTitleBar(KDDockWidgets::Core::TitleBar *controller, KDDockWidgets::Core::View *parent) const
{
    return new KdenliveDockTitleBar(controller, parent);
}

KDDockWidgets::Core::View *CustomWidgetFactory::createGroup(KDDockWidgets::Core::Group *controller, KDDockWidgets::Core::View *parent) const
{
    return new KdenliveDockGroup(controller, parent);
}

KDDockWidgets::Core::View *CustomWidgetFactory::createStack(KDDockWidgets::Core::Stack *controller, KDDockWidgets::Core::View *parent) const
{
    return new KdenliveDockStack(controller, parent);
}

KDDockWidgets::Core::View *CustomWidgetFactory::createSeparator(KDDockWidgets::Core::Separator *controller, KDDockWidgets::Core::View *parent) const
{
    return new KdenliveDockSeparator(controller, parent);
}

KDDockWidgets::Core::View *CustomWidgetFactory::createTabBar(KDDockWidgets::Core::TabBar *controller, KDDockWidgets::Core::View *parent) const
{
    return new KdenliveDockTabBar(controller, parent);
}
