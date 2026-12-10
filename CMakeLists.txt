cmake_minimum_required(VERSION 3.24)
project(kpop VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)

find_package(Qt6 6.7 REQUIRED COMPONENTS
  Core
  Gui
  Widgets
  Qml
  Quick
  QuickControls2
  DBus
  Test
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

find_package(KF6 REQUIRED COMPONENTS
  CoreAddons
  GlobalAccel
  GuiAddons
  Notifications
  StatusNotifierItem
)

find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBEI REQUIRED IMPORTED_TARGET libei-1.0)

add_library(kpop_core STATIC
  src/ConfigManager.h
  src/ConfigManager.cpp
  src/EiKeyInjector.h
  src/EiKeyInjector.cpp
  src/SelectionMonitor.h
  src/SelectionMonitor.cpp
  src/ActionRunner.h
  src/ActionRunner.cpp
)

target_include_directories(kpop_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(kpop_core PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::DBus
  KF6::CoreAddons
  KF6::GuiAddons
  KF6::Notifications
  PkgConfig::LIBEI
)

qt_add_executable(kpop
  src/main.cpp
  src/TrayController.h
  src/TrayController.cpp
)

qt_add_qml_module(kpop
  URI org.kde.kpop
  VERSION 1.0
  QML_FILES
    qml/PopBar.qml
    qml/SettingsWindow.qml
  RESOURCES
    qml/icons/markdown.svg
    qml/icons/count.svg
    qml/icons/dots-vertical.svg
)

target_link_libraries(kpop PRIVATE
  kpop_core
  Qt6::Widgets
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  KF6::GlobalAccel
  KF6::StatusNotifierItem
  LayerShellQt::Interface
)

if(BUILD_TESTING)
  add_executable(test_kpop_core
    tests/test_kpop_core.cpp
  )
  target_compile_definitions(test_kpop_core PRIVATE
    KPOP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  )
  target_link_libraries(test_kpop_core PRIVATE
    kpop_core
    Qt6::Test
  )
  add_test(NAME test_kpop_core COMMAND test_kpop_core)
endif()

configure_file(
  data/org.kde.kpop.desktop.in
  ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop
  @ONLY
)

install(TARGETS kpop ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES config/extensions.json DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY examples DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(FILES systemd/kpop.service DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
