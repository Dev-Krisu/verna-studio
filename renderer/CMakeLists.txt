# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: Vincent Pinon <vpinon@kde.org>, Jean-Baptiste Mardelle <jb@kdenlive.org>

set(QT_DONT_USE_QTGUI 1)
if(USE_DBUS)
    set(QT_USE_QTDBUS 1)
endif()

set(verna_render_SRCS
  verna_render.cpp
  renderjob.cpp
  ../src/lib/localeHandling.cpp
)

ecm_qt_declare_logging_category(verna_render_SRCS
    HEADER kdenlive_renderer_debug.h
    IDENTIFIER KDENLIVE_RENDERER_LOG
    CATEGORY_NAME org.verna.verna.render
    DESCRIPTION "verna"
    EXPORT KDENLIVE
)

add_executable(verna_render ${verna_render_SRCS})
ecm_mark_nongui_executable(verna_render)

# Strict warnings, consistent with vernaLib (see src/CMakeLists.txt)
target_compile_options(verna_render PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wshadow -Wno-unused-parameter>
)

target_link_libraries(verna_render
    Qt${QT_MAJOR_VERSION}::Core
    Qt${QT_MAJOR_VERSION}::Widgets
    Qt${QT_MAJOR_VERSION}::Xml
    Mlt7::mlt++)
if(NOT USE_DBUS)
    target_compile_definitions(verna_render PRIVATE NODBUS)
    target_link_libraries(verna_render Qt${QT_MAJOR_VERSION}::Network)
else()
    target_link_libraries(verna_render Qt${QT_MAJOR_VERSION}::DBus)
    target_link_libraries(verna_render Qt${QT_MAJOR_VERSION}::Network)
endif()

install(TARGETS verna_render DESTINATION ${KDE_INSTALL_BINDIR})
