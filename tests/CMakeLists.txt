# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: Jean-Baptiste Mardelle <jb@kdenlive.org>, Julius Künzel <julius.kuenzel@kde.org>, Eric Jiang <erjiang@alumni.iu.edu>, Vincent Pinon <vincent.pinon@asygn.com>

include_directories(..)
set(TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR})
configure_file(tests_definitions.h.in tests_definitions.h)
kde_enable_exceptions()

set(KdenliveTest_SOURCES
    avcurvetest.cpp
    audiocorrelationtest.cpp
    audiolevelstasktest.cpp
    bintest.cpp
    cachetest.cpp
    clipadjustmentstest.cpp
    cliptransitionstest.cpp
    colorscopestest.cpp
    compositiontest.cpp
    dataqueuetest.cpp
    documenttest.cpp
    dynamictrackstest.cpp
    effectstest.cpp
    effectsgrouptest.cpp
    exporttest.cpp
    ffttoolstest.cpp
    filetest.cpp # codespell:ignore filetest
    gradienteditwidgettest.cpp
    groupstest.cpp
    hidetest.cpp
    keyframetest.cpp
    magnetictimelinetest.cpp
    markertest.cpp
    mixtest.cpp
    modeltest.cpp
    movetest.cpp
    nestingtest.cpp
    projectbackuptest.cpp
    projectpathstest.cpp
    otiotest.cpp
    regressions.cpp
    rendermodeltest.cpp
    renderservertest.cpp
    replacetest.cpp
    selectionstatetest.cpp
    sequencetest.cpp
    shortcutsetstest.cpp
    snaptest.cpp
    spacertest.cpp
    startupwindowtest.cpp
    subtitlestest.cpp
    timelinepreviewtest.cpp
    timelinepreviewtestb.cpp
    tilegallerytest.cpp
    timewarptest.cpp
    titlertest.cpp
    titletexttest.cpp
    treetest.cpp
    trimmingtest.cpp
    utilstest.cpp
    wavwritertest.cpp
)

include(ECMAddTests)

# Shared test library
add_library(kdenliveTestSupport OBJECT TestMain.cpp test_utils.cpp abortutil.cpp)
target_link_libraries(kdenliveTestSupport PRIVATE vernaLib)
set_property(TARGET kdenliveTestSupport PROPERTY CXX_STANDARD 14)
target_compile_definitions(kdenliveTestSupport PRIVATE QT_FORCE_ASSERTS)

foreach(_source ${KdenliveTest_SOURCES})
  get_filename_component(_targetname ${_source} NAME_WE)
  ecm_add_test(
      ${_source}
      TEST_NAME ${_targetname}
      LINK_LIBRARIES kdenliveTestSupport vernaLib
  )
  set_property(TARGET ${_targetname} PROPERTY CXX_STANDARD 14)
endforeach()

target_sources(timelinepreviewtest PRIVATE timelinepreviewmonitor.cpp)
target_sources(timelinepreviewtestb PRIVATE timelinepreviewmonitor.cpp)

qt_add_resources(startup_icons ../src/icons.qrc)
target_sources(startupwindowtest PRIVATE ${startup_icons})
set_tests_properties(startupwindowtest PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software")
