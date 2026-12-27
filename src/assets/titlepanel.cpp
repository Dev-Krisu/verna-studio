/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "titlepanel.h"
#include "clipselection.h"
#include "core.h"
#include "mainwindow.h"
#include "style/vernastyle.h"
#include "widgets/choosecolorwidget.h"
#include "widgets/dragvalue.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <QButtonGroup>
#include <QCheckBox>
#include <QEvent>
#include <QFontComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScopedValueRollback>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace {

/** The strongest outline and the roundest corners, as percentage of the font size */
constexpr double WidestOutline = 25;
constexpr double RoundestCorners = 100;

/** For a background that is switched on: dark, but the picture is still visible */
const QColor DefaultBackground(0, 0, 0, 176);

QToolButton *addButton(QHBoxLayout *layout, const QString &icon, const QString &toolTip)
{
    auto *button = new QToolButton(layout->parentWidget());
    button->setAutoRaise(true);
    button->setCheckable(true);
    button->setIcon(QIcon::fromTheme(icon));
    button->setToolTip(toolTip);
    layout->addWidget(button);
    return button;
}

QHBoxLayout *addRow(QFormLayout *form, const QString &label)
{
    auto *row = new QWidget(form->parentWidget());
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);
    form->addRow(label, row);
    return layout;
}

} // namespace

