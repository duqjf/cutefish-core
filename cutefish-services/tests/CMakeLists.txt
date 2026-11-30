cmake_minimum_required(VERSION 3.22)
project(services_tests LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(CutefishToolkit REQUIRED)
find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

set(SERVICES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_executable(crash-dialog-test crash_dialog_test.cpp ${SERVICES_DIR}/crash/crashdialog.cpp
               ${SERVICES_DIR}/crash/coredump.cpp)
target_include_directories(crash-dialog-test PRIVATE ${SERVICES_DIR}/crash)
target_link_libraries(crash-dialog-test PRIVATE Cutefish::Toolkit GTest::gtest)
add_test(NAME crash-dialog COMMAND crash-dialog-test)

add_executable(coredump-test coredump_test.cpp ${SERVICES_DIR}/crash/coredump.cpp)
target_include_directories(coredump-test PRIVATE ${SERVICES_DIR}/crash)
target_link_libraries(coredump-test PRIVATE Cutefish::Toolkit GTest::gtest_main)
add_test(NAME coredump COMMAND coredump-test)

find_package(PkgConfig REQUIRED)
pkg_check_modules(WaylandServer REQUIRED IMPORTED_TARGET wayland-server)
add_subdirectory(${SERVICES_DIR}/clipboard clipboard)
pkg_get_variable(protocols wayland-protocols pkgdatadir)
pkg_get_variable(scanner wayland-scanner wayland_scanner)
set(xml ${protocols}/staging/ext-data-control/ext-data-control-v1.xml)
set(server_header ${CMAKE_CURRENT_BINARY_DIR}/ext-data-control-v1-server-protocol.h)
add_custom_command(OUTPUT ${server_header}
    COMMAND ${scanner} server-header ${xml} ${server_header}
    DEPENDS ${xml} VERBATIM)
add_executable(clipboard-test clipboard_test.cpp ${server_header}
    ${SERVICES_DIR}/vdagent/selectionfilter.cpp
    ${SERVICES_DIR}/vdagent/waylandguestclipboard.cpp)
target_include_directories(clipboard-test PRIVATE ${SERVICES_DIR} ${CMAKE_CURRENT_BINARY_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}/clipboard/protocols)
target_link_libraries(clipboard-test PRIVATE cutefish-clipboard-backend PkgConfig::WaylandServer GTest::gtest_main)
target_link_options(clipboard-test PRIVATE -Wl,--wrap=wl_display_connect)
add_test(NAME clipboard COMMAND clipboard-test)
set_tests_properties(clipboard PROPERTIES TIMEOUT 15)
pkg_check_modules(TestGlib REQUIRED IMPORTED_TARGET glib-2.0)
add_executable(gtk-settings-test gtk_settings_test.cpp ${SERVICES_DIR}/appearance/gtksettings.cpp
               ${SERVICES_DIR}/log.cpp ${SERVICES_DIR}/../common/gsettings_keyfile.cpp)
target_include_directories(gtk-settings-test PRIVATE ${SERVICES_DIR} ${SERVICES_DIR}/..)
target_compile_definitions(gtk-settings-test PRIVATE CUTEFISH_GTK_CSS_DIR="${SERVICES_DIR}/appearance/gtk")
target_link_libraries(gtk-settings-test PRIVATE Cutefish::Toolkit PkgConfig::TestGlib GTest::gtest_main)
add_test(NAME gtk-settings COMMAND gtk-settings-test)
