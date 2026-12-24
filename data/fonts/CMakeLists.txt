# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: 2026 Verna Studio contributors

# The fonts of the styles in the Text panel (src/titler/textstyles.cpp), all with the letters of the European languages
file(GLOB FONTS CONFIGURE_DEPENDS *.ttf)
install(FILES ${FONTS} DESTINATION ${KDE_INSTALL_DATADIR}${DATA_INSTALL_PREFIX}/fonts)
install(DIRECTORY licenses DESTINATION ${KDE_INSTALL_DATADIR}${DATA_INSTALL_PREFIX}/fonts)
