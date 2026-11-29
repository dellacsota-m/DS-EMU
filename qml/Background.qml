import QtQuick
import QtQuick.Shapes
import GlassDS

Item {
    id: root
    property Item ambientSource: null

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.bgTop }
            GradientStop { position: 1.0; color: Theme.bgBottom }
        }
    }

    // Style « Aurora » : grandes lueurs colorées qui dérivent lentement
    Repeater {
        model: Theme.aurora ? 3 : 0
        delegate: Shape {
            id: blob
            required property int index
            readonly property color c: Theme.blobs[index] !== undefined ? Theme.blobs[index] : "#ffffff"
            width: root.width * 0.75
            height: width
            x: root.width * (0.05 + 0.3 * index) - width / 2
            y: root.height * (0.2 + 0.25 * index) - height / 2
            ShapePath {
                strokeWidth: -1
                fillGradient: RadialGradient {
                    centerX: blob.width / 2; centerY: blob.height / 2; centerRadius: blob.width / 2
                    focalX: centerX; focalY: centerY
                    GradientStop { position: 0.0; color: Qt.rgba(blob.c.r, blob.c.g, blob.c.b, 0.34) }
                    GradientStop { position: 1.0; color: Qt.rgba(blob.c.r, blob.c.g, blob.c.b, 0.0) }
                }
                startX: 0; startY: 0
                PathLine { x: blob.width; y: 0 }
                PathLine { x: blob.width; y: blob.height }
                PathLine { x: 0; y: blob.height }
                PathLine { x: 0; y: 0 }
            }
            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation { to: blob.x + root.width * 0.18; duration: 16000 + 3000 * blob.index; easing.type: Easing.InOutSine }
                NumberAnimation { to: blob.x - root.width * 0.18; duration: 16000 + 3000 * blob.index; easing.type: Easing.InOutSine }
            }
        }
    }

    Loader {
        anchors.fill: parent
        active: Prefs.ambient && root.ambientSource !== null
        source: "Ambient.qml"
        onLoaded: item.source = Qt.binding(function () { return root.ambientSource })
    }
}
