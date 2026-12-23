/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QWidget>

class QLabel;

/** @class ProjectOverview
    @brief The most important settings of the project, shown while there is nothing selected to edit.
 */
class ProjectOverview : public QWidget
{
    Q_OBJECT

public:
    explicit ProjectOverview(QWidget *parent = nullptr);

public Q_SLOTS:
    /** @brief Show the current settings and length. */
    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private:
    QLabel *m_resolution;
    QLabel *m_frameRate;
    QLabel *m_length;
};
