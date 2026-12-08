# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.20)
project(OpticBook4800BookScan VERSION 0.1.68 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(SANE REQUIRED IMPORTED_TARGET sane-backends)
# Private implementation targets are linked into the executable, not installed.
# Distribution CMake macros may enable BUILD_SHARED_LIBS globally.
add_library(scanner_core STATIC src/sane/Scanner.cpp)
target_include_directories(scanner_core PUBLIC src/sane)
target_link_libraries(scanner_core PUBLIC PkgConfig::SANE)
add_library(page_core STATIC src/session/Page.cpp src/session/Tone.cpp)
target_include_directories(page_core PUBLIC src/session)
target_link_libraries(page_core PUBLIC scanner_core Qt6::Gui)
add_library(scanner_ui STATIC
    src/ui/MainWindow.cpp
    src/ui/AboutDialog.cpp src/ui/FormatSettingsDialog.cpp src/ui/SettingsDialog.cpp
    src/ui/Appearance.cpp src/ui/FooterLabel.cpp src/ui/ActivitySpinner.cpp
    src/ui/ImageView.cpp src/ui/Worker.cpp src/ui/LiveImage.cpp src/ui/UnixSignals.cpp
    resources/toolbar.qrc resources/styles.qrc)
target_include_directories(scanner_ui PUBLIC src/ui)
target_link_libraries(scanner_ui PUBLIC page_core Qt6::Widgets PRIVATE Threads::Threads)
add_executable(opticbook4800-book-scan src/main.cpp)
target_compile_definitions(opticbook4800-book-scan PRIVATE OPTICBOOK_BOOK_SCAN_VERSION="${PROJECT_VERSION}")
target_link_libraries(opticbook4800-book-scan PRIVATE scanner_ui)
foreach(target scanner_core page_core scanner_ui opticbook4800-book-scan)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
include(GNUInstallDirs)
install(TARGETS opticbook4800-book-scan RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES resources/opticbook4800-book-scan.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
install(FILES resources/io.github.egofree71.opticbook4800_book_scan.metainfo.xml DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
install(FILES resources/icons/application.svg DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps" RENAME opticbook4800-book-scan.svg)
install(FILES resources/icons/application.png DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/96x96/apps" RENAME opticbook4800-book-scan.png)
include(CTest)
if(BUILD_TESTING)
    add_executable(standby_policy_tests tests/standby_policy_tests.cpp)
    target_include_directories(standby_policy_tests PRIVATE src/ui)
    add_test(NAME standby_policy_tests COMMAND standby_policy_tests)
    add_executable(tone_tests tests/tone_tests.cpp)
    target_link_libraries(tone_tests PRIVATE page_core)
    add_test(NAME tone_tests COMMAND tone_tests)
    add_executable(page_tests tests/page_tests.cpp)
    target_link_libraries(page_tests PRIVATE page_core)
    target_link_options(page_tests PRIVATE -Wl,--wrap=fsync)
    add_test(NAME page_tests COMMAND page_tests)
    add_executable(scan_preview_tests tests/scan_preview_tests.cpp)
    target_link_libraries(scan_preview_tests PRIVATE scanner_ui)
    add_test(NAME scan_preview_tests COMMAND scan_preview_tests)
    add_executable(scanner_smoke tests/scanner_smoke.cpp)
    target_link_libraries(scanner_smoke PRIVATE scanner_core)
    # Compile the same Scanner source into the test executable so wrapping
    # cannot be bypassed by a shared scanner_core build.
    add_executable(scanner_validation_tests tests/scanner_validation_tests.cpp src/sane/Scanner.cpp)
    target_include_directories(scanner_validation_tests PRIVATE src/sane)
    target_link_libraries(scanner_validation_tests PRIVATE PkgConfig::SANE Threads::Threads)
    target_compile_options(scanner_validation_tests PRIVATE -Wall -Wextra -Wpedantic)
    # Completely intercept SANE session and acquisition calls for defensive tests.
    target_link_options(scanner_validation_tests PRIVATE
        -Wl,--wrap=sane_init -Wl,--wrap=sane_exit -Wl,--wrap=sane_get_devices
        -Wl,--wrap=sane_open -Wl,--wrap=sane_close -Wl,--wrap=sane_get_option_descriptor
        -Wl,--wrap=sane_control_option -Wl,--wrap=sane_get_parameters
        -Wl,--wrap=sane_start -Wl,--wrap=sane_read -Wl,--wrap=sane_cancel)
    add_test(NAME scanner_validation_tests COMMAND scanner_validation_tests)
    set_tests_properties(scanner_validation_tests PROPERTIES TIMEOUT 35)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_executable(appearance_tests tests/appearance_tests.cpp)
    target_link_libraries(appearance_tests PRIVATE scanner_ui Qt6::Test)
    add_test(NAME appearance_tests COMMAND appearance_tests)
    set_tests_properties(appearance_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(image_view_tests tests/image_view_tests.cpp)
    target_link_libraries(image_view_tests PRIVATE scanner_ui Qt6::Test)
    add_test(NAME image_view_tests COMMAND image_view_tests)
    set_tests_properties(image_view_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_executable(gui_smoke tests/gui_smoke.cpp)
    target_link_libraries(gui_smoke PRIVATE scanner_ui Qt6::Test)
    # GUI-only SANE call instrumentation and fault fixtures.
    target_link_options(gui_smoke PRIVATE -Wl,--wrap=sane_control_option -Wl,--wrap=sane_start
        -Wl,--wrap=sane_get_devices -Wl,--wrap=sane_open -Wl,--wrap=sane_exit -Wl,--wrap=sane_get_parameters)
    set(OPTICBOOK4800_SIMULATION_DRIVER "" CACHE PATH "Path to the driver source for isolated integration tests")
    set(simulation_script "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_simulation.sh")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${simulation_script}")
    if(OPTICBOOK4800_SIMULATION_DRIVER)
        add_test(NAME simulation.prepare COMMAND bash "${simulation_script}"
            --prepare "${OPTICBOOK4800_SIMULATION_DRIVER}")
        set_tests_properties(simulation.prepare PROPERTIES
            FIXTURES_SETUP simulation_backend TIMEOUT 180 LABELS simulation)
    endif()
    # Discover the manifest from the same script that supplies scenario fixtures.
    foreach(kind IN ITEMS offline simulation)
        execute_process(COMMAND bash "${simulation_script}" --list "${kind}"
            OUTPUT_VARIABLE scenarios OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
        string(REPLACE "\n" ";" scenarios "${scenarios}")
        foreach(scenario IN LISTS scenarios)
            if(kind STREQUAL "offline")
                set(test_name "gui_offline.${scenario}")
            else()
                set(test_name "simulation.${scenario}")
            endif()
            add_test(NAME "${test_name}" COMMAND bash "${simulation_script}" --run
                "${scenario}" "${OPTICBOOK4800_SIMULATION_DRIVER}" "${CMAKE_CURRENT_BINARY_DIR}")
            set_tests_properties("${test_name}" PROPERTIES LABELS "${kind}"
                SKIP_RETURN_CODE 77 TIMEOUT 75)
            if(kind STREQUAL "simulation" AND OPTICBOOK4800_SIMULATION_DRIVER)
                set_tests_properties("${test_name}" PROPERTIES FIXTURES_REQUIRED simulation_backend)
            endif()
        endforeach()
    endforeach()
endif()
