cmake_minimum_required(VERSION 3.24)
project(kpop VERSION 0.4.0 LANGUAGES CXX)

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
  Network
)

qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

find_package(KF6 REQUIRED COMPONENTS
  Config
  GlobalAccel
  GuiAddons
  Notifications
  StatusNotifierItem
  WindowSystem
)

find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBEI REQUIRED IMPORTED_TARGET libei-1.0)

option(KPOP_ENABLE_LTO "Enable Link-Time Optimization for Release builds" ON)

set(KPOP_IPO_SUPPORTED FALSE)
if(KPOP_ENABLE_LTO)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT KPOP_IPO_SUPPORTED OUTPUT KPOP_IPO_ERROR)
endif()

qt_add_library(kpop_core STATIC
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
  src/UpdateChecker.h
  src/UpdateChecker.cpp
)

target_include_directories(kpop_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(kpop_core PUBLIC
  KPOP_VERSION="${PROJECT_VERSION}"
  $<$<CONFIG:Release>:QT_NO_DEBUG_OUTPUT;QT_NO_INFO_OUTPUT>
)

qt_add_qml_module(kpop_core
  URI org.kde.kpop
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/org/kde/kpop
  NO_PLUGIN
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

target_link_libraries(kpop_core PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::DBus
  Qt6::Network
  KF6::ConfigCore
  KF6::GlobalAccel
  KF6::GuiAddons
  KF6::Notifications
  KF6::StatusNotifierItem
  PkgConfig::LIBEI
)

qt_add_executable(kpop
  src/main.cpp
)

target_compile_options(kpop_core PRIVATE
  $<$<CONFIG:Release>:-ffunction-sections -fdata-sections -fvisibility=hidden -fvisibility-inlines-hidden>
)

target_link_libraries(kpop PRIVATE
  kpop_core
  KF6::WindowSystem
  LayerShellQt::Interface
)

target_compile_options(kpop PRIVATE
  $<$<CONFIG:Release>:-ffunction-sections -fdata-sections -fvisibility=hidden -fvisibility-inlines-hidden>
)

target_link_options(kpop PRIVATE
  $<$<CONFIG:Release>:-Wl,--gc-sections -Wl,-O1 -Wl,--as-needed>
)

if(KPOP_IPO_SUPPORTED)
  set_property(TARGET kpop_core kpop PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
endif()

configure_file(
  data/org.kde.kpop.desktop.in
  ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop
  @ONLY
)

install(TARGETS kpop ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.kde.kpop.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES qml/icons/org.kde.kpop.svg DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
install(FILES config/extensions.json DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY config/actions DESTINATION ${KDE_INSTALL_DATADIR}/kpop)
install(DIRECTORY kwin-helper/ DESTINATION ${KDE_INSTALL_DATADIR}/kwin/scripts/kwin-kpop-cursor-bridge)

include(CTest)
if(BUILD_TESTING)
  find_package(Qt6 6.7 REQUIRED COMPONENTS Test)
  qt_add_executable(kpop_smoke_test
    tests/smoke_test.cpp
  )
  target_link_libraries(kpop_smoke_test PRIVATE
    kpop_core
    Qt6::Test
  )
  add_test(NAME kpop_smoke_test COMMAND $<TARGET_FILE:kpop_smoke_test>)
  set_tests_properties(kpop_smoke_test PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;KPOP_TEST_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/config/extensions.json"
  )

  find_program(DBUS_RUN_SESSION dbus-run-session)
  if(DBUS_RUN_SESSION)
    add_test(
      NAME kpop_cli_ipc_test
      COMMAND ${DBUS_RUN_SESSION} -- ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_ipc_test.sh $<TARGET_FILE:kpop>
    )
    set_tests_properties(kpop_cli_ipc_test PROPERTIES
      TIMEOUT 30
    )
  endif()
endif()

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
