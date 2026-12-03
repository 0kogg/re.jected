pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ComboBox {
    id: control

    property string leadingIcon: ""

    implicitHeight: Theme.controlHeight
    leftPadding: 14
    rightPadding: 36
    font.family: Theme.fontUi
    font.pixelSize: Theme.fontBase

    background: Rectangle {
        radius: Theme.radiusSm
        color: control.hovered || control.popup.visible ? Theme.surfaceElevated : Theme.surface
        border.width: 1
        border.color: control.activeFocus ? Theme.transport : Theme.border
        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    contentItem: RowLayout {
        spacing: 10

        Image {
            visible: control.leadingIcon.length > 0
            source: control.leadingIcon.length > 0 ? Theme.icon(control.leadingIcon) : ""
            sourceSize.width: 16
            sourceSize.height: 16
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
            opacity: 0.8
        }

        Text {
            Layout.fillWidth: true
            text: control.displayText
            color: Theme.textPrimary
            font.family: Theme.fontUi
            font.pixelSize: Theme.fontBase
            font.weight: Theme.weightMedium
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
    }

    indicator: Item {
        x: control.width - width - 16
        y: (control.height - height) / 2
        width: 10
        height: 6

        Canvas {
            anchors.fill: parent
            property bool dark: Theme.darkMode
            onDarkChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.strokeStyle = Theme.textMuted
                ctx.lineWidth = 1.5
                ctx.lineCap = "round"
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(1, 1)
                ctx.lineTo(width / 2, height - 1)
                ctx.lineTo(width - 1, 1)
                ctx.stroke()
            }
        }
    }

    popup: Popup {
        id: popup
        y: control.height + 5
        width: control.width
        padding: 6
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: Theme.darkMode ? Theme.surfaceElevated : Theme.surface
            radius: Theme.radiusMd
            border.width: 1
            border.color: Theme.border
        }

        contentItem: ListView {
            implicitHeight: Math.min(contentHeight, 286)
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            clip: true
        }
    }

    delegate: ItemDelegate {
        id: choice
        required property int index
        required property var modelData
        width: ListView.view.width
        height: 36
        highlighted: control.highlightedIndex === choice.index

        readonly property var deviceData: typeof modelData === "object" ? modelData : null

        contentItem: RowLayout {
            spacing: 10

            Rectangle {
                visible: choice.deviceData !== null
                         && choice.deviceData.present !== undefined
                Layout.preferredWidth: 6
                Layout.preferredHeight: 6
                radius: 3
                color: (choice.deviceData && choice.deviceData.present)
                       ? Theme.success : Theme.textFaint
                Layout.alignment: Qt.AlignVCenter
            }

            Text {
                Layout.fillWidth: true
                text: control.textAt(choice.index)
                color: Theme.textPrimary
                font.family: Theme.fontUi
                font.pixelSize: Theme.fontBase
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }

            Text {
                visible: choice.deviceData !== null
                         && choice.deviceData.status !== undefined
                text: choice.deviceData && choice.deviceData.status !== undefined
                      ? choice.deviceData.status : ""
                color: Theme.textFaint
                font.family: Theme.fontMono
                font.pixelSize: Theme.fontMicro
                verticalAlignment: Text.AlignVCenter
            }
        }

        background: Rectangle {
            radius: Theme.radiusSm
            color: choice.highlighted ? Theme.transportSoft : "transparent"
        }
    }
}
