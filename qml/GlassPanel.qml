import QtQuick
import GlassDS

// Panneau en verre : flou de l'arrière-plan (si disponible) + teinte + liseré.
Item {
    id: root
    property Item blurSource: null
    property real radius: Theme.radius
    readonly property bool blurActive: Prefs.blur && blurSource !== null && blurLoader.status === Loader.Ready
    default property alias content: inner.data

    Loader {
        id: blurLoader
        anchors.fill: parent
        active: Prefs.blur && root.blurSource !== null
        source: "BlurBackdrop.qml"
        onLoaded: {
            item.source = Qt.binding(function () { return root.blurSource })
            item.radius = Qt.binding(function () { return root.radius })
            item.region = Qt.binding(function () {
                root.x; root.y; root.width; root.height
                var p = root.mapToItem(root.blurSource, 0, 0)
                return Qt.rect(p.x, p.y, root.width, root.height)
            })
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.blurActive ? Theme.glass : Theme.glassStrong
    }
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.color: Theme.border
        border.width: 1
    }
    Item { id: inner; anchors.fill: parent }
}
