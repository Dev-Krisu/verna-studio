/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "settingspage.h"
#include "style/vernastyle.h"

#include <KColorButton>
#include <KLocalizedString>

#include <QAbstractSlider>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

/** Wide pages are hard to read, the name and its control would be too far apart */
constexpr int PageWidth = 860;
constexpr int PageMargin = 16;
constexpr int RowPadding = 14;
constexpr int ControlWidth = 190;

/** The part of a card with the lines, drawn like a panel of the main window */
class CardBody : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().window());
        painter.drawRoundedRect(rect(), VernaStyle::CardRadius, VernaStyle::CardRadius);
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setPen(VernaStyle::lineColor(palette()));
        bool first = true;
        for (int i = 0; i < layout()->count(); ++i) {
            const QWidget *row = layout()->itemAt(i)->widget();
            if (!row || row->isHidden()) {
                continue;
            }
            if (!first) {
                painter.drawLine(RowPadding, row->y(), width() - RowPadding, row->y());
            }
            first = false;
        }
    }
};

/** A line of a card. The mouse wheel scrolls the page and does not change a value by accident. */
class SettingsRow : public QWidget
{
public:
    using QWidget::QWidget;

    void setToggle(QCheckBox *toggle)
    {
        m_toggle = toggle;
    }

    void ignoreWheel(QWidget *control)
    {
        if (qobject_cast<QComboBox *>(control) || qobject_cast<QAbstractSpinBox *>(control) || qobject_cast<QAbstractSlider *>(control)) {
            control->setFocusPolicy(Qt::StrongFocus);
            control->installEventFilter(this);
        }
    }

protected:
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_toggle && m_toggle->isEnabled() && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
            m_toggle->click();
        }
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Wheel && watched->isWidgetType() && !static_cast<QWidget *>(watched)->hasFocus()) {
            event->ignore();
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    QCheckBox *m_toggle{nullptr};
};

QLabel *createDescription(const QString &text)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    QPalette colors = label->palette();
    colors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(colors));
    label->setPalette(colors);
    return label;
}

QString widgetName(const QString &setting)
{
    return QStringLiteral("kcfg_") + setting;
}

} // namespace

SettingsCard::SettingsCard(const QString &title, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    if (!title.isEmpty()) {
        auto *label = new QLabel(title, this);
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
        label->setContentsMargins(4, 0, 0, 0);
        layout->addWidget(label);
    }
    auto *body = new CardBody(this);
    m_rows = new QVBoxLayout(body);
    m_rows->setContentsMargins(0, 4, 0, 4);
    m_rows->setSpacing(0);
    layout->addWidget(body);
}

QWidget *SettingsCard::addRow(const QString &title, const QString &description, const QList<QWidget *> &controls)
{
    auto *row = new SettingsRow(m_rows->parentWidget());
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(RowPadding, 9, RowPadding, 9);
    layout->setSpacing(8);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(2);
    auto *name = new QLabel(title);
    name->setWordWrap(true);
    texts->addWidget(name);
    if (!description.isEmpty()) {
        texts->addWidget(createDescription(description));
    }
    layout->addLayout(texts, 1);
    layout->addSpacing(12);

    for (QWidget *control : controls) {
        layout->addWidget(control, 0, Qt::AlignVCenter);
        row->ignoreWheel(control);
        if (control->accessibleName().isEmpty()) {
            control->setAccessibleName(title);
        }
    }
    if (!controls.isEmpty()) {
        name->setBuddy(controls.last());
    }
    m_rows->addWidget(row);
    return row;
}

QCheckBox *SettingsCard::addSwitch(const QString &setting, const QString &title, const QString &description, const QList<QWidget *> &dependents)
{
    auto *toggle = new QCheckBox;
    if (!setting.isEmpty()) {
        toggle->setObjectName(widgetName(setting));
    }
    toggle->setProperty("switch", true);
    static_cast<SettingsRow *>(addRow(title, description, dependents + QList<QWidget *>{toggle}))->setToggle(toggle);
    for (QWidget *dependent : dependents) {
        dependent->setEnabled(false);
        connect(toggle, &QCheckBox::toggled, dependent, &QWidget::setEnabled);
    }
    return toggle;
}

QComboBox *SettingsCard::createChoice(const QString &setting, const QStringList &items)
{
    auto *list = new QComboBox;
    if (!setting.isEmpty()) {
        list->setObjectName(widgetName(setting));
    }
    list->addItems(items);
    list->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    list->setMinimumWidth(ControlWidth);
    list->setMaximumWidth(2 * ControlWidth);
    return list;
}

QComboBox *SettingsCard::addChoice(const QString &setting, const QString &title, const QString &description, const QStringList &items)
{
    QComboBox *list = createChoice(setting, items);
    addRow(title, description, {list});
    return list;
}

QSpinBox *SettingsCard::createNumber(const QString &setting, int minimum, int maximum, const QString &suffix)
{
    auto *number = new QSpinBox;
    number->setObjectName(widgetName(setting));
    number->setRange(minimum, maximum);
    number->setSuffix(suffix);
    number->setMinimumWidth(110);
    return number;
}

