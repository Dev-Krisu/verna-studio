/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QWidget>

class KColorButton;
class QCheckBox;
class QComboBox;
class QSpinBox;
class QToolButton;
class QVBoxLayout;

/** @class SettingsCard
    @brief A group of settings with a title, one setting per line.

    Every line has a name and a short explanation on the left and its controls on the right. A control that is named after
    a setting in kdenlivesettings.kcfg is loaded and saved by KConfigDialog, nothing else is needed for it.
 */
class SettingsCard : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsCard(const QString &title, QWidget *parent = nullptr);

    /** @brief Add a line. The explanation can be empty.
        @return the line, to hide it or to disable it */
    QWidget *addRow(const QString &title, const QString &description, const QList<QWidget *> &controls);
    /** @brief Add a line with a switch, a click anywhere in the line changes it.
        @param setting its name in kdenlivesettings.kcfg
        @param dependents controls in the same line that are only needed while the switch is on */
    QCheckBox *addSwitch(const QString &setting, const QString &title, const QString &description = {}, const QList<QWidget *> &dependents = {});
    /** @brief Add a line with a list, a setting of kdenlivesettings.kcfg stores the index of the chosen item. */
    QComboBox *addChoice(const QString &setting, const QString &title, const QString &description, const QStringList &items = {});
    QSpinBox *addNumber(const QString &setting, const QString &title, const QString &description, int minimum, int maximum, const QString &suffix = {});
    KColorButton *addColor(const QString &setting, const QString &title, const QString &description = {});
    /** @brief Add something that needs the whole width, below its optional name and explanation. */
    QWidget *addContent(QWidget *content, const QString &title = {}, const QString &description = {});

    /** @brief The line of a control */
    static QWidget *rowOf(QWidget *control);
    /** @brief Enable the lines of the controls only while a switch is on. */
    static void enableWith(QCheckBox *toggle, const QList<QWidget *> &controls);

    static KColorButton *createColor(const QString &setting);
    static QComboBox *createChoice(const QString &setting, const QStringList &items = {});
    static QSpinBox *createNumber(const QString &setting, int minimum, int maximum, const QString &suffix = {});

private:
    QVBoxLayout *m_rows;
};

/** @class SettingsPage
    @brief A page of the settings: cards, and the rarely needed ones in a part that is closed at first.
 */
class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(QWidget *parent = nullptr);

    /** @brief Add a text above the next card. */
    void addHint(const QString &text);
    SettingsCard *addCard(const QString &title = {});
    /** @brief Add a card to the part "Advanced settings". */
    SettingsCard *addAdvancedCard(const QString &title);
    /** @brief Open "Advanced settings" while something that the user looks for is in there. */
    void showMatches(const QString &text);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void openAdvanced(bool open);

    QVBoxLayout *m_cards;
    QToolButton *m_advancedButton;
    QWidget *m_advanced;
    bool m_openedBySearch{false};
};
