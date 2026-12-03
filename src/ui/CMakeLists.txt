# RE:jected — Qt 6 / QML user interface
#
# Defines the `rejected_ui` library (URI: REjected.UI) and bundles the branding
# assets under the same resource root so QML can address them as
# qrc:/icons/... and qrc:/fonts/....
#
# AppController intentionally depends only on an opaque
# rejected::core::CaptureEngine pointer; this target does NOT link rejected_core.
#
# Embed the QML module in the desktop app so its resources travel with the executable.
qt_add_library(rejected_ui STATIC)
set_target_properties(rejected_ui PROPERTIES AUTOMOC ON)

set(REJECTED_UI_QML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/qml")

set(REJECTED_UI_QML_FILES
    "${REJECTED_UI_QML_DIR}/Main.qml"
    "${REJECTED_UI_QML_DIR}/Theme.qml"
    "${REJECTED_UI_QML_DIR}/TopBar.qml"
    "${REJECTED_UI_QML_DIR}/NavRail.qml"
    "${REJECTED_UI_QML_DIR}/NavButton.qml"
    "${REJECTED_UI_QML_DIR}/CaptureView.qml"
    "${REJECTED_UI_QML_DIR}/DeviceTilePicker.qml"
    "${REJECTED_UI_QML_DIR}/DeviceSwitcher.qml"
    "${REJECTED_UI_QML_DIR}/StreamTargetPopup.qml"
    "${REJECTED_UI_QML_DIR}/RecordingsView.qml"
    "${REJECTED_UI_QML_DIR}/DevicesView.qml"
    "${REJECTED_UI_QML_DIR}/DiagnosticsView.qml"
    "${REJECTED_UI_QML_DIR}/SettingsView.qml"
    "${REJECTED_UI_QML_DIR}/AboutView.qml"
    "${REJECTED_UI_QML_DIR}/VuMeter.qml"
    "${REJECTED_UI_QML_DIR}/AppButton.qml"
    "${REJECTED_UI_QML_DIR}/AppComboBox.qml"
    "${REJECTED_UI_QML_DIR}/AppSlider.qml"
    "${REJECTED_UI_QML_DIR}/IconButton.qml"
    "${REJECTED_UI_QML_DIR}/PageHeader.qml"
    "${REJECTED_UI_QML_DIR}/SectionCard.qml"
    "${REJECTED_UI_QML_DIR}/StatusBadge.qml"
    "${REJECTED_UI_QML_DIR}/ToggleSwitch.qml"
)

# Flatten the QML resource tree: on disk the files live in src/ui/qml/ as the
# architecture requires, but the QML module root must contain them directly so
# that the generated qmldir (and the Theme singleton) sit next to Main.qml.
foreach(qml_file IN LISTS REJECTED_UI_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

set_source_files_properties(
    "${REJECTED_UI_QML_DIR}/Theme.qml"
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(rejected_ui
    URI REjected.UI
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/REjected/UI"
    QML_FILES ${REJECTED_UI_QML_FILES}
    SOURCES
        AppController.hpp
        AppController.cpp
)

target_include_directories(rejected_ui PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)

target_link_libraries(rejected_ui PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Multimedia
    Qt6::Svg
)

target_compile_definitions(rejected_ui PRIVATE REJECTED_VERSION="${PROJECT_VERSION}")

if(REJECTED_CHANNEL)
    target_compile_definitions(rejected_ui PRIVATE REJECTED_CHANNEL="${REJECTED_CHANNEL}")
endif()

# ── Branding, icons & bundled typography ─────────────────────────────────────
set(REJECTED_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../assets")

set(REJECTED_UI_ICONS
    rejected-logo.svg
    rejected-icon.svg
    rejected-icon-dark.svg
    rejected-icon-light.svg
    capture.svg
    record.svg
    stop.svg
    broadcast.svg
    trash.svg
    recordings.svg
    devices.svg
    diagnostics.svg
    settings.svg
    about.svg
    camera.svg
    volume.svg
    volume-off.svg
    fullscreen.svg
    folder.svg
    play.svg
    refresh.svg
    export.svg
    remux.svg
    shield.svg
    lock.svg
    check.svg
    warning.svg
    research.svg
    external.svg
    product-cv710.png
    product-gc550.png
    product-gc551.png
    product-elgato-box.png
    product-camlink.png
    product-uvc.svg
)

set(REJECTED_UI_ICON_FILES "")
foreach(icon IN LISTS REJECTED_UI_ICONS)
    list(APPEND REJECTED_UI_ICON_FILES "${REJECTED_ASSETS_DIR}/icons/${icon}")
endforeach()

qt_add_resources(rejected_ui "rejected_ui_branding"
    PREFIX "/"
    BASE "${REJECTED_ASSETS_DIR}"
    FILES
        ${REJECTED_UI_ICON_FILES}
        "${REJECTED_ASSETS_DIR}/fonts/Inter-Regular.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/Inter-Medium.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/Inter-SemiBold.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/Inter-Bold.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/JetBrainsMono-Regular.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/JetBrainsMono-Medium.ttf"
        "${REJECTED_ASSETS_DIR}/fonts/Inter-OFL.txt"
        "${REJECTED_ASSETS_DIR}/fonts/JetBrainsMono-OFL.txt"
)
