// Tip - One-line first-use bar above the mic overlay: names the hotkey. Got it counts the dismissal.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import ".."
import "../components/ui" as Ui

Window {
    id: tip

    property var host  // the Overlay window the tip points at
    property rect area  // screen rect the tip must stay inside
    readonly property string shortcut: {
        const profile = settingsBridge.load().hotkeyProfile;
        return profile === "Ctrl+Alt+P" && Qt.platform.os === "osx" ? "Ctrl+Opt+P" : profile;
    }

    readonly property real above: host.y - height - Theme.spacingSm

    width: row.implicitWidth + 2 * Theme.padding
    height: 40
    x: Math.max(area.x, Math.min(area.x + area.width - width, host.x + host.profile.dotX - width / 2))
    y: above >= area.y ? above : host.y + host.height + Theme.spacingSm
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    transientParent: null
    visible: true

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: Theme.background
        border.color: Theme.border
        border.width: 1
    }

    Row {
        id: row

        anchors.centerIn: parent
        spacing: Theme.gap

        Ui.Heading {
            level: 3
            height: 24
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Activate the mic recording")
        }

        Ui.Text {
            height: 24
            muted: true
            verticalAlignment: Text.AlignVCenter
            text: tip.shortcut
        }

        Ui.Button {
            implicitHeight: 24
            leftPadding: Theme.spacingMd
            variant: "primary"
            text: qsTr("Got it")
            onClicked: {
                onboardingBridge.mark_tip_shown();
                tip.close();
            }
        }
    }
}
