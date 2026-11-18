import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 760
    height: 540
    minimumWidth: 480
    minimumHeight: 360
    visible: true
    title: "OmaRemote"
    color: theme.background
    font.family: "monospace"
    font.pixelSize: 14

    Material.theme: theme.dark ? Material.Dark : Material.Light
    Material.accent: theme.accent
    Material.primary: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.surface
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool quitConfirmed: false
    property string selectedId: ""
    readonly property var servers: backend.servers
    readonly property var selected: list.currentIndex >= 0 && list.currentIndex < servers.length
                                    ? servers[list.currentIndex] : null
    readonly property bool busy: serverDialog.opened || credentialsDialog.opened
                                 || confirmDialog.opened || helpVisible

    function newServer() {
        serverDialog.edit({ clipboard: true })
    }
    function editSelected() {
        if (selected)
            serverDialog.edit(backend.server(selected.id))
    }
    function connectSelected() {
        if (selected)
            backend.connectTo(selected.id)
    }
    function disconnectSelected() {
        if (selected && selected.connected)
            backend.disconnectSession(selected.id)
    }
    function deleteSelected() {
        if (!selected)
            return
        const id = selected.id
        confirmDialog.ask(qsTr("Delete %1?").arg(selected.displayName),
                          qsTr("Its saved password is removed from the keyring too."),
                          qsTr("Delete"),
                          () => backend.removeServer(id))
    }
    function select(index) {
        if (servers.length === 0)
            return
        list.currentIndex = Math.max(0, Math.min(servers.length - 1, index))
        selectedId = servers[list.currentIndex].id
    }
    function move(step) {
        select(list.currentIndex + step)
    }
    function restoreSelection() {
        const index = servers.findIndex(s => s.id === selectedId)
        select(index >= 0 ? index : list.currentIndex)
    }
    function requestQuit() {
        if (backend.sessionCount === 0) {
            Qt.quit()
            return
        }
        confirmDialog.ask(qsTr("Quit OmaRemote?"),
                          qsTr("%n open sessions will be disconnected.", "", backend.sessionCount),
                          qsTr("Quit"),
                          () => { win.quitConfirmed = true; backend.disconnectAll(); Qt.quit() })
    }

    // Shows the window again, when OmaRemote is launched while it's hidden.
    function present() {
        win.show()
        win.raise()
        win.requestActivate()
    }

    // Closing the window (Super+W) keeps open sessions running: the window
    // only hides, and OmaRemote quits once the last session ends. q quits.
    onClosing: close => {
        if (backend.sessionCount > 0 && !quitConfirmed) {
            close.accepted = false
            win.hide()
        } else {
            Qt.quit()
        }
    }

    // While hidden, quit after the last session ends, unless it ended with an
    // error worth reading.
    function quitIfIdle() {
        if (win.visible || backend.sessionCount > 0)
            return
        if (backend.statusIsError)
            present()
        else
            Qt.quit()
    }

    // The list is rebuilt whenever a server or session changes, so keep the
    // same server selected by id rather than by row.
    // ListView resets its current row when the model changes, so restore it
    // once that has happened.
    onServersChanged: Qt.callLater(restoreSelection)
    Component.onCompleted: select(0)

    Connections {
        target: backend
        function onCredentialsNeeded(id, username, reason) {
            win.present()
            credentialsDialog.ask(id, username, reason)
        }
        // The status is set just after the session is removed.
        function onServersChanged() { Qt.callLater(win.quitIfIdle) }
    }

    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !serverDialog.opened && !credentialsDialog.opened && !confirmDialog.opened; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Esc"; context: Qt.ApplicationShortcut; enabled: !win.busy || win.helpVisible
               onActivated: win.helpVisible ? win.helpVisible = false : backend.clearStatus() }
    Shortcut { sequences: ["Q", "Ctrl+Q"]; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.requestQuit() }
    Shortcut { sequences: ["Return", "Enter", "Space"]; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.connectSelected() }
    Shortcut { sequence: "N"; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.newServer() }
    Shortcut { sequence: "E"; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.editSelected() }
    Shortcut { sequences: ["D", "Delete"]; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.deleteSelected() }
    Shortcut { sequence: "X"; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.disconnectSelected() }
    Shortcut { sequences: ["Down", "J"]; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.move(1) }
    Shortcut { sequences: ["Up", "K"]; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.move(-1) }
    Shortcut { sequence: "Home"; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.select(0) }
    Shortcut { sequence: "End"; context: Qt.ApplicationShortcut; enabled: !win.busy; onActivated: win.select(servers.length - 1) }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Header
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 20
                Layout.bottomMargin: 14
                spacing: 12

                PlainLabel {
                    text: "OmaRemote"
                    color: theme.strong
                    font.pixelSize: 18
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                PlainLabel {
                    visible: backend.sessionCount > 0
                    text: qsTr("%n connected", "", backend.sessionCount)
                    color: theme.good
                    font.pixelSize: 12
                }
                PlainLabel {
                    text: qsTr("%n servers", "", servers.length)
                    color: theme.subtle
                    font.pixelSize: 12
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border; opacity: 0.6 }

            // Servers
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    spacing: 2
                    model: win.servers
                    currentIndex: 0
                    boundsBehavior: Flickable.StopAtBounds
                    highlightMoveDuration: 0
                    ScrollBar.vertical: ScrollBar {}

                    delegate: ServerRow {
                        width: ListView.view.width
                        server: modelData
                        selected: ListView.isCurrentItem
                        onClicked: win.select(index)
                        onActivated: { win.select(index); win.connectSelected() }
                    }
                }

                // First run
                Column {
                    anchors.centerIn: parent
                    spacing: 10
                    visible: win.servers.length === 0

                    PlainLabel {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: backend.freerdpMissing ? qsTr("FreeRDP is not installed") : qsTr("No servers yet")
                        color: theme.strong
                        font.pixelSize: 16
                    }
                    PlainLabel {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: backend.freerdpMissing ? qsTr("Install it with: omarchy pkg add freerdp")
                                                     : qsTr("Press N to add your first Remote Desktop server")
                        color: theme.subtle
                        font.pixelSize: 13
                    }
                }
            }

            // Status line: errors stay until dismissed, the rest fades.
            Rectangle {
                Layout.fillWidth: true
                Layout.leftMargin: 10
                Layout.rightMargin: 10
                Layout.bottomMargin: 6
                visible: backend.status !== ""
                implicitHeight: statusText.implicitHeight + 16
                radius: Math.min(4, theme.radius)
                color: backend.statusIsError ? Qt.alpha(theme.bad, 0.14) : theme.surface
                border.color: backend.statusIsError ? Qt.alpha(theme.bad, 0.5) : theme.border
                border.width: 1

                PlainLabel {
                    id: statusText
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.leftMargin: 12
                    text: backend.status
                    color: backend.statusIsError ? theme.bad : theme.foreground
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                    verticalAlignment: Text.AlignVCenter
                }

                Timer {
                    running: backend.status !== "" && !backend.statusIsError
                    interval: 5000
                    onTriggered: backend.clearStatus()
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: theme.border; opacity: 0.6 }

            // Key hints
            Flow {
                Layout.fillWidth: true
                Layout.margins: 12
                Layout.leftMargin: 20
                spacing: 18

                KeyHint { keys: "enter"; label: selected && selected.connected ? qsTr("show") : qsTr("connect") }
                KeyHint { keys: "n"; label: qsTr("new") }
                KeyHint { keys: "e"; label: qsTr("edit") }
                KeyHint { keys: "d"; label: qsTr("delete") }
                KeyHint { keys: "x"; label: qsTr("disconnect"); visible: selected && selected.connected }
                KeyHint { keys: "?"; label: qsTr("help") }
                KeyHint { keys: "q"; label: qsTr("quit") }
            }
        }

        ServerDialog { id: serverDialog; onSaved: id => { win.selectedId = id; win.restoreSelection() } }
        CredentialsDialog { id: credentialsDialog }
        ConfirmDialog { id: confirmDialog }
        HelpOverlay { id: help; visible: win.helpVisible; onDismissed: win.helpVisible = false }
    }
}
