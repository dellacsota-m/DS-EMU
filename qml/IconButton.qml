import QtQuick
import QtQuick.Controls.Basic
import GlassDS

Item {
    id: b
    property string icon
    property string tip
    property string label: ""
    property bool active: false
    property bool filled: false
    signal clicked()
    signal wheel(int delta)
    width: 46
    height: 46

    Rectangle {
        anchors.fill: parent
        radius: Math.max(6, Theme.radius * 0.6)
        color: b.active ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.26)
                        : (ma.pressed ? Qt.rgba(1, 1, 1, 0.20) : (ma.containsMouse ? Qt.rgba(1, 1, 1, 0.12) : "transparent"))
        border.color: b.active ? Theme.accent : "transparent"
        border.width: 1
    }
    Icon {
        anchors.horizontalCenter: parent.horizontalCenter
        y: b.label !== "" ? 7 : (parent.height - height) / 2
        path: b.icon
        filled: b.filled
        color: b.active ? Theme.accent : Theme.text
    }
    Text {
        visible: b.label !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height - 16
        text: b.label
        font.pixelSize: 10
        font.bold: true
        color: b.active ? Theme.accent : Theme.textDim
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: b.clicked()
        onWheel: function (w) { b.wheel(w.angleDelta.y) }
    }
    ToolTip.visible: ma.containsMouse && b.tip !== ""
    ToolTip.text: b.tip
    ToolTip.delay: 450
}
