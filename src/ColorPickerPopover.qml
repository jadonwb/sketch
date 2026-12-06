import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Self-contained HSV color picker + #RRGGBB hex input popover.
Rectangle {
    id: picker

    property color currentColor: "#2563eb"
    signal colorPicked(color c)
    signal dismissed()

    property real hue: 0.6
    property real sat: 0.8
    property real val: 0.9
    property bool syncing: false

    function loadFromColor(c) {
        syncing = true
        const h = c.hsvHue
        hue = h >= 0 ? h : 0
        sat = c.hsvSaturation
        val = c.hsvValue
        hexInput.text = c.toString().toUpperCase()
        syncing = false
    }

    function emitFromHsv() {
        if (syncing)
            return
        const c = Qt.hsva(hue, sat, val, 1.0)
        syncing = true
        hexInput.text = c.toString().toUpperCase()
        syncing = false
        picker.colorPicked(c)
    }

    onVisibleChanged: {
        if (visible)
            loadFromColor(currentColor)
    }

    color: Qt.rgba(0, 0, 0, 0.35)

    MouseArea {
        anchors.fill: parent
        onClicked: picker.dismissed()
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: 276
        height: content.implicitHeight + 32
        radius: Math.max(6, theme.radius)
        color: theme.background
        border.width: 1
        border.color: Qt.alpha(theme.foreground, 0.18)

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: content
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Custom color")
                    color: theme.foreground
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                Rectangle {
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 24
                    radius: 12
                    color: Qt.hsva(picker.hue, picker.sat, picker.val, 1.0)
                    border.width: 1
                    border.color: Qt.alpha(theme.foreground, 0.25)
                }
            }

            // Saturation (X) x Value (Y) 2D color square
            Item {
                id: svBox
                Layout.fillWidth: true
                Layout.preferredHeight: 160

                Rectangle {
                    anchors.fill: parent
                    radius: Math.min(4, theme.radius > 0 ? theme.radius : 3)
                    color: Qt.hsva(picker.hue, 1.0, 1.0, 1.0)

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: "#ffffff" }
                            GradientStop { position: 1.0; color: "#00ffffff" }
                        }
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        gradient: Gradient {
                            orientation: Gradient.Vertical
                            GradientStop { position: 0.0; color: "#00000000" }
                            GradientStop { position: 1.0; color: "#ff000000" }
                        }
                    }

                    border.width: 1
                    border.color: Qt.alpha(theme.foreground, 0.18)
                }

                // Reticle dot
                Rectangle {
                    x: Math.max(0, Math.min(svBox.width, picker.sat * svBox.width)) - 7
                    y: Math.max(0, Math.min(svBox.height, (1.0 - picker.val) * svBox.height)) - 7
                    width: 14
                    height: 14
                    radius: 7
                    color: "transparent"
                    border.width: 2
                    border.color: "white"

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 2
                        radius: 5
                        color: "transparent"
                        border.width: 1
                        border.color: "black"
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.CrossCursor
                    function updatePos(mx, my) {
                        picker.sat = Math.max(0, Math.min(1, mx / width))
                        picker.val = Math.max(0, Math.min(1, 1.0 - my / height))
                        picker.emitFromHsv()
                    }
                    onPressed: function(mouse) { updatePos(mouse.x, mouse.y) }
                    onPositionChanged: function(mouse) { if (pressed) updatePos(mouse.x, mouse.y) }
                }
            }

            // Hue rainbow bar
            Item {
                id: hueBar
                Layout.fillWidth: true
                Layout.preferredHeight: 16

                Rectangle {
                    anchors.fill: parent
                    radius: 8
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.00; color: "#ff0000" }
                        GradientStop { position: 0.17; color: "#ffff00" }
                        GradientStop { position: 0.33; color: "#00ff00" }
                        GradientStop { position: 0.50; color: "#00ffff" }
                        GradientStop { position: 0.67; color: "#0000ff" }
                        GradientStop { position: 0.83; color: "#ff00ff" }
                        GradientStop { position: 1.00; color: "#ff0000" }
                    }
                    border.width: 1
                    border.color: Qt.alpha(theme.foreground, 0.18)
                }

                Rectangle {
                    x: Math.max(0, Math.min(hueBar.width - width, picker.hue * hueBar.width - width / 2))
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10
                    height: 18
                    radius: 5
                    color: "white"
                    border.width: 1.5
                    border.color: "#18181b"
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    function updateHue(mx) {
                        picker.hue = Math.max(0, Math.min(0.999, mx / width))
                        picker.emitFromHsv()
                    }
                    onPressed: function(mouse) { updateHue(mouse.x) }
                    onPositionChanged: function(mouse) { if (pressed) updateHue(mouse.x) }
                }
            }

            // Hex input + Done button
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    radius: Math.min(6, theme.radius > 0 ? theme.radius : 4)
                    color: Qt.alpha(theme.foreground, 0.05)
                    border.width: 1
                    border.color: hexInput.activeFocus ? theme.accent : Qt.alpha(theme.foreground, 0.16)

                    TextInput {
                        id: hexInput
                        objectName: "hexColorInput"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        verticalAlignment: Text.AlignVCenter
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        font.pixelSize: 13
                        font.family: "monospace"
                        maximumLength: 7
                        onTextEdited: {
                            const cleaned = text.trim()
                            if (/^#[0-9a-fA-F]{6}$/.test(cleaned)) {
                                const c = Qt.color(cleaned)
                                picker.syncing = true
                                picker.hue = c.hsvHue >= 0 ? c.hsvHue : 0
                                picker.sat = c.hsvSaturation
                                picker.val = c.hsvValue
                                picker.syncing = false
                                picker.colorPicked(c)
                            }
                        }
                        onAccepted: picker.dismissed()
                    }
                }

                BarButton {
                    text: qsTr("Done")
                    primary: true
                    compact: true
                    onClicked: picker.dismissed()
                }
            }
        }
    }
}
