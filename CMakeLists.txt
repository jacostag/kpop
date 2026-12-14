cmake_minimum_required(VERSION 3.24)
project(kpop VERSION 0.1.4 LANGUAGES CXX)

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
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

find_package(KF6 REQUIRED COMPONENTS
  Config
  CoreAddons
  GlobalAccel
  GuiAddons
  Notifications
  StatusNotifierItem
)

find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBEI REQUIRED IMPORTED_TARGET libei-1.0)

qt_add_executable(kpop
  src/main.cpp
  src/ConfigManager.h
  src/ConfigManager.cpp
  src/EiKeyInjector.h
  src/EiKeyInjector.cpp
  src/SelectionMonitor.h
  src/SelectionMonitor.cpp
  src/ActionRunner.h
  src/ActionRunner.cpp
  src/TrayController.h
  src/TrayController.cpp
  src/TintedIconProvider.h
  src/TintedIconProvider.cpp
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
    qml/icons/org.kde.kpop.svg
    qml/icons/tray-enabled-light.svg
    qml/icons/tray-enabled-dark.svg
    qml/icons/tray-disabled-light.svg
    qml/icons/tray-disabled-dark.svg
)

target_link_libraries(kpop PRIVATE
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::DBus
  KF6::ConfigCore
  KF6::CoreAddons
  KF6::GlobalAccel
  KF6::GuiAddons
  KF6::Notifications
  KF6::StatusNotifierItem
  LayerShellQt::Interface
  PkgConfig::LIBEI
)

configure_file(
  data/org.kde.kpop.desktop.in
  ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop
  @ONLY
)

configure_file(
  systemd/kpop.service.in
  ${CMAKE_CURRENT_BINARY_DIR}/kpop.service
  @ONLY
)

install(TARGETS kpop ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES qml/icons/org.kde.kpop.svg DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
install(FILES config/extensions.json DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY config/actions DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY examples DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY kwin-helper/ DESTINATION ${KDE_INSTALL_DATADIR}/kwin/scripts/kwin-kpop-cursor-bridge)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/kpop.service DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})

include(CTest)
if(BUILD_TESTING)
  add_test(NAME kpop_smoke_test COMMAND $<TARGET_FILE:kpop> --smoke-test)
  set_tests_properties(kpop_smoke_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;KPOP_TEST_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/config/extensions.json"
  )
endif()

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
