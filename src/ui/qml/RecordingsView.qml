pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null
    signal navigateRequested(int index)

    Dialog {
        id: removal
        property string listedPath
        property string fileName
        property bool demo
        anchors.centerIn: parent
        width: Math.min(400, root.width - 48)
        padding: 20
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusMd
            border.width: 1
            border.color: Theme.borderStrong
        }
        contentItem: ColumnLayout {
            spacing: 14
            Text {
                text: removal.demo ? "Remove demo clip?" : "Move recording to Trash?"
                color: Theme.textPrimary
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontLg
                font.weight: Theme.weightSemiBold
            }
            Text {
                Layout.fillWidth: true
                text: removal.fileName
                wrapMode: Text.WrapAnywhere
                color: Theme.textSecondary
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontSm
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                AppButton { text: "Cancel"; onClicked: removal.reject() }
                AppButton {
                    text: removal.demo ? "Remove" : "Move to Trash"
                    variant: "danger"
                    onClicked: removal.accept()
                }
            }
        }
        onAccepted: root.controller.trashRecording(listedPath)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        spacing: 0

        PageHeader {
            Layout.fillWidth: true
            title: "Recordings"
            subtitle: root.controller
                      ? root.controller.recordingCount + (root.controller.recordingCount === 1 ? " clip" : " clips")
                      : "Local recordings"

            AppButton {
                text: "Refresh"
                iconName: "refresh"
                variant: "subtle"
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
                    text: "OUTPUT FOLDER"
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.fontMicro
                    font.letterSpacing: 1.0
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
                    text: "Change folder…"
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
                        spacing: 12

                        Item { Layout.preferredWidth: 34 }

                        Text {
                            Layout.fillWidth: true
                            text: "CLIP"
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            font.letterSpacing: 1.0
                        }

                        Text {
                            Layout.preferredWidth: 80
                            horizontalAlignment: Text.AlignRight
                            text: "DURATION"
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            font.letterSpacing: 1.0
                        }

                        Text {
                            Layout.preferredWidth: 88
                            horizontalAlignment: Text.AlignRight
                            text: "SIZE"
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            font.letterSpacing: 1.0
                        }

                        Item { Layout.preferredWidth: 102 }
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
                        height: 62
                        color: rowMouse.containsMouse ? Theme.hoverOverlay : "transparent"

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
                            spacing: 12

                            // Play button on the far left with distinct outline & subtle contrast surface
                            IconButton {
                                iconName: "play"
                                variant: "secondary"
                                tooltip: "Play"
                                size: 34
                                onClicked: if (root.controller) root.controller.playRecording(row.index)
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
                                    text: row.recording.modifiedText
                                    color: Theme.textMuted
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
                                Layout.preferredWidth: 102
                                spacing: 4

                                IconButton {
                                    iconName: "remux"
                                    tooltip: "Remux MKV → MP4"
                                    size: 30
                                    enabled: row.recording.remuxAvailable
                                    onClicked: if (root.controller) root.controller.remuxRecording(row.index)
                                }

                                IconButton {
                                    iconName: "folder"
                                    tooltip: "Show in folder"
                                    size: 30
                                    onClicked: if (root.controller) root.controller.revealRecording(row.index)
                                }

                                IconButton {
                                    iconName: "trash"
                                    tooltip: row.recording.demo ? "Remove demo clip" : "Move to Trash"
                                    size: 30
                                    onClicked: {
                                        removal.listedPath = row.recording.path
                                        removal.fileName = row.recording.name
                                        removal.demo = Boolean(row.recording.demo)
                                        removal.open()
                                    }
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

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !root.controller || root.controller.recordingCount === 0

                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        width: Math.min(parent.width - 48, 360)

                        Image {
                            anchors.horizontalCenter: parent.horizontalCenter
                            source: Theme.icon("recordings")
                            sourceSize.width: 34
                            sourceSize.height: 34
                            opacity: 0.45
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "No recordings yet"
                            color: Theme.textPrimary
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontMd
                            font.weight: Theme.weightMedium
                        }

                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: "Start recording from Capture studio to populate your library."
                            color: Theme.textMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontSm
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
    }
}
