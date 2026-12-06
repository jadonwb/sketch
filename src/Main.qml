import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sketch 1.0

ApplicationWindow {
    id: win
    width: 1180
    height: 780
    minimumWidth: 760
    minimumHeight: 500
    visible: true
    title: backend.documentName !== "" ? qsTr("%1 — Sketch").arg(backend.documentName) : "Sketch"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool helpVisible: false
    readonly property bool dialogOpen: helpVisible || quitDialog.opened
    property bool allowClose: false

    // Subtle Omarchy chrome surface and hairline border derived live from the active theme.
    readonly property color chromeBg: theme.light
        ? Qt.darker(theme.background, 1.04)
        : Qt.lighter(theme.background, 1.16)
    readonly property color hairline: Qt.alpha(theme.foreground, theme.light ? 0.14 : 0.12)

    readonly property var icons: ({
        pen: "M16.5 3.5 L20.5 7.5 L8 20 L3 21 L4 16 Z",
        highlight: "M15 4 L20 9 L10 19 L5 19 L5 14 Z M3 21 L21 21",
        arrow: "M5 19 L19 5 M11 5 L19 5 L19 13",
        box: "M4 5 H20 V19 H4 Z",
        eraser: "M7 20 H20 M4 14 L13 5 L20 12 L12 20 L7 20 Z",
        flip: "M4 8 H16 V19 H4 Z M13 4 L17 4 L20 7 L20 15",
        blank: "M6 3 H14 L19 8 V21 H6 Z M14 3 V8 H19",
        open: "M3 7 H10 L12 9 H21 V19 H3 Z",
        undo: "M9 14 L4 9 L9 4 M4 9 H15 A5 5 0 0 1 15 19 H12",
        copy: "M9 9 H19 V20 H9 Z M5 15 H4 V4 H15 V5",
        save: "M5 4 H17 L20 7 V20 H5 Z M8 4 V10 H15 V4 M8 20 V14 H16 V20"
    })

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

    // Shortcuts aligned with Omasnap, Signed, and Folio
    Shortcut { sequence: "?"; enabled: !quitDialog.opened; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Escape"; enabled: win.helpVisible; onActivated: win.helpVisible = false }
    Shortcut { sequence: "Q"; enabled: !win.dialogOpen; onActivated: win.requestQuit() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.requestQuit() }

    // Tools (Omasnap-style letter mnemonics)
    Shortcut { sequence: "F"; enabled: !win.dialogOpen; onActivated: backend.tool = 0 }
    Shortcut { sequence: "P"; enabled: !win.dialogOpen; onActivated: backend.tool = 0 }
    Shortcut { sequence: "H"; enabled: !win.dialogOpen; onActivated: backend.tool = 1 }
    Shortcut { sequence: "A"; enabled: !win.dialogOpen; onActivated: backend.tool = 2 }
    Shortcut { sequence: "R"; enabled: !win.dialogOpen; onActivated: backend.tool = 3 }
    Shortcut { sequence: "E"; enabled: !win.dialogOpen; onActivated: backend.tool = 4 }

    // Colors 1-7 (Omasnap-style number palette)
    Shortcut { sequence: "1"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 0 }
    Shortcut { sequence: "2"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 1 }
    Shortcut { sequence: "3"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 2 }
    Shortcut { sequence: "4"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 3 }
    Shortcut { sequence: "5"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 4 }
    Shortcut { sequence: "6"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 5 }
    Shortcut { sequence: "7"; enabled: !win.dialogOpen; onActivated: backend.colorIndex = 6 }

    // Stroke size (Signed-style [ / ])
    Shortcut { sequence: "["; enabled: !win.dialogOpen; onActivated: backend.smallerStroke() }
    Shortcut { sequence: "]"; enabled: !win.dialogOpen; onActivated: backend.largerStroke() }

    // Canvas & document actions
    Shortcut { sequence: "B"; enabled: !win.dialogOpen && !backend.hasDocument; onActivated: backend.cycleBackground() }
    Shortcut { sequence: "O"; enabled: !win.dialogOpen; onActivated: backend.toggleOrientation() }
    Shortcut { sequences: [StandardKey.Open]; enabled: !win.dialogOpen; onActivated: backend.openFileDialog() }
    Shortcut { sequences: [StandardKey.New]; enabled: !win.dialogOpen; onActivated: backend.newBlank() }
    Shortcut { sequences: ["PgUp", "Left"]; enabled: !win.dialogOpen && backend.isPdf; onActivated: backend.prevPage() }
    Shortcut { sequences: ["PgDown", "Right"]; enabled: !win.dialogOpen && backend.isPdf; onActivated: backend.nextPage() }

    // Edit & export
    Shortcut { sequences: [StandardKey.Undo]; enabled: !win.dialogOpen; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; enabled: !win.dialogOpen; onActivated: backend.redo() }
    Shortcut { sequence: "Ctrl+K"; enabled: !win.dialogOpen; onActivated: backend.clearPage() }
    Shortcut { sequence: "Space"; enabled: !win.dialogOpen; onActivated: backend.copyToClipboard() }
    Shortcut { sequences: [StandardKey.Copy]; enabled: !win.dialogOpen; onActivated: backend.copyToClipboard() }
    Shortcut { sequences: [StandardKey.Paste]; enabled: !win.dialogOpen; onActivated: backend.pasteImage() }
    Shortcut { sequences: [StandardKey.Save]; enabled: !win.dialogOpen; onActivated: backend.saveFileDialog() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // Top bar (50px, document & export controls — matching Signed)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                color: win.chromeBg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 12
                    spacing: 6

                    Label {
                        text: backend.documentName !== "" ? backend.documentName : "Sketch"
                        color: theme.foreground
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        elide: Text.ElideMiddle
                        Layout.maximumWidth: 260
                    }

                    Rectangle {
                        visible: backend.unsaved
                        Layout.preferredWidth: 7
                        Layout.preferredHeight: 7
                        radius: 4
                        color: theme.accent
                    }

                    Item { Layout.fillWidth: true }

                    // PDF page pager
                    Row {
                        visible: backend.isPdf
                        spacing: 4

                        BarButton {
                            text: "‹"
                            compact: true
                            enabled: backend.currentPage > 1
                            onClicked: backend.prevPage()
                        }
                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("%1/%2").arg(backend.currentPage).arg(backend.pageCount)
                            font.pixelSize: 12
                            font.family: "monospace"
                            color: theme.foreground
                        }
                        BarButton {
                            text: "›"
                            compact: true
                            enabled: backend.currentPage < backend.pageCount
                            onClicked: backend.nextPage()
                        }
                    }

                    // Background cycle (blank canvas only)
                    BarButton {
                        visible: !backend.hasDocument
                        text: backend.backgroundMode === 0 ? qsTr("Paper")
                            : (backend.backgroundMode === 1 ? qsTr("Grid") : qsTr("Dark"))
                        key: "B"
                        compact: true
                        onClicked: backend.cycleBackground()
                    }

                    // Flip Portrait / Landscape
                    BarButton {
                        objectName: "flipButton"
                        text: backend.portrait ? qsTr("Portrait") : qsTr("Landscape")
                        icon: win.icons.flip
                        key: "O"
                        compact: true
                        onClicked: backend.toggleOrientation()
                    }

                    // Reset back to blank canvas
                    BarButton {
                        objectName: "blankButton"
                        text: qsTr("Blank")
                        icon: win.icons.blank
                        compact: true
                        onClicked: backend.newBlank()
                    }

                    BarButton {
                        objectName: "openButton"
                        text: qsTr("Open")
                        icon: win.icons.open
                        compact: true
                        onClicked: backend.openFileDialog()
                    }

                    BarButton {
                        text: qsTr("Save")
                        icon: win.icons.save
                        compact: true
                        onClicked: backend.saveFileDialog()
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 22
                        Layout.leftMargin: 2
                        Layout.rightMargin: 2
                        color: win.hairline
                    }

                    BarButton {
                        id: copyBtn
                        objectName: "copyButton"
                        text: qsTr("Copy PNG")
                        icon: win.icons.copy
                        primary: true
                        compact: true
                        onClicked: backend.copyToClipboard()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.hairline
            }

            // Secondary centered tool strip (drawing tools, palette, stroke size)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 44
                color: win.chromeBg

                RowLayout {
                    anchors.centerIn: parent
                    spacing: 4

                    BarButton {
                        objectName: "tool-0"
                        text: qsTr("Pen")
                        icon: win.icons.pen
                        key: "F"
                        compact: true
                        active: backend.tool === 0
                        onClicked: backend.tool = 0
                    }
                    BarButton {
                        objectName: "tool-1"
                        text: qsTr("Highlight")
                        icon: win.icons.highlight
                        key: "H"
                        compact: true
                        active: backend.tool === 1
                        onClicked: backend.tool = 1
                    }
                    BarButton {
                        objectName: "tool-2"
                        text: qsTr("Arrow")
                        icon: win.icons.arrow
                        key: "A"
                        compact: true
                        active: backend.tool === 2
                        onClicked: backend.tool = 2
                    }
                    BarButton {
                        objectName: "tool-3"
                        text: qsTr("Box")
                        icon: win.icons.box
                        key: "R"
                        compact: true
                        active: backend.tool === 3
                        onClicked: backend.tool = 3
                    }
                    BarButton {
                        objectName: "tool-4"
                        text: qsTr("Eraser")
                        icon: win.icons.eraser
                        key: "E"
                        compact: true
                        active: backend.tool === 4
                        onClicked: backend.tool = 4
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 20
                        Layout.leftMargin: 6
                        Layout.rightMargin: 6
                        color: win.hairline
                    }

                    // Color dots (1-7)
                    Repeater {
                        model: backend.palette
                        delegate: Item {
                            required property int index
                            required property string modelData
                            objectName: "color-" + index
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22

                            Rectangle {
                                anchors.centerIn: parent
                                width: backend.colorIndex === index ? 20 : 15
                                height: width
                                radius: width / 2
                                color: modelData
                                border.width: backend.colorIndex === index ? 2 : 1
                                border.color: backend.colorIndex === index
                                    ? theme.accent
                                    : Qt.alpha(theme.foreground, 0.25)
                            }
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.colorIndex = index }
                        }
                    }

                    Rectangle {
                        Layout.preferredWidth: 1
                        Layout.preferredHeight: 20
                        Layout.leftMargin: 6
                        Layout.rightMargin: 6
                        color: win.hairline
                    }

                    // Stroke size selector
                    Repeater {
                        model: [
                            { idx: 0, label: "S" },
                            { idx: 1, label: "M" },
                            { idx: 2, label: "L" },
                            { idx: 3, label: "XL" }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            objectName: "size-" + modelData.idx
                            Layout.preferredWidth: 26
                            Layout.preferredHeight: 26
                            radius: Math.min(4, theme.radius > 0 ? theme.radius : 3)
                            color: backend.sizeIndex === modelData.idx
                                ? Qt.alpha(theme.accent, theme.light ? 0.16 : 0.22)
                                : (szHover.hovered ? Qt.alpha(theme.foreground, 0.08) : "transparent")
                            border.width: backend.sizeIndex === modelData.idx ? 1 : 0
                            border.color: Qt.alpha(theme.accent, 0.7)

                            Label {
                                anchors.centerIn: parent
                                text: modelData.label
                                font.pixelSize: 11
                                font.bold: backend.sizeIndex === modelData.idx
                                color: backend.sizeIndex === modelData.idx ? theme.accent : theme.foreground
                            }
                            HoverHandler { id: szHover; cursorShape: Qt.PointingHandCursor }
                            TapHandler { onTapped: backend.sizeIndex = modelData.idx }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.hairline
            }

            // Error banner
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: backend.errorText !== "" ? 36 : 0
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
                    BarButton {
                        text: qsTr("Dismiss")
                        compact: true
                        onClicked: backend.clearError()
                    }
                }
            }

            // Canvas stage with drag-and-drop support
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                SketchCanvas {
                    id: canvas
                    objectName: "canvas"
                    anchors.fill: parent
                    controller: backend
                }

                // Drag-and-drop overlay (like Signed)
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 16
                    visible: dropArea.containsDrag
                    color: Qt.alpha(theme.background, 0.84)
                    border.width: 2
                    border.color: theme.accent
                    radius: Math.max(6, theme.radius)

                    Label {
                        anchors.centerIn: parent
                        text: qsTr("Drop image or PDF to annotate")
                        color: theme.foreground
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                    }
                }

                DropArea {
                    id: dropArea
                    anchors.fill: parent
                    onEntered: function(drag) {
                        drag.accepted = drag.hasUrls
                    }
                    onDropped: function(drop) {
                        if (!drop.hasUrls || drop.urls.length === 0)
                            return
                        const path = drop.urls[0].toString().replace(/^file:\/\//, "")
                        if (path !== "")
                            backend.openFile(decodeURIComponent(path))
                    }
                }
            }

            // Bottom 30px Omarchy status bar (matching Signed & Folio)
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: win.hairline
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                color: win.chromeBg

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 10
                    spacing: 12

                    Label {
                        objectName: "statusLabel"
                        font.pixelSize: 12
                        color: Qt.alpha(theme.foreground, 0.72)
                        text: {
                            let parts = []
                            if (backend.isPdf)
                                parts.push(qsTr("Page %1 of %2").arg(backend.currentPage).arg(backend.pageCount))
                            else if (backend.hasDocument)
                                parts.push(backend.documentName)
                            else
                                parts.push(backend.portrait ? qsTr("Portrait") : qsTr("Landscape"))
                            parts.push(backend.canvasWidth + "×" + backend.canvasHeight)
                            parts.push(qsTr("%Ln strokes", "", backend.strokeCount))
                            if (backend.unsaved)
                                parts.push(qsTr("unsaved"))
                            return parts.join(" · ")
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        font.pixelSize: 12
                        color: backend.loading ? theme.foreground : theme.accent
                        text: backend.loading ? qsTr("Rendering PDF…") : backend.statusText
                    }

                    // Bottom-right [?] shortcut button (matching Signed)
                    Rectangle {
                        objectName: "helpButton"
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        radius: Math.min(5, theme.radius > 0 ? theme.radius : 4)
                        color: helpHover.hovered ? Qt.alpha(theme.foreground, 0.1) : "transparent"
                        border.width: 1
                        border.color: win.hairline

                        Label {
                            anchors.centerIn: parent
                            text: "?"
                            font.pixelSize: 12
                            font.family: "monospace"
                            color: helpHover.hovered ? theme.foreground : Qt.alpha(theme.foreground, 0.65)
                        }
                        HoverHandler { id: helpHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: win.helpVisible = !win.helpVisible }
                    }
                }
            }
        }
    }

    // Grouped keyboard shortcuts overlay
    HelpOverlay {
        id: help
        objectName: "help"
        anchors.fill: parent
        visible: win.helpVisible
        onDismissed: win.helpVisible = false
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        groups: [
            {
                title: qsTr("Tools"),
                items: [
                    { action: qsTr("Pen"), keys: "F" },
                    { action: qsTr("Highlight"), keys: "H" },
                    { action: qsTr("Arrow"), keys: "A" },
                    { action: qsTr("Box"), keys: "R" },
                    { action: qsTr("Eraser"), keys: "E" },
                    { action: qsTr("Color swatch"), keys: "1–7" },
                    { action: qsTr("Smaller / larger stroke"), keys: "[ / ]" }
                ]
            },
            {
                title: qsTr("Canvas & Document"),
                items: [
                    { action: qsTr("Open image or PDF"), keys: "Ctrl+O" },
                    { action: qsTr("Paste image from clipboard"), keys: "Ctrl+V" },
                    { action: qsTr("Reset to blank canvas"), keys: "Ctrl+N" },
                    { action: qsTr("Flip portrait / landscape"), keys: "O" },
                    { action: qsTr("Cycle blank background"), keys: "B" },
                    { action: qsTr("Previous / next PDF page"), keys: "PgUp / PgDn" }
                ]
            },
            {
                title: qsTr("Edit & Export"),
                items: [
                    { action: qsTr("Copy PNG to clipboard"), keys: "Space / Ctrl+C" },
                    { action: qsTr("Save PNG"), keys: "Ctrl+S" },
                    { action: qsTr("Undo"), keys: "Ctrl+Z" },
                    { action: qsTr("Redo"), keys: "Ctrl+Shift+Z" },
                    { action: qsTr("Clear current page"), keys: "Ctrl+K" },
                    { action: qsTr("Show shortcuts"), keys: "?" },
                    { action: qsTr("Quit"), keys: "Q" }
                ]
            }
        ]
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
            border.color: win.hairline
            radius: Math.max(6, theme.radius)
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
