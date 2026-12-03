add_library(rejected_virtualcam STATIC
    SharedVideoBuffer.hpp
    SharedVideoBuffer.cpp
)
target_include_directories(rejected_virtualcam PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(rejected_virtualcam PUBLIC cxx_std_20)
target_link_libraries(rejected_virtualcam PUBLIC rejected_core)

if(WIN32)
    add_library(rejected_vcam SHARED
        win32/DirectShowFilter.cpp
        win32/rejected_vcam.def
    )
    set_target_properties(rejected_vcam PROPERTIES PREFIX "")
    target_compile_features(rejected_vcam PRIVATE cxx_std_20)
    target_link_libraries(rejected_vcam PRIVATE
        rejected_virtualcam
        strmiids
        ole32
        oleaut32
        uuid
        advapi32
    )

    include(GNUInstallDirs)
    install(TARGETS rejected_vcam
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()
