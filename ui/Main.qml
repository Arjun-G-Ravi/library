import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    visible: true
    title: "Library"
    width: 1180
    height: 800
    minimumWidth: 650
    minimumHeight: 470
    font.family: "Adwaita Sans"
    font.pixelSize: 14
    Settings {
        id: prefs
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/settings.ini"
        property int theme: 0
        property bool listMode: false
        property bool sidebar: true
    }
    readonly property bool dark: prefs.theme === 2 || (prefs.theme === 0 && Qt.styleHints.colorScheme === Qt.Dark)
    palette.window: dark ? "#202421" : "#faf9f5"
    palette.base: dark ? "#181c1a" : "#f0efe9"
    palette.text: dark ? "#f1f2ed" : "#202923"
    palette.windowText: dark ? "#f1f2ed" : "#202923"
    palette.buttonText: dark ? "#f1f2ed" : "#202923"
    palette.button: dark ? "#202421" : "#faf9f5"
    palette.placeholderText: dark ? "#adb6b0" : "#606b64"
    palette.mid: dark ? "#3a403c" : "#dedfd7"
    palette.midlight: dark ? "#343c37" : "#e6e8e0"
    palette.light: dark ? "#365948" : "#dce9df"
    palette.dark: dark ? "#82958a" : "#67746b"
    palette.highlight: dark ? "#93d5b6" : "#215f49"
    palette.highlightedText: dark ? "#10271d" : "white"
    palette.alternateBase: dark ? "#294638" : "#dce9df"
    color: palette.window
    function restoreShelf() { shelf.scrollPosition = shelf.savedScroll }
    function notify(text) {
        notice.text = text
        toast.open()
        dismiss.restart()
    }
    Connections {
        target: catalog
        function onMessage(text) { root.notify(text) }
    }
    Shelf {
        id: shelf
        anchors.fill: parent
        visible: !reading.active
        property real savedScroll
        onRead: book => {
            savedScroll = scrollPosition
            reading.active = true
            if (!reading.item.openBook(book)) reading.active = false
        }
    }
    Connections {
        target: reader
        function onError(text) { root.notify(text) }
    }
    Loader {
        id: reading
        anchors.fill: parent
        active: false
        sourceComponent: ReaderView {
            onLeave: {
                reading.active = false
                Qt.callLater(root.restoreShelf)
            }
        }
    }
    Popup {
        id: toast
        x: (parent.width - width) / 2
        y: parent.height - height - 26
        padding: 14
        background: Rectangle { color: root.palette.text; radius: 9 }
        contentItem: Label {
            id: notice
            width: Math.min(implicitWidth, root.width - 90)
            wrapMode: Text.Wrap
            color: root.palette.window
            textFormat: Text.PlainText
        }
        Timer { id: dismiss; interval: 4500; onTriggered: toast.close() }
    }
}
