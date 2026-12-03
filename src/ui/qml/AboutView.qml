pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    property var controller: null

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: Theme.spaceXl
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 16
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
        }

        Column {
            id: contentColumn
            width: Math.min(flick.width - 14, 900)
            x: (flick.width - width) / 2
            y: 4
            spacing: 18

            Rectangle {
                width: parent.width
                height: 122
                radius: Theme.radiusMd
                color: "#100f0f"

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 16

                    Image {
                        source: Theme.icon("rejected-icon")
                        Layout.preferredWidth: 86
                        Layout.preferredHeight: 86
                        sourceSize: Qt.size(172, 172)
                        mipmap: true
                    }

                    Image {
                        source: Theme.icon("rejected-logo")
                        Layout.preferredWidth: 174
                        Layout.preferredHeight: 54
                        sourceSize: Qt.size(348, 108)
                        fillMode: Image.PreserveAspectFit
                        mipmap: true
                    }

                    Item { Layout.fillWidth: true }

                    Column {
                        spacing: 2

                        Text {
                            text: "v1.0 — Not Our Product!!"
                            color: "#e9e9eb"
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fontMd
                            font.weight: Theme.weightSemiBold
                        }

                        Text {
                            text: root.controller ? root.controller.releaseChannel + "  /  v" + root.controller.version : ""
                            color: "#a3a3ae"
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.fontXs
                        }
                    }
                }

                Rectangle {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.margins: 8
                    height: 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: Theme.coral }
                        GradientStop { position: 1; color: Theme.indigo }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: 10

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(parent.width, 760)
                    horizontalAlignment: Text.AlignHCenter
                    topPadding: 8
                    text: "Abandoned by the vendor. Gated by a self-destructing DRM chip. Resurrected because fuck that."
                    color: Theme.textPrimary
                    font.family: Theme.fontUi
                    font.pixelSize: 25
                    font.weight: Theme.weightSemiBold
                    wrapMode: Text.WordWrap
                    lineHeight: 1.2
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(parent.width, 720)
                    horizontalAlignment: Text.AlignHCenter
                    text: "Your hardware. Your fucking rules. Stop shipping hardware with a ticking time bomb inside."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontMd
                    font.italic: true
                    wrapMode: Text.WordWrap
                }
            }

            // ── Dedication ─────────────────────────────────────────────────
            Rectangle {
                width: parent.width
                height: dedicationColumn.implicitHeight + 32
                radius: Theme.radiusMd
                color: Theme.surface
                border.width: 1
                border.color: Theme.border

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 3
                    radius: 1.5
                    color: Theme.accent
                }

                Column {
                    id: dedicationColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 5

                    Text {
                        text: "DEDICATION"
                        color: Theme.textMuted
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.fontMicro
                        font.letterSpacing: 1.3
                    }

                    Text {
                        width: parent.width
                        text: "For every CV710 board whose AT88SC crypto chip got hammered 4 times and bricked itself while AVerMedia told owners to eat shit and buy a new card."
                        color: Theme.textPrimary
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fontMd
                        font.italic: true
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // ── Manifesto (equal-height inner cards) ───────────────────────
            SectionCard {
                width: parent.width
                title: "Fuck AT88SC"
                subtitle: "Zero telemetry. Zero DRM. Zero sympathy."
                iconName: "shield"

                RowLayout {
                    id: manifestoRow
                    Layout.fillWidth: true
                    spacing: 10

                    readonly property real uniformCardHeight: {
                        let maxH = 104
                        for (let i = 0; i < manifestoRow.children.length; ++i) {
                            const child = manifestoRow.children[i]
                            if (child && child.implicitHeight !== undefined)
                                maxH = Math.max(maxH, child.implicitHeight)
                        }
                        return maxH
                    }

                    Repeater {
                        model: [
                            {
                                icon: "check",
                                title: "Zero tracking",
                                detail: "No analytics, no crash pings, no phones home."
                            },
                            {
                                icon: "lock",
                                title: "AT88SC gutted",
                                detail: "Zero auth attempts wasted. Never triggers the suicide fuse."
                            },
                            {
                                icon: "check",
                                title: "No vendor bloat",
                                detail: "No RECentral crapware, no accounts, no driver rot."
                            }
                        ]

                        Rectangle {
                            id: principle
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: manifestoRow.uniformCardHeight
                            implicitHeight: privacyColumn.implicitHeight + 28
                            radius: Theme.radiusSm
                            color: Theme.surfaceSunken
                            border.width: 1
                            border.color: Theme.borderSoft

                            Column {
                                id: privacyColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 14
                                spacing: 6

                                Image {
                                    source: Theme.icon(principle.modelData.icon)
                                    sourceSize.width: 16
                                    sourceSize.height: 16
                                    opacity: 0.85
                                }

                                Text {
                                    width: parent.width
                                    text: principle.modelData.title
                                    color: Theme.textPrimary
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontBase
                                    font.weight: Theme.weightMedium
                                }

                                Text {
                                    width: parent.width
                                    text: principle.modelData.detail
                                    color: Theme.textMuted
                                    font.family: Theme.fontUi
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                    lineHeight: 1.25
                                }
                            }
                        }
                    }
                }
            }

            // ── Attributions ───────────────────────────────────────────────
            SectionCard {
                width: parent.width
                title: "Open-source attributions"
                subtitle: "Community capture backends are MIT-licensed. Qt 6, FFmpeg and libusb retain their upstream LGPL licenses."
                iconName: "about"

                Flow {
                    Layout.fillWidth: true
                    Layout.preferredHeight: implicitHeight
                    spacing: 8

                    Repeater {
                        model: [
                            { name: "cv710userspace", license: "MIT" },
                            { name: "lgx2userspace", license: "MIT" },
                            { name: "avmcv710", license: "GPL-2.0" },
                            { name: "Qt 6", license: "LGPL-3.0" },
                            { name: "FFmpeg", license: "LGPL / GPL" },
                            { name: "libusb", license: "LGPL-2.1" }
                        ]

                        Rectangle {
                            id: credit
                            required property var modelData
                            height: 34
                            width: attributionRow.implicitWidth + 20
                            radius: Theme.radiusSm
                            color: Theme.surfaceElevated
                            border.width: 1
                            border.color: Theme.border

                            RowLayout {
                                id: attributionRow
                                anchors.centerIn: parent
                                spacing: 8

                                Text {
                                    text: credit.modelData.name
                                    color: Theme.textSecondary
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.fontXs
                                }

                                Rectangle {
                                    Layout.preferredWidth: licenseText.implicitWidth + 10
                                    Layout.preferredHeight: 18
                                    radius: 4
                                    color: credit.modelData.license === "MIT"
                                           ? Theme.infoSoft : Theme.surfaceSunken

                                    Text {
                                        id: licenseText
                                        anchors.centerIn: parent
                                        text: credit.modelData.license
                                        color: credit.modelData.license === "MIT"
                                               ? Theme.info : Theme.textMuted
                                        font.family: Theme.fontMono
                                        font.pixelSize: Theme.fontMicro
                                        font.letterSpacing: 0.2
                                    }
                                }
                            }
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: "Built by people who refused to throw away working silicon just because AVerMedia couldn't be bothered to maintain a driver."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontXs
                    wrapMode: Text.WordWrap
                    lineHeight: 1.4
                }
            }

            // ── Footer ─────────────────────────────────────────────────────
            Column {
                width: parent.width
                spacing: 12

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 10

                    AppButton {
                        text: "Copy version info"
                        iconName: "export"
                        variant: "secondary"
                        compact: true
                        onClicked: {
                            if (root.controller) {
                                root.controller.copyToClipboard(
                                    "RE:jected v" + root.controller.version
                                    + " · " + root.controller.releaseChannel
                                    + " · Qt 6 / MIT backends")
                            }
                        }
                    }

                    AppButton {
                        text: "MIT license"
                        iconName: "external"
                        variant: "ghost"
                        compact: true
                        onClicked: if (root.controller) {
                            root.controller.openUrl("https://opensource.org/license/mit")
                        }
                    }
                }

                Text {
                    width: Math.min(parent.width, 780)
                    anchors.horizontalCenter: parent.horizontalCenter
                    horizontalAlignment: Text.AlignHCenter
                    text: "RE:jected is an independent community project. Not affiliated with or endorsed by AVerMedia Technologies or Elgato. All trademarks belong to their respective owners. Built for hardware the manufacturers left behind."
                    color: Theme.textMuted
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fontMicro
                    wrapMode: Text.WordWrap
                    lineHeight: 1.45
                }

                Item { width: 1; height: 8 }
            }
        }
    }
}
