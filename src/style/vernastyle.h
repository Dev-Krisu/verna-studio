/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QProxyStyle>
#include <QStyleOption>
#include <QStylePlugin>

/** @class VernaStyle
    @brief The look of all controls in the application.

    Every color is derived from the palette, so the style also works with other color schemes. Controls are flat and
    rounded, without borders until they get the focus. The main window shows its panels as rounded cards on a darker
    canvas: use canvasColor() for everything that is not inside a card.

    A widget with the dynamic property "accent" set to true, like the export button, is filled with the accent color.
    With "fillFromCenter", the bar of a horizontal slider starts in the middle, for values that can be negative.
    A check box with "switch" looks like a switch, for settings with one option per line.
 */
class VernaStyle : public QProxyStyle
{
    Q_OBJECT

public:
    /** Corner radius of the panels of the main window */
    static constexpr int CardRadius = 10;
    /** Space around the content of a panel, enough to keep square content inside of the rounded corners */
    static constexpr int CardInset = 3;
    /** Space between panels */
    static constexpr int CardGap = 6;
    /** Corner radius of buttons and fields */
    static constexpr int ControlRadius = 6;

    VernaStyle();

    /** @brief Use this style, unless the user chose another one. */
    static void apply();

    /** @brief Background of the main window, behind the panels. */
    static QColor canvasColor(const QPalette &palette);
    /** @brief Background of buttons and fields. */
    static QColor fieldColor(const QPalette &palette);
    static QColor hoverColor(const QPalette &palette);
    static QColor pressedColor(const QPalette &palette);
    static QColor lineColor(const QPalette &palette);
    /** @brief Background of menus and tooltips. */
    static QColor raisedColor(const QPalette &palette);
    /** @brief Background of selected items, text keeps its normal color on it. */
    static QColor selectionColor(const QPalette &palette);
    static QColor dimmedTextColor(const QPalette &palette);

    void polish(QWidget *widget) override;
    void unpolish(QWidget *widget) override;
    using QProxyStyle::polish;
    using QProxyStyle::unpolish;

    void drawPrimitive(PrimitiveElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget = nullptr) const override;
    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget = nullptr) const override;
    void drawComplexControl(ComplexControl control, const QStyleOptionComplex *option, QPainter *painter, const QWidget *widget = nullptr) const override;
    QRect subControlRect(ComplexControl control, const QStyleOptionComplex *option, SubControl subControl, const QWidget *widget = nullptr) const override;
    QRect subElementRect(SubElement element, const QStyleOption *option, const QWidget *widget = nullptr) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &size, const QWidget *widget = nullptr) const override;
    int pixelMetric(PixelMetric metric, const QStyleOption *option = nullptr, const QWidget *widget = nullptr) const override;
    int styleHint(StyleHint hint, const QStyleOption *option = nullptr, const QWidget *widget = nullptr, QStyleHintReturn *returnData = nullptr) const override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void drawScrollBar(const QStyleOptionSlider *option, QPainter *painter) const;
    void drawSlider(const QStyleOptionSlider *option, QPainter *painter, const QWidget *widget) const;
    void drawComboBox(const QStyleOptionComboBox *option, QPainter *painter, const QWidget *widget) const;
    void drawSpinBox(const QStyleOptionSpinBox *option, QPainter *painter, const QWidget *widget) const;
    void drawTab(const QStyleOptionTab *option, QPainter *painter) const;
};

class VernaStylePlugin : public QStylePlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QStyleFactoryInterface_iid FILE "vernastyle.json")

public:
    QStyle *create(const QString &key) override;
};
