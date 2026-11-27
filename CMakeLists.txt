cmake_minimum_required(VERSION 3.24)
project(omasnap LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The release tag is the version: git describe in a checkout, or the directory
# name of a GitHub release tarball (omasnap-1.26.0). Pass -DOMASNAP_VERSION to
# override it.
set(OMASNAP_VERSION "" CACHE STRING "Version to report; derived from the release tag when empty")
if(NOT OMASNAP_VERSION AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
  find_package(Git QUIET)
  if(GIT_FOUND)
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" describe --tags --match "v[0-9]*"
      WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
      OUTPUT_VARIABLE OMASNAP_VERSION
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    string(REGEX REPLACE "^v" "" OMASNAP_VERSION "${OMASNAP_VERSION}")
  endif()
endif()
get_filename_component(omasnap_source_name "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
if(NOT OMASNAP_VERSION AND omasnap_source_name MATCHES "^omasnap-([0-9]+(\\.[0-9]+)*)$")
  set(OMASNAP_VERSION "${CMAKE_MATCH_1}")
endif()
if(NOT OMASNAP_VERSION)
  set(OMASNAP_VERSION "1.0.0-win")
endif()
message(STATUS "omasnap version: ${OMASNAP_VERSION}")

# Qt6 dependencies
find_package(Qt6 REQUIRED COMPONENTS Concurrent Core Gui Network Widgets)
find_package(Qt6 OPTIONAL_COMPONENTS Test)

# Optional dependencies
find_package(libdeflate CONFIG QUIET)

# Collect all engine and platform sources (excluding main entry points)
file(GLOB_RECURSE omasnap_sources CONFIGURE_DEPENDS
  src/*.cpp
  src/*.hpp
)
list(REMOVE_ITEM omasnap_sources
  "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/stitch-replay.cpp"
)

add_library(omasnap_core STATIC ${omasnap_sources})

# Embedded font assets
qt_add_resources(omasnap_core "capture-fonts"
  PREFIX "/fonts"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets"
  FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Neucha.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/JetBrainsMono-Regular.ttf"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/InterDisplay-SemiBold.ttf"
)

target_include_directories(omasnap_core PUBLIC
  "${CMAKE_CURRENT_BINARY_DIR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_compile_features(omasnap_core PUBLIC cxx_std_20)

if(MSVC)
  target_compile_options(omasnap_core PUBLIC /W4 /permissive- /utf-8 /EHsc /Zc:__cplusplus)
else()
  target_compile_options(omasnap_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(omasnap_core PUBLIC
  Qt6::Concurrent
  Qt6::Core
  Qt6::Gui
  Qt6::Network
  Qt6::Widgets
)

if(WIN32)
  target_link_libraries(omasnap_core PUBLIC
    dwmapi
    dxgi
    d3d11
    user32
    gdi32
    shell32
    ole32
    shcore
  )
endif()

if(TARGET libdeflate::libdeflate)
  target_link_libraries(omasnap_core PUBLIC libdeflate::libdeflate)
  target_compile_definitions(omasnap_core PUBLIC HAVE_LIBDEFLATE)
endif()

# Precompiled headers for faster compilation
target_precompile_headers(omasnap_core PRIVATE
  "$<$<COMPILE_LANGUAGE:CXX>:<QtWidgets/QWidget$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtWidgets/QApplication$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QPainter$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QPainterPath$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QImage$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QPixmap$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QFontDatabase$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QMouseEvent$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QKeyEvent$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtGui/QWheelEvent$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtConcurrent/QtConcurrentRun$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QFutureWatcher$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QProcess$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QFile$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QDir$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QFileInfo$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QJsonObject$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QJsonArray$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QJsonDocument$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QTimer$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QString$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<QtCore/QVector$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<algorithm$<ANGLE-R>>"
  "$<$<COMPILE_LANGUAGE:CXX>:<cmath$<ANGLE-R>>"
)

# Main executable target
set(OMASNAP_EXTRA_SOURCES "")
if(WIN32)
  list(APPEND OMASNAP_EXTRA_SOURCES
    resources/omasnap.rc
    resources/omasnap.manifest
  )
endif()

qt_add_executable(omasnap WIN32 src/main.cpp ${OMASNAP_EXTRA_SOURCES})
target_compile_definitions(omasnap PRIVATE OMASNAP_VERSION="${OMASNAP_VERSION}")
target_link_libraries(omasnap PRIVATE omasnap_core)
target_precompile_headers(omasnap REUSE_FROM omasnap_core)

if(MSVC)
  set_target_properties(omasnap PROPERTIES
    VS_DPI_AWARE "PerMonitorHighDPIAware"
  )
endif()

# Replay tool for stitch debugging
add_executable(stitch-replay src/stitch-replay.cpp)
target_link_libraries(stitch-replay PRIVATE omasnap_core)

# Smoke test suite
if(TARGET Qt6::Test)
  enable_testing()
  file(GLOB omasnap_test_sources CONFIGURE_DEPENDS tests/*.cpp tests/*.hpp)
  add_executable(omasnap_tests ${omasnap_test_sources})
  target_link_libraries(omasnap_tests PRIVATE omasnap_core Qt6::Test)
  target_precompile_headers(omasnap_tests REUSE_FROM omasnap_core)
  add_test(NAME omasnap_tests COMMAND omasnap_tests)

  # On Windows (MSYS2/MinGW) the runtime DLLs live in the MSYS2 ucrt64 bin dir
  # and Qt plugins live under share/qt6/plugins.  Pass both via ENVIRONMENT so
  # ctest can find them without requiring a separate windeployqt step.
  if(WIN32)
    set(_msys2_bin "C:/msys64/ucrt64/bin")
    set(_qt_plugins "C:/msys64/ucrt64/share/qt6/plugins")
    # ENVIRONMENT items are separated by semicolons; PATH uses path_list_sep.
    # We use cmake_path_list to allow MSYS2 bin to be prepended to %PATH%.
    set_tests_properties(omasnap_tests PROPERTIES
      ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${_msys2_bin}"
        "QT_PLUGIN_PATH=set:${_qt_plugins}"
        "QT_QPA_PLATFORM=set:offscreen"
    )
  else()
    set_tests_properties(omasnap_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endif()
endif()

# Installation
include(GNUInstallDirs)
install(TARGETS omasnap RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES assets/OFL.txt DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/omasnap" RENAME Neucha-OFL.txt)
install(FILES assets/JetBrainsMono-OFL.txt assets/Inter-OFL.txt assets/Lucide-ISC.txt DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/omasnap")
install(FILES omasnap.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
