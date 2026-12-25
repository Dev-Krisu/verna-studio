/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "scopepanel.h"
#include "colorscopes/abstractgfxscopewidget.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QComboBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

KConfigGroup settings()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("Scope_panel"));
}

} // namespace

ScopePanel::ScopePanel(QWidget *parent)
    : QWidget(parent)
    , m_list(new QComboBox(this))
    , m_scopes(new QStackedWidget(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);
    m_list->setAccessibleName(i18n("Kind of scope"));
    layout->addWidget(m_list);
    layout->addWidget(m_scopes, 1);
    connect(m_list, &QComboBox::currentIndexChanged, m_scopes, &QStackedWidget::setCurrentIndex);
    connect(m_list, &QComboBox::activated, this, [this]() {
        settings().writeEntry("current", currentScope()->widgetName());
        Q_EMIT scopeChanged();
    });
}

void ScopePanel::addScope(AbstractGfxScopeWidget *scope, const QString &title)
{
    m_scopes->addWidget(scope);
    m_list->addItem(title, scope->widgetName());
}

void ScopePanel::restoreScope()
{
    const int index = m_list->findData(settings().readEntry("current", QString()));
    m_list->setCurrentIndex(qMax(0, index));
}

AbstractGfxScopeWidget *ScopePanel::currentScope() const
{
    return qobject_cast<AbstractGfxScopeWidget *>(m_scopes->currentWidget());
}
