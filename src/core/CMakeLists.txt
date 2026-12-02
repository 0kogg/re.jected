find_package(Threads REQUIRED)

add_library(rejected_core STATIC
    CaptureEngine.cpp
    DeviceRegistry.cpp
)
target_include_directories(rejected_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(rejected_core PUBLIC cxx_std_20)
target_link_libraries(rejected_core PUBLIC Threads::Threads)
