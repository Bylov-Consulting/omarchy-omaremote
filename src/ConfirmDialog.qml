import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// "Are you sure?" for deleting and quitting. Y or Enter confirms.
Sheet {
    id: dialog
    property string message
    property string confirmText
    property var pendingAction: null

    width: Math.min(400, parent.width - 40)

    function ask(heading, text, button, action) {
        title = heading
        message = text
        confirmText = button
        pendingAction = action
        open()
    }

    function confirm() {
        const action = pendingAction
        pendingAction = null
        close()
        if (action)
            action()
    }

    Shortcut { sequences: ["Return", "Enter", "Y"]; enabled: dialog.opened; onActivated: dialog.confirm() }
    Shortcut { sequence: "N"; enabled: dialog.opened; onActivated: dialog.close() }

    PlainLabel {
        Layout.fillWidth: true
        text: dialog.message
        color: theme.foreground
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 8
        Item { Layout.fillWidth: true }
        SheetButton { text: qsTr("Cancel"); onClicked: dialog.close() }
        SheetButton { text: dialog.confirmText; primary: true; danger: true; onClicked: dialog.confirm() }
    }
}
