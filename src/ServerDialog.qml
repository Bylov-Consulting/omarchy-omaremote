import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Adds a server, or edits one. The password field is optional: left empty it
// keeps whatever the keyring has, and OmaRemote asks at connect time when it
// has nothing.
Sheet {
    id: dialog
    property string serverId: ""
    property string error: ""
    signal saved(string id)

    title: serverId ? qsTr("Edit server") : qsTr("New server")

    function edit(map) {
        serverId = map.id || ""
        nameField.text = map.name || ""
        hostField.text = map.host || ""
        userField.text = map.username || ""
        domainField.text = map.domain || ""
        passwordField.text = ""
        fullscreenSwitch.checked = !!map.fullscreen
        clipboardSwitch.checked = map.clipboard !== false
        homeSwitch.checked = !!map.homeDrive
        error = ""
        backend.clearStatus()
        open()
        const first = serverId ? nameField : hostField
        first.forceActiveFocus()
    }

    function save() {
        if (hostField.text.trim() === "") {
            error = qsTr("Enter the server's host name or address.")
            hostField.forceActiveFocus()
            return
        }
        const id = backend.saveServer({
            id: serverId,
            name: nameField.text,
            host: hostField.text,
            username: userField.text,
            domain: domainField.text,
            password: passwordField.text,
            fullscreen: fullscreenSwitch.checked,
            clipboard: clipboardSwitch.checked,
            homeDrive: homeSwitch.checked
        })
        if (id) {
            saved(id)
            close()
        } else {
            error = backend.status
        }
    }

    Shortcut { sequences: ["Return", "Enter"]; enabled: dialog.opened; onActivated: dialog.save() }

    // A typed password goes with the dialog instead of lingering in a hidden
    // field until the next time it opens.
    onClosed: passwordField.text = ""

    TextField {
        id: hostField
        Layout.fillWidth: true
        placeholderText: qsTr("Host or IP, with :port if not 3389")
        Material.containerStyle: Material.Outlined
        inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhUrlCharactersOnly
    }
    TextField {
        id: nameField
        Layout.fillWidth: true
        placeholderText: qsTr("Name (optional)")
        Material.containerStyle: Material.Outlined
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        TextField {
            id: userField
            Layout.fillWidth: true
            Layout.preferredWidth: 3
            placeholderText: qsTr("Username")
            Material.containerStyle: Material.Outlined
            inputMethodHints: Qt.ImhNoAutoUppercase
        }
        TextField {
            id: domainField
            Layout.fillWidth: true
            Layout.preferredWidth: 2
            placeholderText: qsTr("Domain")
            Material.containerStyle: Material.Outlined
            inputMethodHints: Qt.ImhNoAutoUppercase
        }
    }
    TextField {
        id: passwordField
        Layout.fillWidth: true
        placeholderText: dialog.serverId ? qsTr("New password (empty keeps the saved one)") : qsTr("Password (optional)")
        echoMode: TextInput.Password
        // Keeps input methods (fcitx5 on Omarchy) from learning or suggesting it.
        inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        Material.containerStyle: Material.Outlined
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 4
        spacing: 0
        Switch { id: fullscreenSwitch; text: qsTr("Open fullscreen"); font.pixelSize: 13; Layout.leftMargin: -6 }
        Switch { id: clipboardSwitch; text: qsTr("Share clipboard"); font.pixelSize: 13; Layout.leftMargin: -6 }
        Switch { id: homeSwitch; text: qsTr("Share home folder"); font.pixelSize: 13; Layout.leftMargin: -6 }
    }

    PlainLabel {
        Layout.fillWidth: true
        visible: dialog.error !== ""
        text: dialog.error
        color: theme.bad
        font.pixelSize: 12
        wrapMode: Text.Wrap
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 8

        SheetButton {
            visible: dialog.serverId !== ""
            text: qsTr("Forget password")
            onClicked: backend.forgetPassword(dialog.serverId)
        }
        Item { Layout.fillWidth: true }
        SheetButton { text: qsTr("Cancel"); onClicked: dialog.close() }
        SheetButton { text: qsTr("Save"); primary: true; onClicked: dialog.save() }
    }
}
