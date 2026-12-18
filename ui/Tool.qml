import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Button {
    id: button
    property string symbol
    property string hint: text
    property bool primary: false
    property bool active: checked
    property color tint: primary ? palette.highlightedText : active ? palette.highlight : palette.text
    property int iconSize: 19
    Accessible.name: hint
    ToolTip.visible: hovered && hint !== "" && hint !== text
    ToolTip.text: hint
    ToolTip.delay: 500
    focusPolicy: Qt.StrongFocus
    implicitHeight: 36
    implicitWidth: Math.max(36, contentItem.implicitWidth + (text ? 22 : 12))
    opacity: enabled ? 1 : 0.42
    padding: 0
    background: Rectangle {
        radius: 7
        color: button.primary ? button.palette.highlight : button.active ? button.palette.alternateBase :
               button.hovered || button.down ? button.palette.midlight : "transparent"
        border.color: button.visualFocus ? button.palette.highlight : "transparent"
        border.width: 2
        opacity: button.primary && button.hovered ? 0.85 : 1
    }
    contentItem: Item {
        implicitWidth: parts.implicitWidth
        RowLayout {
            id: parts
            anchors.centerIn: parent
            spacing: 7
            Glyph { visible: !!button.symbol; name: button.symbol; ink: button.tint
                    implicitWidth: button.iconSize; implicitHeight: button.iconSize }
            Label { visible: !!text; text: button.text; color: button.tint; font.weight: Font.DemiBold
                   font.pixelSize: 14; textFormat: Text.PlainText }
        }
    }
}
