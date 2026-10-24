import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One saved server in the list.
Item {
    id: row
    property var server
    property bool selected: false
    signal clicked()
    signal activated()

    implicitHeight: 62

    Rectangle {
        anchors.fill: parent
        radius: Math.min(6, theme.radius)
        color: row.selected ? theme.selection : hover.hovered ? Qt.alpha(theme.selection, 0.45) : "transparent"

        // The accent bar Omarchy's menus use for the current item.
        Rectangle {
            visible: row.selected
            width: 3
            height: parent.height - 16
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            radius: 1.5
            color: theme.accent
        }
    }

    HoverHandler { id: hover }
    TapHandler {
        onTapped: row.clicked()
        onDoubleTapped: row.activated()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 18
        anchors.rightMargin: 16
        spacing: 14

        Rectangle {
            width: 8
            height: 8
            radius: 4
            color: row.server.connected ? theme.good : "transparent"
            border.color: row.server.connected ? theme.good : theme.border
            border.width: 1.5
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3

            PlainLabel {
                Layout.fillWidth: true
                text: row.server.displayName
                color: row.selected ? theme.strong : theme.foreground
                font.pixelSize: 15
                font.bold: row.selected
                elide: Text.ElideRight
            }
            PlainLabel {
                Layout.fillWidth: true
                text: {
                    const s = row.server
                    const user = s.username ? (s.domain ? s.domain + "\\" + s.username : s.username) + " @ " : ""
                    return user + s.host
                }
                color: theme.subtle
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }

        PlainLabel {
            visible: row.server.fullscreen
            text: qsTr("fullscreen")
            color: theme.subtle
            font.pixelSize: 11
        }
        PlainLabel {
            visible: row.server.connected
            text: qsTr("connected")
            color: theme.good
            font.pixelSize: 12
        }
    }
}
