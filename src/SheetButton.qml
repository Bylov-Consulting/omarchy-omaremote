import QtQuick
import QtQuick.Controls

// A dialog button: the main one filled with the accent, the rest outlined.
Button {
    id: button
    property bool primary: false
    property bool danger: false

    implicitHeight: 34
    leftPadding: 16
    rightPadding: 16
    font.pixelSize: 13

    readonly property color fill: danger ? theme.bad : theme.accent

    background: Rectangle {
        radius: Math.min(6, theme.radius)
        color: button.primary ? (button.down ? Qt.darker(button.fill, 1.15) : button.hovered ? Qt.lighter(button.fill, 1.08) : button.fill)
                              : (button.hovered ? theme.selection : "transparent")
        border.color: button.primary ? button.fill : button.visualFocus ? theme.accent : theme.border
        border.width: 1
    }
    contentItem: Text {
        text: button.text
        textFormat: Text.PlainText
        font: button.font
        color: button.primary ? (button.danger ? "white" : theme.accentForeground) : theme.foreground
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
