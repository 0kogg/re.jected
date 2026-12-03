option(REJECTED_ENABLE_LIBUSB "Enable libusb support for direct USB capture" ON)
option(REJECTED_ENABLE_QT_MULTIMEDIA "Enable Qt Multimedia camera and audio capture" ON)
option(REJECTED_ENABLE_V4L2 "Enable the Linux avmcv710 V4L2 driver backend" ON)
option(REJECTED_ENABLE_ALSA "Enable ALSA audio with the Linux native backend" ON)

add_library(rejected_backends STATIC
    BackendRegistry.cpp
    avermedia/AvermediaLgxBackend.cpp
    avermedia/BootstrapData.cpp
    avermedia/FrameParser.cpp
    elgato/ElgatoResearchBackend.cpp
    native/NativeBackend.cpp
    uvc/UvcBackend.cpp
)
target_include_directories(rejected_backends PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(rejected_backends PUBLIC cxx_std_20)
target_link_libraries(rejected_backends PUBLIC rejected_core)

if(REJECTED_ENABLE_LIBUSB)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(REJECTED_LIBUSB QUIET IMPORTED_TARGET libusb-1.0)
    endif()
    if(TARGET PkgConfig::REJECTED_LIBUSB)
        target_link_libraries(rejected_backends PRIVATE PkgConfig::REJECTED_LIBUSB)
        target_compile_definitions(rejected_backends PRIVATE REJECTED_HAVE_LIBUSB)
    else()
        find_path(REJECTED_LIBUSB_INCLUDE_DIR libusb.h PATH_SUFFIXES libusb-1.0)
        find_library(REJECTED_LIBUSB_LIBRARY NAMES usb-1.0 libusb-1.0)
        if(REJECTED_LIBUSB_INCLUDE_DIR AND REJECTED_LIBUSB_LIBRARY)
            target_include_directories(rejected_backends SYSTEM PRIVATE "${REJECTED_LIBUSB_INCLUDE_DIR}")
            target_link_libraries(rejected_backends PRIVATE "${REJECTED_LIBUSB_LIBRARY}")
            target_compile_definitions(rejected_backends PRIVATE REJECTED_HAVE_LIBUSB)
        elseif(REJECTED_REQUIRE_NATIVE_DEPS)
            message(FATAL_ERROR "libusb-1.0 is required when REJECTED_REQUIRE_NATIVE_DEPS=ON")
        endif()
    endif()
endif()

if(REJECTED_ENABLE_QT_MULTIMEDIA)
    find_package(Qt6 6.2 QUIET COMPONENTS Multimedia)
    if(TARGET Qt6::Multimedia)
        target_link_libraries(rejected_backends PRIVATE Qt6::Multimedia)
        target_compile_definitions(rejected_backends PRIVATE REJECTED_HAVE_QT_MULTIMEDIA)
    endif()
endif()

if(REJECTED_ENABLE_V4L2 AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(CheckIncludeFileCXX)
    check_include_file_cxx("linux/videodev2.h" REJECTED_V4L2_HEADERS)
    if(REJECTED_V4L2_HEADERS)
        target_compile_definitions(rejected_backends PRIVATE REJECTED_HAVE_V4L2)
        if(REJECTED_ENABLE_ALSA)
            find_package(ALSA QUIET)
            if(TARGET ALSA::ALSA)
                target_link_libraries(rejected_backends PRIVATE ALSA::ALSA)
                target_compile_definitions(rejected_backends PRIVATE REJECTED_HAVE_ALSA)
            endif()
        endif()
    endif()
endif()
