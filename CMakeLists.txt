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

# CLI probe & diagnostic tool (read-only by default)
add_executable(g102-probe
    src/cli/probe_main.cpp
)
target_link_libraries(g102-probe PRIVATE g102_hid)

# Unit tests
enable_testing()
add_executable(test_protocol
    tests/test_protocol.cpp
)
target_link_libraries(test_protocol PRIVATE g102_hid Qt6::Test)
add_test(NAME test_protocol COMMAND test_protocol)
