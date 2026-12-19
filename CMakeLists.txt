cmake_minimum_required(VERSION 3.21)
project(RBFiles VERSION 0.1.0 LANGUAGES CXX)

# RB-Files: a file manager for Linux, Windows, macOS and RBI OS, in E_DX Rose.
# https://github.com/Edx-X11/RB-Files (MIT)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
if(NOT RBFILES_VERSION)
  file(READ ${CMAKE_CURRENT_SOURCE_DIR}/VERSION RBFILES_VERSION)
  string(STRIP "${RBFILES_VERSION}" RBFILES_VERSION)
endif()

option(RBFILES_BUILD_APP "Build the Qt window (needs Qt 6)" ON)
option(RBFILES_BUILD_TESTS "Build the tests" ON)

# the core: ZIP, DEFLATE, SHA-256, JSON, .rbicrate checks and file helpers. No Qt, no zlib.
add_library(rbfiles_core STATIC
  src/core/inflate.cpp src/core/sha256.cpp src/core/zip.cpp src/core/json.cpp src/core/crate.cpp src/core/files.cpp
  src/core/unpack.cpp src/core/update.cpp)
target_include_directories(rbfiles_core PUBLIC src/core)
if(MSVC)
  target_compile_options(rbfiles_core PRIVATE /W4 /utf-8)
  target_compile_definitions(rbfiles_core PUBLIC _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(rbfiles_core PRIVATE -Wall -Wextra)
endif()

if(RBFILES_BUILD_TESTS)
  enable_testing()
  add_executable(core_tests tests/core_tests.cpp)
  target_link_libraries(core_tests PRIVATE rbfiles_core)
  target_compile_definitions(core_tests PRIVATE RBFILES_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
  if(MSVC)
    target_compile_options(core_tests PRIVATE /utf-8)
  endif()
  add_test(NAME core COMMAND core_tests)
endif()

if(RBFILES_BUILD_APP)
  find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg Network)
  set(CMAKE_AUTOMOC ON)
  set(APP_SOURCES
    src/app/main.cpp src/app/mainwindow.cpp src/app/sidebar.cpp src/app/pathbar.cpp src/app/infopanel.cpp
    src/app/iconprovider.cpp src/app/fileops.cpp src/app/theme.cpp src/app/thumbnails.cpp src/app/updater.cpp)
  if(WIN32)
    list(APPEND APP_SOURCES data/rb-files.rc)
  endif()
  if(APPLE)
    # an app bundle, RB-Files.app, with its icon in Resources
    set_source_files_properties(data/rb-files.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    list(APPEND APP_SOURCES data/rb-files.icns)
  endif()
  add_executable(rb-files WIN32 MACOSX_BUNDLE ${APP_SOURCES})
  if(APPLE)
    set_target_properties(rb-files PROPERTIES
      OUTPUT_NAME "RB-Files"
      MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in
      MACOSX_BUNDLE_BUNDLE_NAME "RB-Files"
      MACOSX_BUNDLE_GUI_IDENTIFIER "xyz.etworks.rbfiles"
      MACOSX_BUNDLE_ICON_FILE "rb-files.icns"
      MACOSX_BUNDLE_BUNDLE_VERSION "${RBFILES_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${RBFILES_VERSION}")
  endif()
  target_link_libraries(rb-files PRIVATE rbfiles_core Qt6::Widgets Qt6::Svg Qt6::Network)
  # A distribution's package sets this to the package manager's name (pacman): RB-Files then leaves updates to it.
  set(RBFILES_PACKAGED "" CACHE STRING "Name of the package manager that updates RB-Files, if any")
  if(RBFILES_PACKAGED)
    target_compile_definitions(rb-files PRIVATE RBFILES_PACKAGED="${RBFILES_PACKAGED}")
  endif()
  target_compile_definitions(rb-files PRIVATE RBFILES_VERSION="${RBFILES_VERSION}")
  if(MSVC)
    target_compile_options(rb-files PRIVATE /utf-8)
  endif()

  # The RBiPlane icon themes (Rose and Dawn), so RB-Files looks the same everywhere, even on Windows
  file(GLOB_RECURSE ICON_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/data/icons
    ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/*.svg ${CMAKE_CURRENT_SOURCE_DIR}/data/icons/*/index.theme)
  set(ICON_PATHS "")
  foreach(f ${ICON_FILES})
    list(APPEND ICON_PATHS data/icons/${f})
  endforeach()
  qt_add_resources(rb-files "icons" PREFIX "/icons" BASE data/icons FILES ${ICON_PATHS})
  qt_add_resources(rb-files "app" PREFIX "/" BASE data FILES data/rb-files.svg)

  include(GNUInstallDirs)
  install(TARGETS rb-files RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
  if(UNIX AND NOT APPLE)
    install(FILES data/rb-files.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES data/rb-files.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/rb-files)
  endif()
endif()
