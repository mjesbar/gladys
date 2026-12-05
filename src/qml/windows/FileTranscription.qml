// FileTranscription - Frameless window on the overlay screen: 80% height, 40% width, right edge with
// a 16 px margin, vertically centered. Picks an audio file, transcribes it chunk by chunk and shows
// each formatted chunk as it lands.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Controls.Basic
import ".."
import "../components/ui" as Ui

Window {
    id: win

    readonly property var file: fileTranscriber.state
    readonly property bool loaded: file.name !== ""
    readonly property real progress: file.chunks > 0 ? file.done / file.chunks : 0

    title: qsTr("File transcription")
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint
    transientParent: null
    visible: false

    // Recomputed on every open, from the screen the window was assigned.
    function open() {
        win.width = Math.round(Screen.width * 0.4);
        win.height = Math.round(Screen.height * 0.8);
        win.x = Screen.virtualX + Screen.width - win.width - Theme.spacingLg;
        win.y = Screen.virtualY + Math.round((Screen.height - win.height) / 2);
        win.show();
        win.raise();
        win.requestActivate();
    }

    function formatSize(bytes) {
        return bytes >= 1048576 ? (bytes / 1048576).toFixed(1) + " MB" : Math.round(bytes / 1024) + " KB";
    }

    function formatDuration(ms) {
        const total = Math.round(ms / 1000);
        const h = Math.floor(total / 3600);
        const m = Math.floor((total % 3600) / 60);
        const pad = n => String(n).padStart(2, "0");
        return (h > 0 ? h + ":" + pad(m) : m) + ":" + pad(total % 60);
    }

    Connections {
        target: fileTranscriber

        function onTranscriptReset() {
            chunks.clear();
        }
        function onChunkDone(text) {
            chunks.append({ chunk: text });
            transcript.positionViewAtEnd();
        }
    }

    ListModel {
        id: chunks
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusLg
        color: Theme.background
    }

    Ui.TitleBar {
        id: titleBar

        width: parent.width
        window: win
        title: win.title
    }

    Column {
        id: header

        anchors.top: titleBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Theme.spacingXxl
        spacing: Theme.spacingLg

        Ui.Button {
            text: qsTr("Select file")
            enabled: !win.file.busy
            onClicked: fileTranscriber.pick()
        }

        // Name and details on the left; the transcribe button on the right, doubled in size.
        Item {
            width: parent.width
            height: transcribe.height

            Column {
                anchors.left: parent.left
                anchors.right: transcribe.left
                anchors.rightMargin: Theme.spacingLg
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.spacingXs

                Ui.Text {
                    visible: !win.loaded
                    muted: true
                    text: qsTr("No file selected")
                }
                Ui.Text {
                    visible: win.loaded
                    text: win.file.name
                }
                Ui.Text {
                    visible: win.loaded
                    muted: true
                    text: qsTr("Size: %1").arg(win.formatSize(win.file.size))
                }
                Ui.Text {
                    visible: win.loaded
                    muted: true
                    text: qsTr("Duration: %1").arg(win.formatDuration(win.file.durationMs))
                }
            }

            Item {
                id: transcribe

                anchors.right: parent.right
                width: 80
                height: 80

                Ui.Button {
                    variant: "icon"
                    iconSource: "qrc:/icons/file-pen-line.svg"
                    enabled: win.loaded && !win.file.busy
                    onClicked: fileTranscriber.start()
                    scale: 2
                    transformOrigin: Item.TopLeft
                }
            }
        }

        Column {
            width: parent.width
            spacing: Theme.spacingXs
            visible: win.file.busy || win.file.done > 0

            Rectangle {
                width: parent.width
                height: 6
                radius: 3
                color: Theme.surface

                Rectangle {
                    width: parent.width * win.progress
                    height: parent.height
                    radius: parent.radius
                    color: Theme.accent

                    Behavior on width {
                        NumberAnimation {
                            duration: Theme.durationBase
                        }
                    }
                }
            }
            Ui.Text {
                muted: true
                text: qsTr("%1 / %2 chunks").arg(win.file.done).arg(win.file.chunks)
            }
        }

        Ui.Text {
            width: parent.width
            visible: win.file.output !== ""
            muted: true
            text: qsTr("Saved: %1").arg(win.file.output)
        }

        Ui.Text {
            width: parent.width
            visible: win.file.error !== ""
            color: Theme.danger
            text: win.file.error
        }
    }

    // Formatted chunks, appended in order. Each one rises in on append, 250 ms at most.
    ListView {
        id: transcript

        anchors.top: header.bottom
        anchors.topMargin: Theme.spacingLg
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.spacingXxl
        anchors.left: parent.left
        anchors.leftMargin: Theme.spacingXxl
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacingXxl
        clip: true
        model: chunks
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {}

        delegate: Item {
            id: row

            required property string chunk

            width: ListView.view.width
            height: label.implicitHeight
            opacity: 0
            scale: 0.98
            transform: Translate {
                id: rise

                y: 12
            }
            Component.onCompleted: enter.start()

            ParallelAnimation {
                id: enter

                NumberAnimation {
                    target: row
                    property: "opacity"
                    to: 1
                    duration: 250
                }
                NumberAnimation {
                    target: row
                    property: "scale"
                    to: 1
                    duration: 250
                }
                NumberAnimation {
                    target: rise
                    property: "y"
                    to: 0
                    duration: 250
                }
            }

            Ui.Text {
                id: label

                width: parent.width
                text: row.chunk
            }
        }
    }

    // Window hairline: same 1px border as the Settings window.
    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusLg
        color: "transparent"
        border.color: Theme.border
        border.width: 1
        z: 2
    }
}
