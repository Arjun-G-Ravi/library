import QtQuick
import QtQuick.Controls

Item {
    id: cover
    required property var book
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        width: picture.status === Image.Ready ? picture.paintedWidth : Math.min(parent.width,parent.height*0.7)
        height: picture.status === Image.Ready ? picture.paintedHeight : parent.height
        color: "#304f43"
        clip: true
        Column {
            visible: picture.status !== Image.Ready
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: 10
            Label {
                width: parent.width
                text: cover.book.title
                textFormat: Text.PlainText
                font.family: "Liberation Serif"
                font.pixelSize: Math.max(9,width/6)
                color: "#fff9db"
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                maximumLineCount: 4
                elide: Text.ElideRight
            }
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: parent.width*0.4; height: 1; color: "#ebc889" }
        }
        Image {
            id: picture
            anchors.centerIn: parent
            source: cover.book.cover
            sourceSize.width: 440
            width: cover.width
            height: cover.height
            fillMode: Image.PreserveAspectFit
            cache: false
            asynchronous: true
        }
        Rectangle { anchors.fill: parent; color: "transparent"; border.color: "#22000000" }
        Rectangle { x: 3; height: parent.height; width: 1; color: "#16000000" }
    }
}
