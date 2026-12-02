pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null
    signal navigateRequested(int index)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 0

        PageHeader {
            Layout.fillWidth: true
            title: "Recordings"
            subtitle: root.controller
                      ? root.controller.recordingCount + " local file(s) · "
                        + root.controller.outputFolder
                      : "Local recordings"

            AppButton {
                text: "Refresh"
                iconName: "refresh"
                variant: "ghost"
                compact: true
                onClicked: if (root.controller) root.controller.refreshRecordings()
            }

            AppButton {
                text: "Open folder"
                iconName: "folder"
                compact: true
                onClicked: if (root.controller) root.controller.openRecordingsFolder()
            }
        }

        Item { Layout.preferredHeight: 16 }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            radius: Theme.radiusSm
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 8
                spacing: 10

                Image {
                    source: Theme.icon("folder")
                    sourceSize.width: 16
                    sourceSize.height: 16
                    opacity: 0.8
                }

                Text {
                    text: "RECORDINGS DIRECTORY"
                    color: Theme.textFaint
                    font.family: Theme.fontMono
                    font.pixelSize: 9
                    font.letterSpacing: 1.1
                }

                Text {
                    Layout.fillWidth: true
                    text: root.controller ? root.controller.outputFolder : "—"
                    color: Theme.textSecondary
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontXs
                    elide: Text.ElideMiddle
                }

                AppButton {
                    text: "Change…"
                    variant: "ghost"
                    compact: true
                    onClicked: root.navigateRequested(4)
                }
            }
        }

        Item { Layout.preferredHeight: 14 }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusMd
            color: Theme.surface
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    color: "transparent"

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 10

                        Item { Layout.preferredWidth: 46 }

                        Text {
                            Layout.fillWidth: true
                            text: "FILE"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Text {
                            Layout.preferredWidth: 80
                            horizontalAlignment: Text.AlignRight
                            text: "DURATION"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Text {
                            Layout.preferredWidth: 88
                            horizontalAlignment: Text.AlignRight
                            text: "SIZE"
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.1
                        }

                        Item { Layout.preferredWidth: 108 }
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: 1
                        color: Theme.borderSoft
                    }
                }

                ListView {
                    id: recordingList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: root.controller ? root.controller.recordings : []
                    visible: count > 0
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: Rectangle {
                        id: row
                        required property int index
                        required property var modelData
                        width: recordingList.width
                        height: 58
                        color: rowMouse.containsMouse ? Theme.surfaceElevated : "transparent"

                        readonly property var recording: modelData

                        Behavior on color {
                            ColorAnimation { duration: Theme.durationFast }
                        }

                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: Theme.borderSoft
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 12
                            spacing: 10

                            Rectangle {
                                Layout.preferredWidth: 34
                                Layout.preferredHeight: 24
                                radius: 4
                                color: Theme.surfaceElevated
                                border.width: 1
                                border.color: Theme.border

                                Text {
                                    anchors.centerIn: parent
                                    text: row.recording.container
                                    color: row.recording.container === "MKV"
                                           ? Theme.textSecondary : Theme.textMuted
                                    font.family: Theme.fontMono
                                    font.pixelSize: 9
                                    font.weight: Theme.weightMedium
                                    font.letterSpacing: 0.4
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: row.recording.name
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                    elide: Text.ElideMiddle
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: row.recording.modifiedText + " · " + row.recording.container
                                    color: Theme.textFaint
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fontMicro
                                    elide: Text.ElideRight
                                }
                            }

                            Text {
                                Layout.preferredWidth: 80
                                horizontalAlignment: Text.AlignRight
                                text: row.recording.durationText
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontXs
                            }

                            Text {
                                Layout.preferredWidth: 88
                                horizontalAlignment: Text.AlignRight
                                text: row.recording.sizeText
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontXs
                            }

                            RowLayout {
                                Layout.preferredWidth: 108
                                spacing: 2

                                IconButton {
                                    iconName: "play"
                                    tooltip: "Play"
                                    size: 30
                                    onClicked: if (root.controller) root.controller.playRecording(row.index)
                                }

                                IconButton {
                                    iconName: "remux"
                                    tooltip: "Remux MKV → MP4"
                                    size: 30
                                    visible: row.recording.remuxAvailable
                                    onClicked: if (root.controller) root.controller.remuxRecording(row.index)
                                }

                                IconButton {
                                    iconName: "folder"
                                    tooltip: "Show in folder"
                                    size: 30
                                    onClicked: if (root.controller) root.controller.revealRecording(row.index)
                                }
                            }
                        }

                        MouseArea {
                            id: rowMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                    }
                }

            }

            Column {
                visible: recordingList.count === 0
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 460)
                spacing: 10

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 62
                    height: 62
                    radius: 31
                    color: Theme.surfaceElevated

                    Image {
                        anchors.centerIn: parent
                        source: Theme.icon("recordings")
                        sourceSize.width: 26
                        sourceSize.height: 26
                        opacity: 0.7
                    }
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "No recordings yet"
                    color: Theme.textPrimary
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontLg
                    font.weight: Theme.weightSemiBold
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(parent.width, 420)
                    horizontalAlignment: Text.AlignHCenter
                    text: "Start a recording from the Capture workspace. Files are written to the directory above as crash-resistant Matroska by default."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontSm
                    wrapMode: Text.WordWrap
                    lineHeight: 1.35
                }

                Item { width: 1; height: 4 }

                AppButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Go to Capture"
                    iconName: "capture"
                    variant: "accent"
                    compact: true
                    onClicked: root.navigateRequested(0)
                }
            }
        }
    }
}
