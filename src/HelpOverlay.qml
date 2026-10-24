import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every shortcut, shown with ?.
Rectangle {
    id: overlay
    signal dismissed()

    anchors.fill: parent
    color: Qt.alpha(theme.sunken, 0.86)

    TapHandler { onTapped: overlay.dismissed() }

    readonly property var shortcuts: [
        ["enter / space", qsTr("Connect, or show an open session")],
        ["↑ ↓ / k j", qsTr("Move between servers")],
        ["n", qsTr("New server")],
        ["e", qsTr("Edit server")],
        ["d", qsTr("Delete server")],
        ["x", qsTr("Disconnect session")],
        ["esc", qsTr("Dismiss message")],
        ["?", qsTr("Show or hide shortcuts")],
        ["q", qsTr("Quit")]
    ]

    Rectangle {
        anchors.centerIn: parent
        width: grid.implicitWidth + 56
        height: grid.implicitHeight + heading.implicitHeight + 64
        radius: theme.radius
        color: theme.surface
        border.color: theme.border
        border.width: 1

        PlainLabel {
            id: heading
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 28
            text: qsTr("Shortcuts")
            color: theme.strong
            font.pixelSize: 16
            font.bold: true
        }

        GridLayout {
            id: grid
            anchors.top: heading.bottom
            anchors.left: parent.left
            anchors.topMargin: 18
            anchors.leftMargin: 28
            columns: 2
            columnSpacing: 22
            rowSpacing: 10

            Repeater {
                model: overlay.shortcuts.length * 2
                delegate: PlainLabel {
                    readonly property var entry: overlay.shortcuts[Math.floor(index / 2)]
                    text: entry[index % 2]
                    color: index % 2 === 0 ? theme.accent : theme.foreground
                    font.pixelSize: 13
                }
            }
        }
    }
}
