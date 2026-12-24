/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QString>

class KActionCollection;

/** @brief Ready keyboard shortcuts for cutting and trimming, like in other programs */
namespace ShortcutSets {

/** @brief The values of the setting "shortcutset" */
enum Set { Default = 0, CapCut = 1, DaVinciResolve = 2 };

/** @brief Use a set and save it like shortcuts chosen by the user.
 *
 *  Only the actions that belong to one of the sets are changed. Any other action loses a shortcut only if the set needs it, and gets it back with another set.
 */
void apply(KActionCollection *collection, int set);

/** @brief The most important shortcuts of a set, one per line */
QString summary(const KActionCollection *collection, int set);

} // namespace ShortcutSets
