pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null

    readonly property var summary: [
        {
            label: "USB LINK",
            value: controller ? controller.usbStatusText : "—",
            detail: controller && controller.usbThroughputText ? controller.usbThroughputText : "—",
            tone: controller && controller.deviceReady ? "success" : "muted"
        },
        {
            label: "VIDEO MODE",
            value: controller ? controller.frameRateText : "—",
            detail: controller ? controller.resolutionText : "—",
            tone: "transport"
        },
        {
            label: "DROPPED FRAMES",
            value: controller ? String(controller.droppedFrames) : "0",
            detail: "Current session",
            tone: controller && controller.droppedFrames > 0 ? "warning" : "default"
        },
        {
            label: "AT88SC",
            value: controller && controller.authCountersRead ? "READ" : "IDLE",
            detail: "EEPROM counters",
            tone: controller && controller.authCountersRead ? "success" : "muted"
        }
    ]

    function diagnosticValueTone(label, tone) {
        if (label === "USB VID:PID" && tone === "accent")
            return "default"
        return tone || "default"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        spacing: 0

        PageHeader {
            Layout.fillWidth: true
            title: "Diagnostics"
            subtitle: "Live hardware telemetry & sanitized export"

            AppButton {
                text: "Refresh"
                iconName: "refresh"
                variant: "subtle"
                compact: true
                onClicked: if (root.controller) root.controller.refreshDiagnostics()
            }

            AppButton {
                text: "Export sanitized report"
                iconName: "export"
                variant: "transport"
                compact: true
                onClicked: if (root.controller) root.controller.exportSanitizedReport()
            }
        }

        Item { Layout.preferredHeight: 16 }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Repeater {
                model: root.summary

                Rectangle {
                    id: summaryTile
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredHeight: 88
                    radius: Theme.radiusMd
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 3

                        Text {
                            text: summaryTile.modelData.label
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            font.letterSpacing: 0.9
                        }

                        RowLayout {
                            spacing: 7

                            Rectangle {
                                Layout.preferredWidth: 5
                                Layout.preferredHeight: 5
                                radius: 2.5
                                color: Theme.toneColor(summaryTile.modelData.tone)
                                visible: summaryTile.modelData.tone !== "default"
                            }

                            Text {
                                text: summaryTile.modelData.value
                                color: Theme.toneColor(summaryTile.modelData.tone)
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.fontLg
                                font.weight: Theme.weightMedium
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Text {
                            text: summaryTile.modelData.detail
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontMicro
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }

        Item { Layout.preferredHeight: 14 }

        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: diagnosticGrid.implicitHeight + 8
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            GridLayout {
                id: diagnosticGrid
                width: flick.width - 10
                columns: width > 820 ? 2 : 1
                columnSpacing: 14
                rowSpacing: 14

                Repeater {
                    model: root.controller ? root.controller.diagnostics : []

                    SectionCard {
                        id: diagnosticsCard
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        title: diagnosticsCard.modelData.title
                        iconName: diagnosticsCard.modelData.icon

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0

                            Repeater {
                                model: diagnosticsCard.modelData.rows

                                ColumnLayout {
                                    id: diagnosticRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 0

                                    // Compact fixed label column + left-aligned value avoids wide eye-travel canyons
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 32
                                        spacing: 12

                                        Text {
                                            Layout.preferredWidth: 144
                                            text: diagnosticRow.modelData.label
                                            color: Theme.textMuted
                                            font.family: Theme.fontUi
                                            font.pixelSize: Theme.fontXs
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: diagnosticRow.modelData.value
                                            color: Theme.toneColor(root.diagnosticValueTone(
                                                diagnosticRow.modelData.label,
                                                diagnosticRow.modelData.tone))
                                            font.family: Theme.fontMono
                                            font.pixelSize: Theme.fontXs
                                            font.weight: Theme.weightMedium
                                            horizontalAlignment: Text.AlignLeft
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 1
                                        color: Theme.borderSoft
                                    }
                                }
                            }
                        }
                    }
                }

                SectionCard {
                    Layout.fillWidth: true
                    Layout.columnSpan: diagnosticGrid.columns
                    Layout.alignment: Qt.AlignTop
                    title: "AT88SC counters"
                    subtitle: ""
                    iconName: "lock"

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        AppButton {
                            text: root.controller && root.controller.authCountersRead
                                  ? "Refresh AT88SC"
                                  : "Read AT88SC"
                            iconName: "lock"
                            variant: "secondary"
                            compact: true
                            onClicked: if (root.controller) root.controller.readAuthCounters()
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.controller ? root.controller.authCounterStatus : ""
                            color: Theme.textMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontXs
                            elide: Text.ElideRight
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.preferredHeight: implicitHeight
                        spacing: 8

                        Repeater {
                            model: root.controller ? root.controller.authCounters : []

                            Rectangle {
                                id: counterTile
                                required property var modelData
                                height: 28
                                width: counterRow.implicitWidth + 20
                                radius: Theme.radiusSm
                                color: Theme.surfaceSunken
                                border.width: 1
                                border.color: Theme.border

                                RowLayout {
                                    id: counterRow
                                    anchors.centerIn: parent
                                    spacing: 8

                                    Text {
                                        text: counterTile.modelData.label
                                        color: Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontMicro
                                        font.letterSpacing: 0.3
                                    }

                                    Text {
                                        text: counterTile.modelData.value
                                        color: Theme.toneColor(counterTile.modelData.tone)
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontMicro
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
