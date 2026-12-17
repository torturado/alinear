import QtQuick
import QtQuick.Controls

Rectangle {
    id: map
    radius: theme.radius
    color: Qt.tint(theme.background, theme.light ? "#08000000" : "#33000000")
    border.color: Qt.alpha(theme.foreground, 0.13)
    readonly property rect bounds: backend.bounds
    readonly property real ratio: Math.max(0, Math.min((width - 56) / Math.max(1, bounds.width),
                                                       (height - 52) / Math.max(1, bounds.height)))
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true
    clip: true

    Canvas {
        anchors.fill: parent
        property color dot: Qt.alpha(theme.foreground, 0.16)
        onDotChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.fillStyle = dot
            for (let x = 10; x < width; x += 16)
                for (let y = 10; y < height; y += 16)
                    ctx.fillRect(x, y, 1.5, 1.5)
        }
    }

    Item {
        anchors.centerIn: parent
        width: map.ratio * map.bounds.width
        height: map.ratio * map.bounds.height
        Repeater {
            model: backend.monitors
            delegate: AbstractButton {
                id: monitor
                required property var modelData
                readonly property rect geometry: modelData.rect
                readonly property bool selected: modelData.name === backend.target
                readonly property color ink: selected ? theme.accent : theme.foreground
                x: Math.round((geometry.x - map.bounds.x) * map.ratio) + 2
                y: Math.round((geometry.y - map.bounds.y) * map.ratio) + 2
                width: Math.max(1, Math.round(geometry.width * map.ratio) - 4)
                height: Math.max(1, Math.round(geometry.height * map.ratio) - 4)
                enabled: backend.ready
                hoverEnabled: true
                text: modelData.name
                Accessible.name: modelData.name + " " + geometry.width + " × " + geometry.height
                onClicked: backend.select(modelData.name)
                background: Rectangle {
                    radius: theme.radius
                    color: Qt.tint(map.color, Qt.alpha(monitor.ink, monitor.hovered ? 0.25 : monitor.selected ? 0.18 : 0.08))
                    border.width: monitor.selected || monitor.visualFocus ? 2 : 1
                    border.color: monitor.visualFocus ? theme.foreground : Qt.alpha(monitor.ink, monitor.selected ? 1 : 0.45)
                }
                contentItem: Item {
                    clip: true
                    Column {
                        anchors.centerIn: parent
                        width: Math.max(0, parent.width - 10)
                        spacing: 5
                        Text {
                            width: parent.width
                            text: monitor.modelData.name
                            textFormat: Text.PlainText
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: monitor.width > 126 ? 18 : 14
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            elide: Text.ElideMiddle
                        }
                        Text {
                            width: parent.width
                            visible: monitor.width > implicitWidth + 12 && monitor.height > 64
                            text: monitor.geometry.width + " × " + monitor.geometry.height
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: 12
                            color: Qt.alpha(theme.foreground, 0.85)
                        }
                    }
                }
                ToolTip.visible: hovered || visualFocus
                ToolTip.delay: 450
                ToolTip.text: Accessible.name
            }
        }
        // The preview line crosses both monitors at the chosen desktop coordinate.
        Rectangle {
            visible: backend.phase === phaseIds.preview || backend.phase === phaseIds.confirming
            readonly property bool horizontal: backend.edge < 2
            readonly property rect ref: backend.monitors.find(m => m.name === backend.reference)?.rect ?? Qt.rect(0,0,0,0)
            readonly property rect target: backend.monitors.find(m => m.name === backend.target)?.rect ?? Qt.rect(0,0,0,0)
            readonly property real seamX: backend.edge === 0 ? ref.x : target.x
            readonly property real seamY: backend.edge === 2 ? ref.y : target.y
            x: Math.round(((horizontal ? seamX : ref.x + backend.guide) - map.bounds.x) * map.ratio) - width / 2
            y: Math.round(((horizontal ? ref.y + backend.guide : seamY) - map.bounds.y) * map.ratio) - height / 2
            width: horizontal ? (Math.min(ref.width, target.width) * map.ratio < 140 ? 12 : 36) : 2
            height: horizontal ? 2 : (Math.min(ref.height, target.height) * map.ratio < 100 ? 12 : 36)
            color: theme.accent
        }
    }
}
