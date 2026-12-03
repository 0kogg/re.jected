if(NOT TARGET rejected_backends)
    message(STATUS "Capture backends disabled. Skipping the optional obs-rejected module.")
    return()
endif()

set(OBS_SOURCE_DIR "" CACHE PATH "OBS Studio source or configured build tree")

if(NOT TARGET OBS::libobs AND NOT TARGET libobs)
    find_package(libobs QUIET CONFIG HINTS
        "${OBS_SOURCE_DIR}"
        "${OBS_SOURCE_DIR}/build"
    )
endif()

if(TARGET OBS::libobs)
    set(rejected_obs_library OBS::libobs)
elseif(TARGET libobs)
    set(rejected_obs_library libobs)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(REJECTED_LIBOBS QUIET IMPORTED_TARGET libobs)
    endif()
    if(NOT TARGET PkgConfig::REJECTED_LIBOBS)
        if(REJECTED_REQUIRE_NATIVE_DEPS)
            message(FATAL_ERROR "libobs not found while building obs-rejected with REJECTED_REQUIRE_NATIVE_DEPS=ON.")
        endif()
        message(STATUS "libobs not found. Skipping the optional obs-rejected module.")
        return()
    endif()
    set(rejected_obs_library PkgConfig::REJECTED_LIBOBS)
endif()

# The module links the project static libraries on ELF platforms.
set_target_properties(rejected_core rejected_backends PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(obs-rejected MODULE obs-rejected.cpp)
set_target_properties(obs-rejected PROPERTIES PREFIX "")
if(APPLE)
    set_target_properties(obs-rejected PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION plugin
        MACOSX_BUNDLE_GUI_IDENTIFIER org.rejected.capture.obs
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
endif()
target_compile_features(obs-rejected PRIVATE cxx_std_20)
target_link_libraries(obs-rejected PRIVATE
    rejected_core rejected_backends "${rejected_obs_library}"
)

include(GNUInstallDirs)
set(REJECTED_OBS_PLUGIN_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/obs-plugins" CACHE STRING
    "Install destination for obs-rejected relative to CMAKE_INSTALL_PREFIX")
install(TARGETS obs-rejected
    LIBRARY DESTINATION "${REJECTED_OBS_PLUGIN_INSTALL_DIR}"
    RUNTIME DESTINATION "${REJECTED_OBS_PLUGIN_INSTALL_DIR}"
)
