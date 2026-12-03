find_package(Threads REQUIRED)

qt_add_executable(rejected WIN32 MACOSX_BUNDLE
    main.cpp
    CaptureSessionHost.hpp
    CaptureSessionHost.cpp
)

target_link_libraries(rejected PRIVATE
    rejected_ui
    rejected_core
    rejected_backends
    rejected_recording
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Multimedia
    Threads::Threads
)

if(TARGET rejected_virtualcam)
    target_link_libraries(rejected PRIVATE rejected_virtualcam)
    target_compile_definitions(rejected PRIVATE REJECTED_HAS_VIRTUALCAM)
endif()

if(TARGET rejected_uiplugin)
    get_target_property(rejected_ui_plugin_type rejected_uiplugin TYPE)
    if(rejected_ui_plugin_type STREQUAL "STATIC_LIBRARY")
        target_link_libraries(rejected PRIVATE rejected_uiplugin)
        target_compile_definitions(rejected PRIVATE REJECTED_STATIC_UI_PLUGIN)
    endif()
endif()

target_compile_definitions(rejected PRIVATE REJECTED_VERSION="${PROJECT_VERSION}")

set(rejected_icons_dir "${PROJECT_SOURCE_DIR}/assets/icons")
if(APPLE)
    set(rejected_bundle_icon "${rejected_icons_dir}/rejected-icon.icns")
    set_source_files_properties("${rejected_bundle_icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(rejected PRIVATE "${rejected_bundle_icon}")
    set_target_properties(rejected PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
        MACOSX_BUNDLE_ICON_FILE "rejected-icon.icns"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
elseif(WIN32)
    enable_language(RC)
    set(rejected_windows_icon "${rejected_icons_dir}/rejected-icon.ico")
    configure_file(rejected.rc.in rejected.rc @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/rejected.rc" PROPERTIES
        OBJECT_DEPENDS "${rejected_windows_icon}")
    target_sources(rejected PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/rejected.rc")
    target_link_libraries(rejected PRIVATE shell32)

    set(rejected_winusb_inf "${PROJECT_SOURCE_DIR}/packaging/windows/rejected-winusb.inf")
    add_custom_command(TARGET rejected POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:rejected>/drivers"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${rejected_winusb_inf}" "$<TARGET_FILE_DIR:rejected>/drivers/rejected-winusb.inf"
        COMMENT "Copying Windows WinUSB driver INF"
    )
    install(FILES "${rejected_winusb_inf}" DESTINATION "${CMAKE_INSTALL_BINDIR}/drivers")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/rejected.desktop"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/applications")
    install(FILES "${rejected_icons_dir}/rejected-icon.svg"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps")
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/linux/60-rejected-avermedia.rules"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/rejected/udev")
endif()

install(TARGETS rejected RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
