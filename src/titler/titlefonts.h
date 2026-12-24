/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

namespace TitleFonts {

/** @brief Make the fonts that come with the program available, also to the programs that it starts: the export runs in one of its own.
 *  Has to be called before the application object is created.
 */
void provide();

} // namespace TitleFonts
