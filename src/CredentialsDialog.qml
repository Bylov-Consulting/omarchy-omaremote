import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Asks for the password when the keyring has none, or when the server turned
// the saved one down.
Sheet {
    id: dialog
    property string serverId: ""
    property string reason: ""

    title: {
        const server = serverId ? backend.server(serverId) : null
        return qsTr("Sign in to %1").arg(server ? (server.name || server.host) : "")
    }

    function ask(id, username, why) {
        serverId = id
        reason = why
        userField.text = username
        passwordField.text = ""
        rememberBox.checked = true
        open()
        const first = username ? passwordField : userField
        first.forceActiveFocus()
    }

    function submit() {
        if (userField.text.trim() === "") {
            userField.forceActiveFocus()
            return
        }
        const id = serverId
        close()
        backend.connectWith(id, userField.text, passwordField.text, rememberBox.checked)
    }

    Shortcut { sequences: ["Return", "Enter"]; enabled: dialog.opened; onActivated: dialog.submit() }

    Label {
        Layout.fillWidth: true
        visible: dialog.reason !== ""
        text: dialog.reason
        color: theme.bad
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }
    TextField {
        id: userField
        Layout.fillWidth: true
        placeholderText: qsTr("Username")
        Material.containerStyle: Material.Outlined
        inputMethodHints: Qt.ImhNoAutoUppercase
    }
    TextField {
        id: passwordField
        Layout.fillWidth: true
        placeholderText: qsTr("Password")
        echoMode: TextInput.Password
        Material.containerStyle: Material.Outlined
    }
    CheckBox {
        id: rememberBox
        Layout.leftMargin: -8
        text: qsTr("Remember in the keyring")
        font.pixelSize: 13
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 8
        Item { Layout.fillWidth: true }
        SheetButton { text: qsTr("Cancel"); onClicked: dialog.close() }
        SheetButton { text: qsTr("Connect"); primary: true; onClicked: dialog.submit() }
    }
}
