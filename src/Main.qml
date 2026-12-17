import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 720
    height: 530
    minimumWidth: 340
    minimumHeight: 420
    visible: true
    title: "Alinear"
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool preview: backend.phase === phaseIds.preview
    readonly property bool confirming: backend.phase === phaseIds.confirming
    readonly property bool busy: backend.saving || backend.phase === phaseIds.applying || backend.phase === phaseIds.reverting
    readonly property bool compact: width < 620
    readonly property bool canSave: backend.ready || confirming
    onClosing: event => event.accepted = backend.requestClose()

    function advance() {
        if (busy) return
        if (backend.ready) backend.start()
        else if (preview) backend.apply()
        else if (confirming) backend.keep()
    }

    Shortcut { sequence: "Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+S"; autoRepeat: false; enabled: !help.visible && win.canSave && !win.busy; onActivated: backend.save() }
    Shortcut { sequence: "?"; enabled: !win.busy && !win.confirming; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: backend.cancel() }
    Shortcut { sequence: "Return"; autoRepeat: false; enabled: !help.visible; onActivated: win.advance() }
    Shortcut { sequence: "Space"; autoRepeat: false; enabled: !help.visible && !(win.activeFocusItem instanceof AbstractButton); onActivated: win.advance() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: translator.rtl
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(960, parent.width - (win.compact ? 32 : 48))
            height: Math.min(720, parent.height - (win.compact ? 32 : 48))
            spacing: 16

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Label {
                    Layout.fillWidth: true
                    text: win.preview ? qsTr("Preview") : win.confirming ? qsTr("Keep this layout?") : qsTr("Monitor alignment")
                    font.pixelSize: win.compact ? 18 : 22
                    font.weight: Font.Medium
                    wrapMode: Text.Wrap
                }
                ActionButton {
                    text: "?"
                    Accessible.name: qsTr("Keyboard shortcuts")
                    enabled: !win.busy && !win.confirming
                    implicitWidth: 38
                    implicitHeight: 38
                    onClicked: help.open()
                }
            }

            MonitorMap {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: backend.monitors.length > 1
            }
            Item {
                Layout.fillHeight: true
                Layout.fillWidth: true
                visible: backend.monitors.length <= 1
                Image {
                    source: "qrc:/alinear.svg"
                    sourceSize: Qt.size(66, 66)
                    anchors.centerIn: parent
                }
            }

            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 14
                lineHeight: 1.15
                text: {
                    if (backend.saving) return qsTr("Saving layout…")
                    if (win.confirming) {
                        const timer = qsTr("Restoring the previous layout in %1 s.").arg(backend.remaining)
                        return backend.message ? backend.message + "\n" + timer : timer
                    }
                    if (backend.message) return backend.message
                    if (win.preview) return qsTr("Check the new position before applying it to this session.")
                    if (win.busy) return qsTr("Checking the monitor positions…")
                    return qsTr("Select the monitor to move. Click the reference monitor to swap them.")
                }
            }

            GridLayout {
                Layout.fillWidth: true
                visible: backend.ready || backend.saving || backend.phase !== phaseIds.idle
                columns: win.compact || win.confirming ? 1 : 2
                rowSpacing: 12
                columnSpacing: 16
                Label {
                    visible: !win.confirming
                    Layout.fillWidth: true
                    text: qsTr("Move %1 relative to %2").arg(backend.target).arg(backend.reference)
                    textFormat: Text.PlainText
                    font.pixelSize: 14
                    font.weight: Font.Medium
                    wrapMode: Text.Wrap
                }
                GridLayout {
                    Layout.alignment: Qt.AlignRight
                    Layout.fillWidth: win.compact
                    columns: win.compact ? 2 : 3
                    columnSpacing: 8
                    rowSpacing: 8
                    ActionButton {
                        Layout.columnSpan: win.compact && win.confirming ? 2 : 1
                        Layout.fillWidth: win.compact
                        visible: win.canSave || backend.saving
                        enabled: !win.busy
                        text: qsTr("Save permanently")
                        leftPadding: 12
                        rightPadding: 12
                        onClicked: backend.save()
                    }
                    ActionButton {
                        Layout.fillWidth: win.compact
                        visible: win.preview || win.confirming || (win.busy && !backend.saving)
                        enabled: !win.busy
                        text: win.confirming || backend.phase === phaseIds.reverting ? qsTr("Revert") : qsTr("Cancel")
                        onClicked: backend.cancel()
                    }
                    ActionButton {
                        Layout.fillWidth: win.compact
                        primary: true
                        enabled: !win.busy && (backend.ready || win.preview || win.confirming)
                        text: win.preview || backend.phase === phaseIds.applying ? qsTr("Apply")
                              : win.confirming || backend.phase === phaseIds.reverting ? qsTr("Keep") : qsTr("Align")
                        onClicked: win.advance()
                    }
                }
            }
        }
    }

    Popup {
        id: help
        anchors.centerIn: parent
        width: Math.min(390, win.width - 32)
        modal: true
        focus: true
        padding: 20
        background: Rectangle {
            radius: theme.radius
            color: theme.background
            border.color: Qt.alpha(theme.foreground, 0.28)
        }
        contentItem: ColumnLayout {
            spacing: 14
            Label {
                text: qsTr("Keyboard shortcuts")
                font.pixelSize: 18
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                lineHeight: 1.4
                text: qsTr("Tab   Choose a monitor or edge\nSpace   Select or continue\nArrows   Move the guide by 1 px\nShift + arrows   Move by 10 px\nEnter   Continue\nEsc   Cancel or revert\nQ   Quit")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Ctrl+S   Save permanently")
            }
            ActionButton {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Close")
                onClicked: help.close()
            }
        }
    }
}
