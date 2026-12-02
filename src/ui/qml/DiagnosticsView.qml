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
            tone: "default"
        },
        {
            label: "DROPPED",
            value: controller ? String(controller.droppedFrames) : "0",
            detail: "frames total",
            tone: controller && controller.droppedFrames > 0 ? "warning" : "default"
        },
        {
            label: "AUTH COUNTERS",
            value: controller && controller.authCountersRead ? "READ-ONLY" : "NOT READ",
            detail: "informational only",
            tone: controller && controller.authCountersRead ? "success" : "muted"
        }
    ]

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 0

        PageHeader {
            Layout.fillWidth: true
            title: "Diagnostics"
            subtitle: "Live transport telemetry · sanitized export · read-only authentication counters"

            AppButton {
                text: "Refresh"
                iconName: "refresh"
                variant: "ghost"
                compact: true
                onClicked: if (root.controller) root.controller.refreshDiagnostics()
            }

            AppButton {
                text: "Export Sanitized Report"
                iconName: "export"
                variant: "accent"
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
                    Layout.preferredHeight: 76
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
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                            font.letterSpacing: 1.0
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
                                font.pixelSize: Theme.fontMd
                                font.weight: Theme.weightMedium
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Text {
                            text: summaryTile.modelData.detail
                            color: Theme.textFaint
                            font.family: Theme.fontMono
                            font.pixelSize: 9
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
                columns: width > 880 ? 2 : 1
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

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 30
                                        spacing: 10

                                        Text {
                                            Layout.fillWidth: true
                                            text: diagnosticRow.modelData.label
                                            color: Theme.textMuted
                                            font.family: Theme.fontUi
                                            font.pixelSize: Theme.fontXs
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            text: diagnosticRow.modelData.value
                                            color: Theme.toneColor(diagnosticRow.modelData.tone)
                                            font.family: Theme.fontMono
                                            font.pixelSize: Theme.fontXs
                                            horizontalAlignment: Text.AlignRight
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
                    title: "Authentication counters"
                    subtitle: "AT88SC config zone · informational only · never blocks capture"
                    iconName: "lock"
                    borderColor: Theme.withAlpha(Theme.warning, 0.30)

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: noteRow.implicitHeight + 24
                        radius: Theme.radiusSm
                        color: Theme.warningSoft
                        border.width: 1
                        border.color: Theme.withAlpha(Theme.warning, 0.20)

                        RowLayout {
                            id: noteRow
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 10

                            Image {
                                source: Theme.icon("shield")
                                sourceSize.width: 18
                                sourceSize.height: 18
                                Layout.alignment: Qt.AlignTop
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "Read-only by contract. Querying never opens a write path and never consumes an authentication attempt. Capture continues regardless of the result, and RE:jected never replays recorded authentication transactions."
                                color: Theme.textSecondary
                                font.family: Theme.fontUi
                                font.pixelSize: Theme.fontXs
                                wrapMode: Text.WordWrap
                                lineHeight: 1.35
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        AppButton {
                            text: root.controller && root.controller.authCountersRead
                                  ? "Refresh Counters (Read-Only)"
                                  : "Read Counters (Read-Only)"
                            iconName: "lock"
                            compact: true
                            onClicked: if (root.controller) root.controller.readAuthCounters()
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.controller ? root.controller.authCounterStatus : ""
                            color: Theme.textMuted
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontXs
                            wrapMode: Text.WordWrap
                            lineHeight: 1.3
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
                                color: Theme.surfaceElevated
                                border.width: 1
                                border.color: Theme.borderSoft

                                RowLayout {
                                    id: counterRow
                                    anchors.centerIn: parent
                                    spacing: 8

                                    Text {
                                        text: counterTile.modelData.label
                                        color: Theme.textFaint
                                        font.family: Theme.fontMono
                                        font.pixelSize: 9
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