QSpinBox *SettingsCard::addNumber(const QString &setting, const QString &title, const QString &description, int minimum, int maximum, const QString &suffix)
{
    QSpinBox *number = createNumber(setting, minimum, maximum, suffix);
    addRow(title, description, {number});
    return number;
}

KColorButton *SettingsCard::createColor(const QString &setting)
{
    auto *color = new KColorButton;
    if (!setting.isEmpty()) {
        color->setObjectName(widgetName(setting));
    }
    return color;
}

KColorButton *SettingsCard::addColor(const QString &setting, const QString &title, const QString &description)
{
    KColorButton *color = createColor(setting);
    addRow(title, description, {color});
    return color;
}

QWidget *SettingsCard::addContent(QWidget *content, const QString &title, const QString &description)
{
    auto *row = new QWidget(m_rows->parentWidget());
    auto *layout = new QVBoxLayout(row);
    layout->setContentsMargins(RowPadding, 9, RowPadding, 9);
    layout->setSpacing(2);
    if (!title.isEmpty()) {
        layout->addWidget(new QLabel(title));
    }
    if (!description.isEmpty()) {
        layout->addWidget(createDescription(description));
    }
    if (layout->count() > 0) {
        layout->addSpacing(6);
    }
    layout->addWidget(content);
    m_rows->addWidget(row);
    return row;
}

QWidget *SettingsCard::rowOf(QWidget *control)
{
    return control->parentWidget();
}

void SettingsCard::enableWith(QCheckBox *toggle, const QList<QWidget *> &controls)
{
    for (QWidget *control : controls) {
        QWidget *row = rowOf(control);
        row->setEnabled(toggle->isChecked());
        connect(toggle, &QCheckBox::toggled, row, &QWidget::setEnabled);
    }
}

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , m_advancedButton(new QToolButton)
    , m_advanced(new QWidget)
{
    auto *column = new QWidget(this);
    column->setMaximumWidth(PageWidth);
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *columnLayout = new QVBoxLayout(column);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(PageMargin);

    m_cards = new QVBoxLayout;
    m_cards->setSpacing(PageMargin);
    columnLayout->addLayout(m_cards);

    m_advancedButton->setText(i18n("Advanced settings"));
    m_advancedButton->setAutoRaise(true);
    m_advancedButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_advancedButton->setArrowType(Qt::RightArrow);
    m_advancedButton->hide();
    columnLayout->addWidget(m_advancedButton, 0, Qt::AlignLeft);

    auto *advancedLayout = new QVBoxLayout(m_advanced);
    advancedLayout->setContentsMargins(0, 0, 0, 0);
    advancedLayout->setSpacing(PageMargin);
    m_advanced->hide();
    columnLayout->addWidget(m_advanced);
    columnLayout->addStretch(1);
    connect(m_advancedButton, &QToolButton::clicked, this, [this]() {
        openAdvanced(m_advanced->isHidden());
        m_openedBySearch = false;
    });

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(PageMargin, PageMargin, PageMargin, PageMargin);
    layout->addWidget(column);
}

void SettingsPage::addHint(const QString &text)
{
    QLabel *hint = createDescription(text);
    hint->setContentsMargins(4, 0, 4, 0);
    m_cards->addWidget(hint);
}

SettingsCard *SettingsPage::addCard(const QString &title)
{
    auto *card = new SettingsCard(title);
    m_cards->addWidget(card);
    return card;
}

SettingsCard *SettingsPage::addAdvancedCard(const QString &title)
{
    auto *card = new SettingsCard(title);
    m_advanced->layout()->addWidget(card);
    m_advancedButton->show();
    return card;
}

void SettingsPage::openAdvanced(bool open)
{
    m_advancedButton->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    m_advanced->setVisible(open);
}

void SettingsPage::showMatches(const QString &text)
{
    const auto matches = [this, &text]() {
        const QList<QLabel *> labels = m_advanced->findChildren<QLabel *>();
        const QList<QAbstractButton *> buttons = m_advanced->findChildren<QAbstractButton *>();
        const QList<QComboBox *> lists = m_advanced->findChildren<QComboBox *>();
        return std::any_of(labels.cbegin(), labels.cend(), [&text](const QLabel *label) { return label->text().contains(text, Qt::CaseInsensitive); }) ||
            std::any_of(buttons.cbegin(), buttons.cend(),
                        [&text](const QAbstractButton *button) { return button->text().remove(QLatin1Char('&')).contains(text, Qt::CaseInsensitive); }) ||
            std::any_of(lists.cbegin(), lists.cend(), [&text](const QComboBox *list) { return list->findText(text, Qt::MatchContains) != -1; });
    };
    const bool found = !text.isEmpty() && matches();
    if (found && m_advanced->isHidden()) {
        openAdvanced(true);
        m_openedBySearch = true;
    } else if (!found && m_openedBySearch) {
        openAdvanced(false);
        m_openedBySearch = false;
    }
}

void SettingsPage::paintEvent(QPaintEvent *)
{
    QPainter(this).fillRect(rect(), VernaStyle::canvasColor(palette()));
}
