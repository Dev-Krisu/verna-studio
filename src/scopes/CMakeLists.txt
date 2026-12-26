# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: Jean-Baptiste Mardelle <jb@kdenlive.org>

add_subdirectory(colorscopes)
add_subdirectory(audioscopes)
set(verna_SRCS
  ${verna_SRCS}
  scopes/scopemanager.cpp
  scopes/abstractscopewidget.cpp
  scopes/scopepanel.cpp
  PARENT_SCOPE)

