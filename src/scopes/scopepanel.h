/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QWidget>

class AbstractGfxScopeWidget;
class QComboBox;
class QStackedWidget;

/** @class ScopePanel
    @brief Shows one of several color scopes, which the user chooses from a list.
 */
class ScopePanel : public QWidget
{
    Q_OBJECT

public:
    explicit ScopePanel(QWidget *parent = nullptr);

    void addScope(AbstractGfxScopeWidget *scope, const QString &title);
    /** @brief Show the scope that was used the last time. */
    void restoreScope();
    AbstractGfxScopeWidget *currentScope() const;

Q_SIGNALS:
    void scopeChanged();

private:
    QComboBox *m_list;
    QStackedWidget *m_scopes;
};
