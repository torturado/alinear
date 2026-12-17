import QtQuick
import QtQuick.Controls

Button {
    id: control
    property bool primary: false
    implicitHeight: 40
    topInset: 0
    bottomInset: 0
    topPadding: 0
    bottomPadding: 0
    leftPadding: 18
    rightPadding: 18
    hoverEnabled: true
    opacity: enabled ? 1 : 0.6
    // Let the focused action take precedence over the window's default action.
    Keys.onShortcutOverride: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
            event.accepted = true
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            event.accepted = true
            if (!event.isAutoRepeat) control.click()
        }
    }
    background: Rectangle {
        radius: theme.radius
        color: control.primary ? theme.accent : Qt.alpha(theme.foreground, 0.07)
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? theme.foreground : Qt.alpha(theme.foreground, 0.18)
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: control.down ? "#30000000" : control.hovered ? "#18ffffff" : "transparent"
        }
    }
    contentItem: Text {
        text: control.text
        font.pixelSize: 14
        font.weight: Font.Medium
        color: control.primary ? theme.accentForeground : theme.foreground
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
