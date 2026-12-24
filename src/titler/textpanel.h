/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QWidget>

class QTabBar;

/** @class TextPanel
    @brief The Text panel: styles for titles, and subtitles that are made from the speech.
 */
class TextPanel : public QWidget
{
    Q_OBJECT

public:
    /** @param subtitles the editor for subtitles, this widget becomes its parent */
    explicit TextPanel(QWidget *subtitles, QWidget *parent = nullptr);

    void showSubtitles();

Q_SIGNALS:
    /** @brief The user wants a new title in this style, see TextStyles */
    void styleChosen(const QString &id);
    void speechRecognitionRequested();
    void subtitleRequested();

private:
    QTabBar *m_tabs;
};
