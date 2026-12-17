cmake_minimum_required(VERSION 3.21)
project(alinear VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Gui Network Quick QuickControls2 WaylandClient)
find_package(LayerShellQt 6.6 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Wayland REQUIRED IMPORTED_TARGET wayland-client)

add_executable(alinear
    src/main.cpp src/backend.cpp src/layoutstore.cpp src/outputs.cpp src/wayland.cpp
    src/theme.cpp src/translator.cpp src/resources.qrc)
target_compile_options(alinear PRIVATE -Wall -Wextra)
target_include_directories(alinear PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(alinear PRIVATE
    Qt6::Gui Qt6::Network Qt6::Quick Qt6::QuickControls2 Qt6::WaylandClient
    LayerShellQt::Interface PkgConfig::Wayland)
if(Qt6_VERSION VERSION_GREATER_EQUAL 6.12)
    qt_policy(SET QTP0006 NEW)
endif()
qt6_generate_wayland_protocol_client_sources(alinear FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/wlr-output-management-unstable-v1.xml)

include(GNUInstallDirs)
install(TARGETS alinear RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/alinear.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/alinear.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/alinear)
