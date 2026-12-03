import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: window

    visible: true
    width: 1360
    height: 860
    minimumWidth: 1024
    minimumHeight: 700
    title: "RE:jected"
    color: Theme.background

    Rectangle {
        anchors.fill: parent
        visible: Theme.darkMode
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.withAlpha(Theme.accent, 0.045) }
            GradientStop { position: 0.25; color: Theme.withAlpha(Theme.background, 0.0) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    property int currentPage: 0
    readonly property alias appController: app

    AppController {
        id: app
    }

    Component.onCompleted: {
        Theme.darkMode = app.themeDark
        Theme.animationsEnabled = app.animationsEnabled
    }

    Connections {
        target: app
        function onThemeDarkChanged() {
            Theme.darkMode = app.themeDark
        }
        function onAnimationsEnabledChanged() {
            Theme.animationsEnabled = app.animationsEnabled
        }
        function onFullscreenChanged() {
            window.visibility = app.fullscreen ? Window.FullScreen : Window.Windowed
        }
        function onMessageRequested(message, tone) {
            toast.show(message, tone)
        }
    }

    Shortcut {
        sequence: "F11"
        onActivated: app.toggleFullscreen()
    }

    Shortcut {
        sequence: "Escape"
        enabled: app.fullscreen
        onActivated: app.setFullscreen(false)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TopBar {
            Layout.fillWidth: true
            controller: app
            visible: !app.fullscreen
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            NavRail {
                Layout.fillHeight: true
                currentIndex: window.currentPage
                visible: !app.fullscreen
                onNavigate: (index) => {
                    window.currentPage = index
                }
            }

            Item {
                id: pageHost
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                CaptureView {
                    anchors.fill: parent
                    controller: app
                    fullscreen: app.fullscreen
                    opacity: window.currentPage === 0 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 0 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                }

                RecordingsView {
                    anchors.fill: parent
                    controller: app
                    opacity: window.currentPage === 1 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 1 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    onNavigateRequested: (index) => {
                        window.currentPage = index
                    }
                }

                DevicesView {
                    anchors.fill: parent
                    controller: app
                    opacity: window.currentPage === 2 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 2 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                }

                DiagnosticsView {
                    anchors.fill: parent
                    controller: app
                    opacity: window.currentPage === 3 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 3 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                }

                SettingsView {
                    anchors.fill: parent
                    controller: app
                    opacity: window.currentPage === 4 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 4 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                }

                AboutView {
                    anchors.fill: parent
                    controller: app
                    opacity: window.currentPage === 5 ? 1 : 0
                    visible: opacity > 0
                    y: window.currentPage === 5 ? 0 : 8
                    Behavior on opacity {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                    Behavior on y {
                        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
                    }
                }
            }
        }
    }

    Rectangle {
        id: toast

        property string message: ""
        property string tone: "info"

        function show(text, toneName) {
            message = text
            tone = toneName
            opacity = 1
            toastTimer.restart()
        }

        z: 200
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 22
        width: Math.min(toastRow.implicitWidth + 36, 560)
        height: 40
        radius: Theme.radiusPill
        color: Theme.darkMode ? "#1D202A" : "#FFFFFF"
        border.width: 1
        border.color: Theme.withAlpha(Theme.toneColor(tone), 0.45)
        opacity: 0
        visible: opacity > 0
        y: opacity > 0 ? parent.height - height - 22 : parent.height - height - 10

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
        }

        RowLayout {
            id: toastRow
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 18
            spacing: 9

            Rectangle {
                Layout.preferredWidth: 6
                Layout.preferredHeight: 6
                radius: 3
                color: Theme.toneColor(toast.tone)
            }

            Text {
                Layout.fillWidth: true
                text: toast.message
                color: Theme.textPrimary
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
            }
        }

        Timer {
            id: toastTimer
            interval: 3800
            onTriggered: toast.opacity = 0
        }
    }
}
