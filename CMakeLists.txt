cmake_minimum_required(VERSION 3.20)
project(SmallTeamTaskManagementSystem VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

function(enable_project_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

option(TEAM_BOARD_BUILD_SHARED "Build the board library as a shared library" OFF)
set(team_board_library_type STATIC)
if(TEAM_BOARD_BUILD_SHARED)
    set(team_board_library_type SHARED)
endif()
add_library(team_board ${team_board_library_type} src/model.cpp src/storage.cpp)
set_target_properties(team_board PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
target_include_directories(team_board PUBLIC include)
target_compile_features(team_board PUBLIC cxx_std_20)
enable_project_warnings(team_board)

add_executable(team-board src/main.cpp)
target_link_libraries(team-board PRIVATE team_board)
enable_project_warnings(team-board)
if(MINGW)
    target_link_options(team-board PRIVATE -municode)
endif()

option(TEAM_BOARD_BUILD_QT "Build the Qt Widgets desktop application" ON)
if(TEAM_BOARD_BUILD_QT)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

    add_library(team_board_widgets STATIC
        src/qt/board_window.hpp src/qt/board_window.cpp
        src/qt/item_editor.hpp src/qt/item_editor.cpp)
    set_target_properties(team_board_widgets PROPERTIES AUTOMOC ON)
    target_include_directories(team_board_widgets PUBLIC src/qt)
    target_link_libraries(team_board_widgets PUBLIC team_board Qt6::Widgets)
    enable_project_warnings(team_board_widgets)

    qt_add_executable(team-board-qt WIN32 MACOSX_BUNDLE src/qt/main.cpp)
    target_link_libraries(team-board-qt PRIVATE team_board_widgets)
    enable_project_warnings(team-board-qt)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(GTest 1.15 CONFIG QUIET)
    if(NOT GTest_FOUND)
        include(FetchContent)
        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()
        set(gtest_force_shared_crt ON CACHE BOOL "Use the same MSVC runtime as the application" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "Skip installing GoogleTest with the application" FORCE)
        FetchContent_Declare(googletest
            URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.15.2
            URL_HASH SHA256=7b42b4d6ed48810c5362c265a17faebe90dc2373c885e5216439d37927f02926)
        FetchContent_MakeAvailable(googletest)
    endif()
    add_executable(team-board-tests tests/model_tests.cpp)
    target_link_libraries(team-board-tests PRIVATE team_board GTest::gtest_main)
    enable_project_warnings(team-board-tests)

    include(GoogleTest)
    gtest_discover_tests(team-board-tests)
    add_test(NAME cli_round_trip
        COMMAND ${CMAKE_COMMAND}
            "-DAPP=$<TARGET_FILE:team-board>"
            "-DTEST_DIR=${CMAKE_CURRENT_BINARY_DIR}/cli test data"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_round_trip.cmake")

    if(TEAM_BOARD_BUILD_QT)
        find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
        add_executable(team-board-qt-tests tests/qt_tests.cpp)
        set_target_properties(team-board-qt-tests PROPERTIES AUTOMOC ON)
        target_link_libraries(team-board-qt-tests PRIVATE team_board_widgets Qt6::Test)
        enable_project_warnings(team-board-qt-tests)

        foreach(case IN ITEMS taskWorkflow bugAndFilters rejectedEdit duplicateSavedItem dragTransitions sharedSnapshot)
            add_test(NAME qt_${case} COMMAND team-board-qt-tests ${case})
            set_tests_properties(qt_${case} PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
        endforeach()
    endif()
endif()

find_package(Doxygen QUIET)
if(Doxygen_FOUND)
    add_custom_target(documentation
        COMMAND Doxygen::doxygen "${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Building the offline Team Board API reference")
endif()
