cmake_minimum_required(VERSION 3.24)
project(g102-hub VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    Widgets
    DBus
    Test
)

qt_standard_project_setup()
if(COMMAND qt_policy)
    qt_policy(SET QTP0001 NEW)
    qt_policy(SET QTP0004 NEW)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(HIDAPI REQUIRED IMPORTED_TARGET hidapi-hidraw)

# Core HID++ 2.0 & G102 LIGHTSYNC static library
add_library(g102_hid STATIC
    src/hid/Crc16.h
    src/hid/HidTransport.h
    src/hid/HidTransport.cpp
    src/hid/Hidpp20.h
    src/hid/Hidpp20.cpp
    src/hid/G102Protocol.h
    src/hid/G102Protocol.cpp
)
target_include_directories(g102_hid PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(g102_hid PUBLIC PkgConfig::HIDAPI Qt6::Core Qt6::Gui)

# Main Qt6/QML desktop application
qt_add_executable(g102-hub
    src/main.cpp
    src/core/HidKeyMap.h
    src/core/ProfileTypes.h
    src/core/ProfileManager.h
    src/core/ProfileManager.cpp
    src/core/SoftwareRgbEngine.h
    src/core/SoftwareRgbEngine.cpp
    src/core/SoftwareInputEngine.h
    src/core/SoftwareInputEngine.cpp
    src/core/ActiveWindowService.h
    src/core/ActiveWindowService.cpp
    src/core/AppController.h
    src/core/AppController.cpp
    src/ui/TrayManager.h
    src/ui/TrayManager.cpp
)

qt_add_qml_module(g102-hub
    URI G102Hub
    VERSION 1.0
    QML_FILES
        src/qml/Main.qml
        src/qml/components/MouseCanvas.qml
        src/qml/pages/SensitivityPage.qml
        src/qml/pages/LightingPage.qml
        src/qml/pages/AssignmentsPage.qml
        src/qml/pages/ProfilesPage.qml
)

target_link_libraries(g102-hub PRIVATE
    g102_hid
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    Qt6::DBus
)

# CLI probe & diagnostic tool (read-only by default)
add_executable(g102-probe
    src/cli/probe_main.cpp
)
target_link_libraries(g102-probe PRIVATE g102_hid)

# Unit tests
enable_testing()
add_executable(test_protocol
    tests/test_protocol.cpp
    src/core/ProfileManager.cpp
)
target_link_libraries(test_protocol PRIVATE g102_hid Qt6::Test)
add_test(NAME test_protocol COMMAND test_protocol)

# System install rules (used by Arch PKGBUILD)
include(GNUInstallDirs)
install(TARGETS g102-hub g102-probe RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/g102-hub.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/70-g102-hub.rules DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d)
install(DIRECTORY kwin-script/ DESTINATION ${CMAKE_INSTALL_DATADIR}/kwin/scripts/g102hub-window-watcher)
