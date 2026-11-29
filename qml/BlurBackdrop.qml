import QtQuick
import QtQuick.Effects

// Flou « verre dépoli » de ce qui se trouve derrière le panneau.
// region : zone du panneau, dans le repère de « source ».
Item {
    id: root
    property Item source
    property rect region: Qt.rect(0, 0, width, height)
    property real radius: 16

    ShaderEffectSource {
        id: snap
        anchors.fill: parent
        sourceItem: root.source
        sourceRect: root.region
        live: true
        smooth: true
        visible: false
    }
    Item {
        id: mask
        anchors.fill: parent
        visible: false
        layer.enabled: true
        Rectangle { anchors.fill: parent; radius: root.radius; color: "black" }
    }
    MultiEffect {
        anchors.fill: parent
        source: snap
        blurEnabled: true
        blurMax: 48
        blur: 1.0
        saturation: 0.25
        maskEnabled: true
        maskSource: mask
    }
}
