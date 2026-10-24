import QtQuick
import QtQuick.Controls

// Every piece of text in OmaRemote. Server names, hosts and FreeRDP's messages
// are shown exactly as written, never interpreted as rich text, so markup in
// them can't restyle the window or load anything.
Label {
    textFormat: Text.PlainText
}
