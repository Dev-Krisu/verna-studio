/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QWidget>

class QHBoxLayout;
class QLabel;

/** @class TopBar
    @brief The only bar at the top of the main window.

    It replaces the menu bar and the tool bars: the menu and a few buttons are on the left, the workspaces in the
    middle of the window, the export button on the right.
 */
class TopBar : public QWidget
{
    Q_OBJECT

public:
    explicit TopBar(QWidget *parent = nullptr);

    /** @brief Add a widget after the ones on the left, before the project name. */
    void addLeft(QWidget *widget);
    void setCenter(QWidget *widget);
    void addRight(QWidget *widget);

public Q_SLOTS:
    /** @brief Show the project described by the title of the main window. */
    void setProject(const QString &windowTitle);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateProjectLabel();

    QHBoxLayout *m_left;
    QHBoxLayout *m_center;
    QHBoxLayout *m_right;
    QLabel *m_project;
    QString m_name;
    QString m_details;
};
