/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "titler/titletext.h"

#include <QTimer>
#include <QWidget>
#include <functional>

class ChooseColorWidget;
class ClipSelection;
class DragValue;
class QButtonGroup;
class QCheckBox;
class QFontComboBox;
class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QToolButton;

/** @class TitlePanel
    @brief The text of the selected titles: words, font, colors, outline, shadow and background. It is hidden if no title is selected.
 */
class TitlePanel : public QWidget
{
    Q_OBJECT

public:
    explicit TitlePanel(ClipSelection *selection, QWidget *parent = nullptr);

    /** @brief Show the current values, and the panel only if there are titles */
    void refresh();
    /** @brief The user can start to type, the new text replaces the old one */
    void editText();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    ClipSelection *m_selection;
    /** @brief The title whose text is shown, or -1 */
    int m_title{-1};
    QPlainTextEdit *m_text;
    QLabel *m_hint;
    /** @brief Everything that is not available for titles with several elements */
    QWidget *m_look;
    QFontComboBox *m_font;
    QToolButton *m_bold;
    QToolButton *m_italic;
    QButtonGroup *m_alignment;
    ChooseColorWidget *m_color;
    ChooseColorWidget *m_outlineColor;
    DragValue *m_outline;
    ChooseColorWidget *m_shadowColor;
    DragValue *m_shadowDistance;
    DragValue *m_shadowBlur;
    QCheckBox *m_background;
    ChooseColorWidget *m_backgroundColor;
    DragValue *m_corners;
    /** @brief The field that the user is dragging, it must not be updated in the meantime */
    DragValue *m_draggedField{nullptr};
    /** @brief One undo step contains everything that was typed without a longer break */
    QTimer m_typing;
    bool m_writingText{false};

    using Change = std::function<void(TitleText &title)>;

    void changeText();
    void finishText();
    ChooseColorWidget *createColor(bool transparent, const std::function<void(TitleText &title, const QColor &color)> &change);
    /** @brief A length as percentage of the font size */
    DragValue *createLength(const QString &label, double maximum, const std::function<void(TitleText &title, int length)> &change);
    /** @brief Use another weight only if the font really has it, a computed one is ugly */
    static int bestWeight(const QString &family, bool bold);
};
