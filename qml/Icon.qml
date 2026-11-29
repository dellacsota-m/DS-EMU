import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property string path
    property color color: "white"
    property bool filled: false
    property real size: 22
    width: size
    height: size

    Shape {
        anchors.fill: parent
        layer.enabled: true
        layer.samples: 4
        ShapePath {
            strokeWidth: 1.8
            strokeColor: root.color
            fillColor: root.filled ? root.color : "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            scale: Qt.size(root.size / 24, root.size / 24)
            PathSvg { path: root.path }
        }
    }
}
