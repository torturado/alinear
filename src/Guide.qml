import QtQuick

Rectangle {
    id: screen
    required property bool fixed
    readonly property int band: Math.min(64, Math.round(Math.min(width, height) * 0.1))
    readonly property color guideColor: fixed ? "#a5c3ff" : "#51f1d5"
    readonly property bool horizontal: backend.edge < 2
    readonly property real guideX: fixed ? Math.floor(width / 2)
                                         : backend.guide * width / Math.max(1, backend.referenceSize.width)
    readonly property real guideY: fixed ? Math.floor(height / 2)
                                         : backend.guide * height / Math.max(1, backend.referenceSize.height)
    color: fixed ? "#0e1526" : "#111f36"
    focus: true

    function choose(edge, x, y) {
        const value = edge < 2 ? y * backend.referenceSize.height / height
                               : x * backend.referenceSize.width / width
        backend.point(edge, Math.floor(value))
    }
    Keys.onPressed: event => {
        const step = event.modifiers & Qt.ShiftModifier ? 10 : 1
        switch (event.key) {
        case Qt.Key_Q: Qt.quit(); break
        case Qt.Key_Escape: backend.cancel(); break
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            if (!event.isAutoRepeat) backend.preview()
            break
        case Qt.Key_Tab: choose((backend.edge + 1) % 4, width / 2, height / 2); break
        case Qt.Key_Backtab: choose((backend.edge + 3) % 4, width / 2, height / 2); break
        case Qt.Key_Up:
        case Qt.Key_Left: backend.point(backend.edge, backend.guide - step); break
        case Qt.Key_Down:
        case Qt.Key_Right: backend.point(backend.edge, backend.guide + step); break
        default: return
        }
        event.accepted = true
    }

    Repeater {
        model: screen.fixed ? 0 : 4
        delegate: Rectangle {
            required property int index
            readonly property bool side: index < 2
            readonly property bool active: backend.edge === index
            x: index === 1 ? screen.width - width : side ? 0 : screen.band
            y: index === 3 ? screen.height - height : side ? screen.band : 0
            width: side ? screen.band : screen.width - 2 * screen.band
            height: side ? screen.height - 2 * screen.band : screen.band
            color: active ? "#28596b" : "#1c3554"
            border.color: active ? screen.guideColor : "#3c5573"
            Text {
                anchors.centerIn: parent
                text: ["←", "→", "↑", "↓"][parent.index]
                font.pixelSize: 24
                color: parent.active ? screen.guideColor : "#b3c5e1"
            }
        }
    }

    // Keep instructions clear of both axes, including near the corners.
    Column {
        readonly property real margin: screen.fixed ? 16 : screen.band + 12
        readonly property bool split: screen.fixed || !screen.horizontal
        readonly property bool rightHalf: !screen.fixed && screen.guideX < screen.width / 2
        width: Math.min(560, (split ? parent.width / 2 : parent.width) - 2 * margin)
        x: split ? (rightHalf ? 0.75 : 0.25) * parent.width - width / 2 : (parent.width - width) / 2
        y: Math.max(margin, Math.round(parent.height * 0.25 - height / 2))
        visible: screen.fixed || (!screen.horizontal || Math.abs(screen.guideY - (y + height / 2)) > height / 2 + 6)
        spacing: 10
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: screen.fixed ? backend.target : backend.reference
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            font.pixelSize: 22
            font.weight: Font.DemiBold
            color: screen.guideColor
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: screen.fixed ? qsTr("Match the other monitor’s guide to this crosshair.")
                               : qsTr("Move to the edge facing %1. Click when the lines meet.").arg(backend.target)
            textFormat: Text.PlainText
            font.pixelSize: 16
            color: "#f0f5ff"
        }
    }

    Text {
        x: screen.horizontal ? (parent.width - width) / 2
                             : (screen.guideX < parent.width / 2 ? 0.75 : 0.25) * parent.width - width / 2
        y: parent.height * 0.76
        width: (screen.horizontal ? parent.width : parent.width / 2) - 2 * screen.band - 16
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        readonly property string hints: [qsTr("Tab   Edge"), qsTr("Arrows   Adjust"),
                                         qsTr("Enter   Preview"), qsTr("Esc   Cancel")]
                                         .join(width < 650 ? "\n" : "     ·     ")
        text: hints
        lineHeight: width < 650 ? 1.35 : 1
        color: "#bdcce4"
        font.pixelSize: 14
        visible: !screen.fixed && y + height < screen.height - screen.band
                 && (!screen.horizontal || Math.abs(screen.guideY - (y + height / 2)) > height / 2 + 6)
    }

    Rectangle {
        visible: screen.fixed || screen.horizontal
        y: Math.floor(screen.guideY)
        height: 2
        width: parent.width
        color: screen.guideColor
    }
    Rectangle {
        visible: screen.fixed || !screen.horizontal
        x: Math.floor(screen.guideX)
        width: 2
        height: parent.height
        color: screen.guideColor
    }
    Rectangle {
        visible: screen.fixed
        x: Math.floor(parent.width / 2) - width / 2 + 1
        y: Math.floor(parent.height / 2) - height / 2 + 1
        width: 24
        height: 24
        radius: 12
        color: "transparent"
        border.width: 2
        border.color: screen.guideColor
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: screen.fixed ? Qt.ArrowCursor : Qt.CrossCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        function track(x, y) {
            const distances = [x, width - x, y, height - y]
            const nearest = Math.min(...distances)
            if (screen.fixed || nearest > screen.band)
                return false
            screen.choose(distances.indexOf(nearest), x, y)
            return true
        }
        onPositionChanged: mouse => track(mouse.x, mouse.y)
        onReleased: mouse => {
            if (mouse.button === Qt.RightButton)
                backend.cancel()
            else if (containsMouse && track(mouse.x, mouse.y))
                backend.preview()
        }
    }
}
