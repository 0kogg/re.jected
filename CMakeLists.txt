cmake_minimum_required(VERSION 3.21)

project(REjected
    VERSION 0.1.0
    DESCRIPTION "RE:jected — Authentication failed. Capture succeeded."
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive->")
else()
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
endif()

include(CTest)
include(GNUInstallDirs)

option(REJECTED_BUILD_BACKENDS "Build hardware capture backends" ON)
option(REJECTED_BUILD_RECORDING "Build FFmpeg recording engine" ON)
option(REJECTED_BUILD_VIRTUALCAM "Build virtual camera IPC and Windows DirectShow filter" ON)
option(REJECTED_BUILD_UI "Build Qt 6 / QML desktop application" ON)
option(REJECTED_BUILD_OBS_PLUGIN "Build native OBS Studio source plugin (obs-rejected)" OFF)
option(REJECTED_REQUIRE_NATIVE_DEPS "Fail configure when optional native dependencies are missing" OFF)
option(REJECTED_RELEASE_CHANNEL "Release channel label (STABLE, INSIDER, DEV)" OFF)

set(REJECTED_CHANNEL "INSIDER" CACHE STRING "Release channel badge shown in UI/diagnostics")

add_subdirectory(src/core)

if(REJECTED_BUILD_BACKENDS)
    add_subdirectory(src/backends)
endif()

if(REJECTED_BUILD_RECORDING)
    add_subdirectory(src/recording)
endif()

if(REJECTED_BUILD_VIRTUALCAM)
    add_subdirectory(src/virtualcam)
endif()

if(REJECTED_BUILD_UI)
    find_package(Qt6 6.4 QUIET COMPONENTS Core Gui Qml Quick QuickControls2 Multimedia Svg)
    if(Qt6_FOUND)
        add_subdirectory(src/ui)
        if(TARGET rejected_backends AND TARGET rejected_recording)
            add_subdirectory(src/app)
        else()
            message(STATUS "Capture backends and recording are required for the desktop app. Skipping app target.")
        endif()
    elseif(REJECTED_REQUIRE_NATIVE_DEPS)
        message(FATAL_ERROR "Qt 6.4+ (Qml/Quick/QuickControls2/Multimedia/Svg) is required when REJECTED_REQUIRE_NATIVE_DEPS=ON.")
    else()
        message(WARNING "Qt 6.4+ (Qml/Quick/QuickControls2/Multimedia/Svg) not found; skipping rejected UI/app targets.")
    endif()
endif()

if(REJECTED_BUILD_OBS_PLUGIN)
    add_subdirectory(src/obs-plugin)
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_SOURCE_DIR}/NOTICE.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/README.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/BUILDING.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/COMPATIBILITY.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/docs/HARDWARE_SAFETY.md"
    DESTINATION "${CMAKE_INSTALL_DOCDIR}"
)
