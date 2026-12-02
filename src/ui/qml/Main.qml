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
    title: "RE:jected — Capture"
    color: Theme.background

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

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: window.currentPage

                CaptureView {
                    controller: app
                    fullscreen: app.fullscreen
                }

                RecordingsView {
                    controller: app
                    onNavigateRequested: (index) => {
                        window.currentPage = index
                    }
                }

                DevicesView {
                    controller: app
                }

                DiagnosticsView {
                    controller: app
                }

                SettingsView {
                    controller: app
                }

                AboutView {
                    controller: app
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
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: Theme.topBarHeight + 14
        anchors.rightMargin: 18
        width: Math.min(toastRow.implicitWidth + 30, 460)
        height: 44
        radius: Theme.radiusMd
        color: Theme.darkMode ? "#23252C" : "#FFFFFF"
        border.width: 1
        border.color: Theme.withAlpha(Theme.toneColor(tone), 0.35)
        opacity: 0
        visible: opacity > 0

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
