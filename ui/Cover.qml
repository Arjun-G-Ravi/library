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
        color: {
            const tones = ["#304f43","#774037","#374660","#60485a","#69543a","#265660"]
            const title = cover.book.title
            let sum = 0
            for (let i=0; i<title.length; i++) sum += title.charCodeAt(i)
            return tones[sum % tones.length]
        }
        clip: true
        Rectangle {
            anchors.fill: parent; anchors.margins: 9
            color: "transparent"; border.color: "#75eacd9e"
            visible: picture.status !== Image.Ready && parent.width > 80
        }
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
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: parent.width*0.35; height: 1; color: "#ebc889" }
            Label {
                visible: width > 75 && !!text
                width: parent.width
                text: cover.book.author || ""
                textFormat: Text.PlainText
                font.pixelSize: Math.max(11,width/11)
                color: "#f9e7c8"
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                maximumLineCount: 2
                elide: Text.ElideRight
            }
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
