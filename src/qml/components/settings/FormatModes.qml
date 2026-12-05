// FormatModes - Format > Modes: output style, saved on change.

pragma ComponentBehavior: Bound

import QtQuick
import ".."
import "../ui" as Ui

Section {
    title: qsTr("Modes")
    divided: false

    function load(s) {
        styleCombo.currentIndex = Math.max(0, styleCombo.find(s.style));
    }

    Row {
        id: styleRow

        width: parent.width
        spacing: 12

        Ui.Text {
            id: styleLabel

            width: 80
            height: 40
            text: qsTr("Style")
            verticalAlignment: Text.AlignVCenter
        }
        Ui.Select {
            id: styleCombo

            width: styleRow.width - styleLabel.width - styleRow.spacing
            model: settingsBridge.styles
            onActivated: settingsBridge.apply({
                style: currentText
            })
        }
    }
}
