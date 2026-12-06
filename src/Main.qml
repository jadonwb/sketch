import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sketch 1.0

ApplicationWindow {
    id: win
    width: 1120
    height: 760
    minimumWidth: 720
    minimumHeight: 500
    visible: true
    title: backend.documentName !== "" ? backend.documentName + " — Sketch" : "Sketch"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool dialogOpen: help.opened || quitDialog.opened
    property bool allowClose: false

    function requestQuit() {
        if (backend.unsaved) {
            quitDialog.open()
        } else {
            win.allowClose = true
            Qt.quit()
        }
    }

    onClosing: function(close) {
        if (!win.allowClose && backend.unsaved) {
            close.accepted = false
            quitDialog.open()
        }
    }

    // Shortcuts
    Shortcut { sequence: "?"; enabled: !quitDialog.opened; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.dialogOpen; onActivated: win.requestQuit() }
    Shortcut { sequence: "1"; enabled: !win.dialogOpen; onActivated: backend.tool = 0 }
    Shortcut { sequence: "2"; enabled: !win.dialogOpen; onActivated: backend.tool = 1 }
    Shortcut { sequence: "3"; enabled: !win.dialogOpen; onActivated: backend.tool = 2 }
    Shortcut { sequence: "4"; enabled: !win.dialogOpen; onActivated: backend.tool = 3 }
    Shortcut { sequence: "5"; enabled: !win.dialogOpen; onActivated: backend.tool = 4 }
    Shortcut { sequence: "B"; enabled: !win.dialogOpen && !backend.hasDocument; onActivated: backend.cycleBackground() }
    Shortcut { sequence: "O"; enabled: !win.dialogOpen; onActivated: backend.openFileDialog() }
    Shortcut { sequence: "N"; enabled: !win.dialogOpen; onActivated: backend.newBlank() }
    Shortcut { sequence: "Space"; enabled: !win.dialogOpen; onActivated: backend.copyToClipboard() }
    Shortcut { sequence: "["; enabled: !win.dialogOpen && backend.isPdf; onActivated: backend.prevPage() }
    Shortcut { sequence: "]"; enabled: !win.dialogOpen && backend.isPdf; onActivated: backend.nextPage() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !win.dialogOpen; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo]; enabled: !win.dialogOpen; onActivated: backend.redo() }
    Shortcut { sequences: [StandardKey.Copy]; enabled: !win.dialogOpen; onActivated: backend.copyToClipboard() }
    Shortcut { sequences: [StandardKey.Paste]; enabled: !win.dialogOpen; onActivated: backend.pasteImage() }
    Shortcut { sequences: [StandardKey.Save]; enabled: !win.dialogOpen; onActivated: backend.saveFileDialog() }
    Shortcut { sequence: "Ctrl+K"; enabled: !win.dialogOpen; onActivated: backend.clearPage() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top toolbar
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 54
                color: theme.colors.lighter_background || theme.background

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 4

                    // Stylus / shape tools
                    Repeater {
                        model: [
                            { id: 0, label: qsTr("Pen"), key: "1" },
                            { id: 1, label: qsTr("Highlight"), key: "2" },
                            { id: 2, label: qsTr("Arrow"), key: "3" },
                            { id: 3, label: qsTr("Box"), key: "4" },
                            { id: 4, label: qsTr("Eraser"), key: "5" }
                        ]
                        delegate: Button {
                            id: toolBtn
                            required property var modelData
                            objectName: "tool-" + modelData.id
                            text: modelData.label
                            flat: backend.tool !== modelData.id
                            highlighted: backend.tool === modelData.id
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            Layout.preferredHeight: 32
                            implicitWidth: toolLbl.implicitWidth + 16
                            leftPadding: 8
                            rightPadding: 8
                            onClicked: backend.tool = modelData.id
                            contentItem: Label {
                                id: toolLbl
                                text: toolBtn.text
                                font.pixelSize: 12
                                font.bold: toolBtn.highlighted
                                color: toolBtn.highlighted ? theme.accentForeground : theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 22
                        color: theme.colors.selection || theme.foreground
                        opacity: 0.45
                    }

                    // Color swatches
                    Repeater {
                        model: backend.palette
                        delegate: Rectangle {
                            required property int index
                            required property string modelData
                            objectName: "color-" + index
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            radius: 10
                            color: modelData
                            border.width: backend.colorIndex === index ? 2.5 : 1
                            border.color: backend.colorIndex === index ? theme.accent : (theme.colors.selection || theme.foreground)

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: backend.colorIndex = index
                            }
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 22
                        color: theme.colors.selection || theme.foreground
                        opacity: 0.45
                    }

                    // Stroke sizes
                    Repeater {
                        model: [
                            { idx: 0, label: "S" },
                            { idx: 1, label: "M" },
                            { idx: 2, label: "L" },
                            { idx: 3, label: "XL" }
                        ]
                        delegate: Button {
                            id: sizeBtn
                            required property var modelData
                            objectName: "size-" + modelData.idx
                            text: modelData.label
                            flat: backend.sizeIndex !== modelData.idx
                            highlighted: backend.sizeIndex === modelData.idx
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            Layout.preferredHeight: 28
                            Layout.preferredWidth: 28
                            leftPadding: 2
                            rightPadding: 2
                            onClicked: backend.sizeIndex = modelData.idx
                            contentItem: Label {
                                text: sizeBtn.text
                                font.pixelSize: 11
                                font.bold: sizeBtn.highlighted
                                color: sizeBtn.highlighted ? theme.accentForeground : theme.foreground
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // PDF page controls when a PDF is loaded
                    RowLayout {
                        visible: backend.isPdf
                        spacing: 4

                        Button {
                            text: "<"
                            flat: true
                            enabled: backend.currentPage > 1
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 30
                            onClicked: backend.prevPage()
                        }
                        Label {
                            text: qsTr("Page %1/%2").arg(backend.currentPage).arg(backend.pageCount)
                            font.pixelSize: 12
                        }
                        Button {
                            text: ">"
                            flat: true
                            enabled: backend.currentPage < backend.pageCount
                            Material.roundedScale: theme.radius
                            focusPolicy: Qt.NoFocus
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 30
                            onClicked: backend.nextPage()
                        }
                    }

                    // Blank background cycle
                    Button {
                        id: bgBtn
                        visible: !backend.hasDocument
                        text: backend.backgroundMode === 0 ? qsTr("Paper")
                            : (backend.backgroundMode === 1 ? qsTr("Grid") : qsTr("Dark"))
                        flat: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: 32
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: backend.cycleBackground()
                    }

                    Button {
                        text: qsTr("Open")
                        flat: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: 32
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: backend.openFileDialog()
                    }

                    Button {
                        text: qsTr("Undo")
                        flat: true
                        enabled: backend.canUndo
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: 32
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: backend.undo()
                    }

                    Button {
                        id: copyBtn
                        objectName: "copyButton"
                        text: qsTr("Copy PNG")
                        highlighted: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: 32
                        leftPadding: 10
                        rightPadding: 10
                        onClicked: backend.copyToClipboard()
                        contentItem: Label {
                            text: copyBtn.text
                            font.pixelSize: 12
                            font.bold: true
                            color: theme.accentForeground
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        text: qsTr("Save")
                        flat: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        Layout.preferredHeight: 32
                        leftPadding: 8
                        rightPadding: 8
                        onClicked: backend.saveFileDialog()
                    }
                }
            }

            // Subtle divider
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: theme.colors.selection || theme.foreground
                opacity: 0.3
            }

            // Error banner when needed
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: backend.errorText !== "" ? 38 : 0
                visible: backend.errorText !== ""
                color: theme.colors.red || "#b91c1c"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 12
                    Label {
                        Layout.fillWidth: true
                        text: backend.errorText
                        color: "white"
                        elide: Text.ElideRight
                        font.pixelSize: 13
                    }
                    Button {
                        text: qsTr("Dismiss")
                        flat: true
                        Material.roundedScale: theme.radius
                        focusPolicy: Qt.NoFocus
                        onClicked: backend.clearError()
                        contentItem: Label {
                            text: qsTr("Dismiss")
                            color: "white"
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }

            // Main canvas viewport
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                SketchCanvas {
                    id: canvas
                    objectName: "canvas"
                    anchors.fill: parent
                    controller: backend
                }

                // Subtle bottom-right status pill
                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: 16
                    radius: Math.min(6, theme.radius > 0 ? theme.radius : 4)
                    color: theme.colors.lighter_background || theme.background
                    border.color: theme.colors.selection || theme.foreground
                    border.width: 1
                    implicitWidth: statusLabel.implicitWidth + 20
                    implicitHeight: statusLabel.implicitHeight + 10
                    opacity: 0.92

                    Label {
                        id: statusLabel
                        objectName: "statusLabel"
                        anchors.centerIn: parent
                        font.pixelSize: 12
                        color: theme.foreground
                        text: backend.loading
                            ? qsTr("Rendering PDF…")
                            : (backend.statusText !== ""
                                ? backend.statusText
                                : qsTr("%Ln strokes", "", backend.strokeCount) + " · " + backend.canvasWidth + "×" + backend.canvasHeight)
                    }
                }
            }
        }
    }

    // Shortcut overlay
    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "1 – 5", action: qsTr("Pen, Highlight, Arrow, Box, Eraser") },
                    { keys: "Space / Ctrl+C", action: qsTr("Copy PNG to clipboard") },
                    { keys: "Ctrl+S", action: qsTr("Save PNG") },
                    { keys: "O", action: qsTr("Open image or PDF") },
                    { keys: "Ctrl+V", action: qsTr("Paste image from clipboard") },
                    { keys: "N", action: qsTr("New blank canvas") },
                    { keys: "B", action: qsTr("Cycle blank canvas background") },
                    { keys: "[ / ]", action: qsTr("Previous / next PDF page") },
                    { keys: "Ctrl+Z / Ctrl+Shift+Z", action: qsTr("Undo / redo") },
                    { keys: "Ctrl+K", action: qsTr("Clear current page") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 150
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }

    // Unsaved-changes confirmation dialog
    Dialog {
        id: quitDialog
        objectName: "quitDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Discard annotations?")
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        standardButtons: Dialog.Discard | Dialog.Cancel

        onDiscarded: {
            win.allowClose = true
            Qt.quit()
        }

        ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                Layout.preferredWidth: 320
                wrapMode: Text.Wrap
                text: qsTr("You have unsaved annotations. Copy or save before quitting, or discard them.")
            }
        }
    }
}