TitlePanel::TitlePanel(ClipSelection *selection, QWidget *parent)
    : QWidget(parent)
    , m_selection(selection)
    , m_text(new QPlainTextEdit(this))
    , m_hint(new QLabel(this))
    , m_look(new QWidget(this))
    , m_font(new QFontComboBox(m_look))
    , m_alignment(new QButtonGroup(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto *title = new QLabel(i18nc("@title:group settings of a title", "Text"), this);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    layout->addWidget(title);

    m_text->setTabChangesFocus(true);
    m_text->setPlaceholderText(i18n("Write something…"));
    m_text->setFixedHeight(3 * m_text->fontMetrics().lineSpacing() + 2 * int(m_text->document()->documentMargin()) + 2 * m_text->frameWidth() + 4);
    m_text->installEventFilter(this);
    connect(m_text, &QPlainTextEdit::textChanged, this, &TitlePanel::changeText);
    m_typing.setSingleShot(true);
    m_typing.setInterval(800);
    connect(&m_typing, &QTimer::timeout, m_selection, &ClipSelection::finishChange);
    layout->addWidget(m_text);

    m_hint->setWordWrap(true);
    QPalette hintColors = palette();
    hintColors.setColor(QPalette::WindowText, VernaStyle::dimmedTextColor(hintColors));
    m_hint->setPalette(hintColors);
    m_hint->setText(i18n("This title has several elements. It can be changed in the title editor."));
    layout->addWidget(m_hint);

    auto *lookLayout = new QVBoxLayout(m_look);
    lookLayout->setContentsMargins(0, 0, 0, 0);
    lookLayout->setSpacing(8);
    m_font->setToolTip(i18n("Font"));
    m_font->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_font->setMinimumContentsLength(8);
    connect(m_font, &QFontComboBox::currentFontChanged, this, [this](const QFont &font) {
        m_selection->changeTitles(
            [family = font.family()](TitleText &text) {
                text.weight = bestWeight(family, text.weight >= QFont::DemiBold);
                text.family = family;
            },
            true);
    });
    lookLayout->addWidget(m_font);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(2);
    lookLayout->addLayout(buttons);
    m_bold = addButton(buttons, QStringLiteral("format-text-bold"), i18n("Bold"));
    m_italic = addButton(buttons, QStringLiteral("format-text-italic"), i18n("Italic"));
    buttons->addStretch();
    connect(m_bold, &QToolButton::clicked, this, [this](bool bold) {
        m_selection->changeTitles([bold](TitleText &text) { text.weight = bold ? QFont::Bold : QFont::Normal; }, true);
    });
    connect(m_italic, &QToolButton::clicked, this,
            [this](bool italic) { m_selection->changeTitles([italic](TitleText &text) { text.italic = italic; }, true); });
    const std::initializer_list<std::tuple<Qt::AlignmentFlag, QString, QString>> alignments{
        {Qt::AlignLeft, QStringLiteral("format-justify-left"), i18n("Align left")},
        {Qt::AlignHCenter, QStringLiteral("format-justify-center"), i18n("Center")},
        {Qt::AlignRight, QStringLiteral("format-justify-right"), i18n("Align right")}};
    for (const auto &[alignment, icon, toolTip] : alignments) {
        m_alignment->addButton(addButton(buttons, icon, toolTip), alignment);
    }
    connect(m_alignment, &QButtonGroup::idClicked, this,
            [this](int id) { m_selection->changeTitles([id](TitleText &text) { text.alignment = Qt::AlignmentFlag(id); }, true); });

    auto *form = new QFormLayout;
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    lookLayout->addLayout(form);

    m_color = createColor(false, [](TitleText &text, const QColor &color) { text.color = color; });
    form->addRow(i18nc("@label", "Color"), m_color);

    QHBoxLayout *row = addRow(form, i18nc("@label around letters", "Outline"));
    m_outlineColor = createColor(false, [](TitleText &text, const QColor &color) {
        text.outlineColor = color;
        if (text.outline == 0) {
            // Otherwise nothing would happen
            text.outline = qMax(1, qRound(text.size * 0.08));
        }
    });
    m_outline = createLength(i18nc("@label of an outline", "Width"), WidestOutline, [](TitleText &text, int length) { text.outline = length; });
    row->addWidget(m_outlineColor, 1);
    row->addWidget(m_outline, 1);

    row = addRow(form, i18nc("@label of letters", "Shadow"));
    m_shadowColor = createColor(true, [](TitleText &text, const QColor &color) {
        text.shadow.color = color;
        if (text.shadow.distance == 0 && text.shadow.blur == 0) {
            text.shadow.distance = qMax(1, qRound(text.size * 0.05));
        }
    });
    m_shadowDistance = createLength(i18nc("@label of a shadow", "Distance"), TitleText::LongestShadow * 100,
                                    [](TitleText &text, int length) { text.shadow.distance = length; });
    row->addWidget(m_shadowColor, 1);
    row->addWidget(m_shadowDistance, 1);
    row = addRow(form, i18nc("@label of the edge of a shadow", "Softness"));
    m_shadowBlur =
        createLength(i18nc("@label of the edge of a shadow", "Softness"), TitleText::LongestShadow * 100, [](TitleText &text, int length) { text.shadow.blur = length; });
    row->addStretch(1);
    row->addWidget(m_shadowBlur, 1);

    row = addRow(form, i18nc("@label behind letters", "Background"));
    m_background = new QCheckBox(this);
    m_background->setProperty("switch", true);
    m_background->setToolTip(i18n("Show a background behind the text"));
    connect(m_background, &QCheckBox::clicked, this, [this](bool visible) {
        m_selection->changeTitles(
            [visible](TitleText &text) {
                text.backgroundColor = visible ? DefaultBackground : QColor(Qt::transparent);
                if (visible && text.cornerRadius == 0) {
                    text.cornerRadius = qRound(text.size * 0.2);
                }
            },
            true);
    });
    m_backgroundColor = createColor(true, [](TitleText &text, const QColor &color) { text.backgroundColor = color; });
    row->addWidget(m_background);
    row->addStretch(1);
    row->addWidget(m_backgroundColor, 2);
    row = addRow(form, i18nc("@label of a background", "Rounding"));
    m_corners = createLength(i18nc("@label of a background", "Rounding"), RoundestCorners, [](TitleText &text, int length) { text.cornerRadius = length; });
    row->addStretch(1);
    row->addWidget(m_corners, 1);
    layout->addWidget(m_look);

    auto *editor = new QPushButton(i18nc("@action:button", "Title Editor…"), this);
    editor->setToolTip(i18n("Add pictures, shapes, more texts, gradients and moving letters"));
    connect(editor, &QPushButton::clicked, this, [this]() {
        finishText();
        pCore->window()->actionCollection()->action(QStringLiteral("edit_title_clip"))->trigger();
    });
    layout->addWidget(editor);
}

ChooseColorWidget *TitlePanel::createColor(bool transparent, const std::function<void(TitleText &, const QColor &)> &change)
{
    auto *field = new ChooseColorWidget(this, QColor(), transparent);
    connect(field, &ChooseColorWidget::modified, this, [this, change](const QColor &color) {
        m_selection->changeTitles([change, color](TitleText &text) { change(text, color); }, true);
    });
    return field;
}

DragValue *TitlePanel::createLength(const QString &label, double maximum, const std::function<void(TitleText &, int)> &change)
{
    auto *field = new DragValue(label, 0, 0, 0, maximum, -1, QStringLiteral("%"), false, false, this, true);
    field->setToolTip(label);
    // The panel scrolls with the mouse wheel
    field->blockWheel(true);
    connect(field, &DragValue::customValueChanged, this, [this, field, change](double value, bool, bool finished) {
        m_draggedField = finished ? nullptr : field;
        m_selection->changeTitles([change, value](TitleText &text) { change(text, qRound(text.size * value / 100)); }, finished);
    });
    return field;
}

int TitlePanel::bestWeight(const QString &family, bool bold)
{
    const QStringList styles = QFontDatabase::styles(family);
    const bool hasBold = std::any_of(styles.cbegin(), styles.cend(), [&family](const QString &style) {
        const int weight = QFontDatabase::weight(family, style);
        return weight >= QFont::DemiBold && weight <= QFont::ExtraBold;
    });
    return bold && hasBold ? QFont::Bold : QFont::Normal;
}

void TitlePanel::refresh()
{
    const QList<int> titles = m_selection->titles();
    const int next = titles.isEmpty() ? -1 : titles.first();
    if (m_title != next) {
        m_typing.stop();
        m_draggedField = nullptr;
        m_title = next;
    } else if (m_writingText) {
        // Committing a previous undo command can synchronously refresh the
        // panel before the new character has reached the title producer.
        return;
    }
    setVisible(m_title != -1);
    if (m_title == -1) {
        return;
    }
    const std::optional<TitleText> title = m_selection->settings(m_title).title();
    m_text->setVisible(title && titles.size() == 1);
    m_look->setVisible(title.has_value());
    m_hint->setVisible(!title);
    if (!title) {
        return;
    }
    if (m_text->toPlainText() != title->text) {
        const QSignalBlocker blocker(m_text);
        m_text->setPlainText(title->text);
    }
    const QSignalBlocker fontBlocker(m_font);
    m_font->setCurrentFont(QFont(title->family));
    m_bold->setChecked(title->weight >= QFont::DemiBold);
    m_italic->setChecked(title->italic);
    const Qt::Alignment horizontal = title->alignment & Qt::AlignHorizontal_Mask;
    m_alignment->button(horizontal == Qt::AlignLeft || horizontal == Qt::AlignRight ? int(horizontal) : int(Qt::AlignHCenter))->setChecked(true);

    m_color->slotColorModified(title->color);
    m_outlineColor->slotColorModified(title->outlineColor);
    m_shadowColor->slotColorModified(title->shadow.color);
    m_background->setChecked(title->hasBackground());
    m_backgroundColor->setEnabled(title->hasBackground());
    m_corners->setEnabled(title->hasBackground());
    m_backgroundColor->slotColorModified(title->hasBackground() ? title->backgroundColor : DefaultBackground);
    const std::initializer_list<std::pair<DragValue *, int>> lengths{{m_outline, title->outline},
                                                                    {m_shadowDistance, title->shadow.distance},
                                                                    {m_shadowBlur, title->shadow.blur},
                                                                    {m_corners, title->cornerRadius}};
    for (const auto &[field, length] : lengths) {
        if (field != m_draggedField) {
            const QSignalBlocker blocker(field);
            field->setValue(qRound(100. * length / title->size));
        }
    }
}

void TitlePanel::editText()
{
    refresh();
    if (m_title != -1 && m_text->isVisibleTo(this) && !m_text->hasFocus()) {
        m_text->selectAll();
        m_text->setFocus();
    }
}

void TitlePanel::changeText()
{
    if (m_title != -1) {
        const QScopedValueRollback<bool> writing(m_writingText, true);
        m_typing.start();
        m_selection->setText(m_title, m_text->toPlainText(), false);
    }
}

void TitlePanel::finishText()
{
    if (m_typing.isActive()) {
        m_typing.stop();
        m_selection->finishChange();
    }
}

bool TitlePanel::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::FocusOut) {
        finishText();
    }
    return QWidget::eventFilter(watched, event);
}
