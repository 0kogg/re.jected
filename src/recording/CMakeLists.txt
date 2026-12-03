add_library(rejected_recording STATIC Recorder.cpp)
target_include_directories(rejected_recording PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(rejected_recording PUBLIC cxx_std_20)
target_link_libraries(rejected_recording PUBLIC rejected_core)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG QUIET IMPORTED_TARGET
        libavformat>=59
        libavcodec>=59
        libavutil>=57.28
        libswscale>=6
        libswresample>=4.7
    )
endif()

if(TARGET PkgConfig::FFMPEG)
    set(rejected_ffmpeg_libraries PkgConfig::FFMPEG)
else()
    # A library distribution can provide headers and import libraries without .pc files.
    find_path(REJECTED_FFMPEG_INCLUDE_DIR libavformat/avformat.h PATH_SUFFIXES ffmpeg)
    set(rejected_ffmpeg_libraries)
    if(REJECTED_FFMPEG_INCLUDE_DIR)
        foreach(component IN ITEMS avformat avcodec swscale swresample avutil)
            find_library(REJECTED_FFMPEG_${component}_LIBRARY NAMES ${component} lib${component})
            if(NOT REJECTED_FFMPEG_${component}_LIBRARY)
                set(rejected_ffmpeg_libraries)
                break()
            endif()
            list(APPEND rejected_ffmpeg_libraries "${REJECTED_FFMPEG_${component}_LIBRARY}")
        endforeach()
    endif()
    if(rejected_ffmpeg_libraries)
        include(CheckCXXSourceCompiles)
        include(CMakePushCheckState)
        cmake_push_check_state(RESET)
        set(CMAKE_REQUIRED_INCLUDES "${REJECTED_FFMPEG_INCLUDE_DIR}")
        check_cxx_source_compiles([=[
            #include <libavformat/version.h>
            #include <libavcodec/version.h>
            #include <libavutil/version.h>
            #include <libswscale/version.h>
            #include <libswresample/version.h>
            static_assert(LIBAVFORMAT_VERSION_MAJOR >= 59);
            static_assert(LIBAVCODEC_VERSION_MAJOR >= 59);
            static_assert(LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 0));
            static_assert(LIBSWSCALE_VERSION_MAJOR >= 6);
            static_assert(LIBSWRESAMPLE_VERSION_INT >= AV_VERSION_INT(4, 7, 0));
            int main() {}
        ]=] REJECTED_FFMPEG_HEADERS_SUPPORTED)
        cmake_pop_check_state()
        if(REJECTED_FFMPEG_HEADERS_SUPPORTED)
            target_include_directories(rejected_recording SYSTEM PRIVATE "${REJECTED_FFMPEG_INCLUDE_DIR}")
        else()
            set(rejected_ffmpeg_libraries)
        endif()
    endif()
endif()

if(rejected_ffmpeg_libraries)
    target_compile_definitions(rejected_recording PRIVATE REJECTED_HAVE_FFMPEG)
    target_link_libraries(rejected_recording PRIVATE ${rejected_ffmpeg_libraries})
elseif(REJECTED_REQUIRE_NATIVE_DEPS)
    message(FATAL_ERROR "FFmpeg development libraries are required when REJECTED_REQUIRE_NATIVE_DEPS=ON")
else()
    message(STATUS "FFmpeg development libraries unavailable. RE:jected recording will use its stub.")
endif()
