# Mod starter with a window, a replacement for scripts/modstarter.py. Not part of the build of the engine:
#
#   cmake -S tools/modstarter -B build-modstarter -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-modstarter --parallel
#   ctest --test-dir build-modstarter
#
# ../../packaging/appimage/build.sh makes an AppImage with the engine and the starter.
cmake_minimum_required(VERSION 3.21)
project(opengothic-modstarter VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD          17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS        OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Svg LinguistTools)
qt_standard_project_setup(I18N_SOURCE_LANGUAGE de I18N_TRANSLATED_LANGUAGES en)

qt_add_library(modstarter STATIC
  src/config.cpp         src/config.h
  src/files.cpp          src/files.h
  src/gfxpack.cpp        src/gfxpack.h
  src/mods.cpp           src/mods.h
  src/options.cpp        src/options.h
  src/starter.cpp        src/starter.h
  ui/dialogs.cpp         ui/dialogs.h
  ui/folderspage.cpp     ui/folderspage.h
  ui/gothicpage.cpp      ui/gothicpage.h
  ui/mainwindow.cpp      ui/mainwindow.h
  ui/modspage.cpp        ui/modspage.h
  ui/settingspage.cpp    ui/settingspage.h
  ui/store.cpp           ui/store.h
  ui/widgets.cpp         ui/widgets.h
  )
target_include_directories(modstarter PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(modstarter PUBLIC QT_NO_CAST_TO_ASCII)
target_compile_options(modstarter PUBLIC -Wall -Wextra)
target_link_libraries(modstarter PUBLIC Qt6::Widgets Qt6::Svg)

qt_add_executable(opengothic-modstarter src/main.cpp)
target_link_libraries(opengothic-modstarter PRIVATE modstarter)
qt_add_resources(opengothic-modstarter resources PREFIX / BASE resources FILES resources/modstarter.png)
qt_add_translations(opengothic-modstarter
  SOURCE_TARGETS modstarter opengothic-modstarter
  TS_FILE_BASE   modstarter
  TS_FILE_DIR    translations
  RESOURCE_PREFIX /i18n
  # the tables of src/options.cpp
  LUPDATE_OPTIONS -tr-function-alias QT_TR_NOOP+=T
  )

include(GNUInstallDirs)
install(TARGETS opengothic-modstarter)
install(FILES packaging/opengothic-modstarter.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES resources/modstarter.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME opengothic-modstarter.png)

include(CTest)
if(BUILD_TESTING)
  # Pictures of all pages, to look at the layout without a desktop
  qt_add_executable(modstarter-grab EXCLUDE_FROM_ALL tests/grab.cpp)
  target_link_libraries(modstarter-grab PRIVATE modstarter)
  qt_add_resources(modstarter-grab resources PREFIX / BASE resources FILES resources/modstarter.png)

  find_package(Qt6 REQUIRED COMPONENTS Test)
  qt_add_executable(modstarter-window tests/window.cpp)
  target_link_libraries(modstarter-window PRIVATE modstarter Qt6::Test)
  if(NOT WIN32)
    add_test(NAME window COMMAND modstarter-window)
    set_tests_properties(window PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

    # The same steps with both starters must leave the same files
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
      add_test(NAME interop COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/interop.py $<TARGET_FILE:opengothic-modstarter>)
    endif()
  endif()
endif()
