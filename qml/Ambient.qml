import QtQuick
import QtQuick.Effects

// « Ambiance » : version floue et agrandie de l'écran du haut qui remplit tout le fond,
// pour que les zones autour des écrans ne soient jamais vides ni noires.
Item {
    id: root
    property Item source
    ShaderEffectSource {
        id: snap
        anchors.fill: parent
        sourceItem: root.source
        textureSize: Qt.size(96, 72)
        live: true
        smooth: true
        visible: false
    }
    MultiEffect {
        anchors.fill: parent
        source: snap
        blurEnabled: true
        blurMax: 40
        blur: 1.0
        saturation: 0.3
        brightness: -0.12
        opacity: 0.8
    }
}
