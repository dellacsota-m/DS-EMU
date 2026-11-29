import QtQuick
import GlassDS

Rectangle {
    id: t
    function show(msg) {
        label.text = msg
        opacity = 1
        hideTimer.restart()
    }
    opacity: 0
    visible: opacity > 0
    width: label.implicitWidth + 40
    height: 40
    radius: Theme.radius
    color: Theme.glassStrong
    border.color: Theme.border
    border.width: 1
    Behavior on opacity { NumberAnimation { duration: 180 } }
    Text {
        id: label
        anchors.centerIn: parent
        color: Theme.text
        font.pixelSize: 14
    }
    Timer { id: hideTimer; interval: 2400; onTriggered: t.opacity = 0 }
}
