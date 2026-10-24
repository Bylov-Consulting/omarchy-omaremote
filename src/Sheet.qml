import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The centered panel every OmaRemote dialog sits on, drawn in the theme's
// surface color with Hyprland's rounding.
Popup {
    id: sheet
    property string title
    default property alias content: body.data

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 40)
    padding: 24
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape

    Material.roundedScale: theme.radius

    Overlay.modal: Rectangle { color: Qt.alpha(theme.sunken, 0.72) }

    background: Rectangle {
        color: theme.surface
        radius: theme.radius
        border.color: theme.border
        border.width: 1
    }

    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 90 } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 70 } }

    contentItem: ColumnLayout {
        spacing: 14

        PlainLabel {
            Layout.fillWidth: true
            text: sheet.title
            color: theme.strong
            font.pixelSize: 16
            font.bold: true
            elide: Text.ElideRight
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 10
        }
    }
}
