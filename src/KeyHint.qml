import QtQuick
import QtQuick.Controls

// A key cap and what it does, for the footer and the help overlay.
Row {
    property string keys
    property string label
    spacing: 7

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(20, cap.implicitWidth + 10)
        height: 20
        radius: Math.min(4, theme.radius)
        color: theme.surface
        border.color: theme.border
        border.width: 1

        PlainLabel {
            id: cap
            anchors.centerIn: parent
            text: keys
            color: theme.strong
            font.pixelSize: 11
        }
    }
    PlainLabel {
        anchors.verticalCenter: parent.verticalCenter
        text: label
        color: theme.subtle
        font.pixelSize: 12
    }
}
