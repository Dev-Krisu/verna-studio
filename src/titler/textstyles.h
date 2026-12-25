/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "titletext.h"

#include <QVector>

/** @brief The ready styles of the Text panel */
namespace TextStyles {

struct Style
{
    QString id;
    QString name;
};

struct Group
{
    QString name;
    QVector<Style> styles;
};

QVector<Group> groups();

/** @brief A new title in this style
 *  @param frame the size of the picture of the project
 *  @return nothing if there is no such style
 */
std::optional<TitleText> create(const QString &id, const QString &text, const QSize &frame);

/** @brief The place of a new title: how far it is moved from the middle of the picture, in pixels of the project */
QPointF offset(const QString &id, const TitleText &title);

} // namespace TextStyles
