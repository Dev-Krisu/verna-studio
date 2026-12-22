/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QIcon>
#include <QList>
#include <QWidget>

class QToolButton;
class QVBoxLayout;

/** @class WorkspaceRail
    @brief Vertical strip of icons at the edge of the window, used to open and close side panels.
 */
class WorkspaceRail : public QWidget
{
    Q_OBJECT

public:
    struct Item
    {
        QString id;
        QString label;
        QString toolTip;
        QIcon icon;
    };

    explicit WorkspaceRail(Qt::Edge edge, QWidget *parent = nullptr);

    /** @brief Fill the rail.
     *  @param items panels of the current workspace
     *  @param others panels offered in the More menu
     *  @param current id of the open panel, if any */
    void setItems(const QList<Item> &items, const QList<Item> &others, const QString &current);
    /** @brief Hide labels to leave more room to the monitor. */
    void setCompact(bool compact);
    /** @brief Add a button at the bottom of the rail. */
    QToolButton *addFooterButton();

Q_SIGNALS:
    void clicked(const QString &id);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QToolButton *createButton(const QString &label, const QString &toolTip, const QIcon &icon);

    Qt::Edge m_edge;
    QVBoxLayout *m_buttons;
    QVBoxLayout *m_footer;
    bool m_compact{false};
};
