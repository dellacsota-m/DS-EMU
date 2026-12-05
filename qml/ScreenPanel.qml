import QtQuick
import GlassDS

// Un écran de la DS, positionné par ScreensLayer. En mode modification : déplaçable
// et redimensionnable avec 8 poignées.
Item {
    id: p
    property int screenIndex: 0
    property bool editing: false
    property alias surface: surfaceItem
    signal moveRect(rect r)
    signal resizeRect(rect r)
    signal raised()

    readonly property real ar: 256 / 192
    readonly property real minW: 96

    // Filtre « HD » (4K) : l'écran est rendu à sa taille d'origine puis rééchantillonné par un shader
    // (bicubique + accentuation) à la taille réelle d'affichage. Si le shader échoue, on retombe sur « Lissée ».
    readonly property bool hd: Prefs.filter === 3
    readonly property bool hdOk: hd && hdFx.status === ShaderEffect.Compiled

    ScreenItem {
        id: surfaceItem
        anchors.fill: parent
        screen: p.screenIndex
        filterMode: p.hd ? 1 : Prefs.filter
    }
    ShaderEffectSource {
        id: hdSrc
        sourceItem: p.hd ? surfaceItem : null
        hideSource: p.hdOk
        live: true
        smooth: true
        visible: false
        textureSize: surfaceItem.sourceSize.width > 0 ? surfaceItem.sourceSize : Qt.size(256, 192)
    }
    ShaderEffect {
        id: hdFx
        anchors.fill: parent
        visible: p.hd
        property variant source: hdSrc
        property vector2d texSize: Qt.vector2d(hdSrc.textureSize.width, hdSrc.textureSize.height)
        property real sharpness: 0.35
        fragmentShader: "qrc:/GlassDS/shaders/hd.frag.qsb"
    }

    // Écran tactile (bas) : la souris joue le rôle du stylet
    MouseArea {
        anchors.fill: parent
        enabled: !p.editing && p.screenIndex === 1
        acceptedButtons: Qt.LeftButton
        onPressed: function (m) { Emulator.touch(m.x / width, m.y / height, true) }
        onPositionChanged: function (m) { if (pressed) Emulator.touch(m.x / width, m.y / height, true) }
        onReleased: Emulator.releaseTouch()
        onCanceled: Emulator.releaseTouch()
    }

    function resized(hx, hy, sr, dx, dy) {
        var l = sr.x, t = sr.y, r = sr.x + sr.width, b = sr.y + sr.height
        if (hx < 0) l += dx; else if (hx > 0) r += dx
        if (hy < 0) t += dy; else if (hy > 0) b += dy
        var w = Math.max(minW, r - l), h = Math.max(minW / ar, b - t)
        if (Prefs.lockRatio) {
            if (hx !== 0 && hy !== 0) { var s = Math.max(w, h * ar); w = s; h = s / ar }
            else if (hx !== 0) { h = w / ar }
            else { w = h * ar }
        }
        var nx, ny   // le côté opposé à la poignée reste fixe
        if (hx < 0) nx = sr.x + sr.width - w; else if (hx > 0) nx = sr.x; else nx = sr.x + (sr.width - w) / 2
        if (hy < 0) ny = sr.y + sr.height - h; else if (hy > 0) ny = sr.y; else ny = sr.y + (sr.height - h) / 2
        p.resizeRect(Qt.rect(nx, ny, w, h))
    }

    Item {
        id: editLayer
        anchors.fill: parent
        visible: p.editing

        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.14)
            border.color: Theme.accent
            border.width: 2
        }
        Text {
            anchors.centerIn: parent
            text: p.screenIndex === 0 ? "Écran du haut" : "Écran du bas"
            color: "white"
            font.pixelSize: 15
            font.bold: true
            style: Text.Outline
            styleColor: "#aa000000"
        }
        MouseArea {
            id: dragArea
            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            property point sm
            property rect sr
            onPressed: function (m) {
                p.raised()
                sm = mapToItem(p.parent, m.x, m.y)
                sr = Qt.rect(p.x, p.y, p.width, p.height)
            }
            onPositionChanged: function (m) {
                if (!pressed) return
                var q = mapToItem(p.parent, m.x, m.y)
                p.moveRect(Qt.rect(sr.x + q.x - sm.x, sr.y + q.y - sm.y, sr.width, sr.height))
            }
        }
        Repeater {
            model: [ {hx: -1, hy: -1}, {hx: 0, hy: -1}, {hx: 1, hy: -1}, {hx: -1, hy: 0},
                     {hx: 1, hy: 0}, {hx: -1, hy: 1}, {hx: 0, hy: 1}, {hx: 1, hy: 1} ]
            delegate: Rectangle {
                id: handle
                required property var modelData
                readonly property int hx: modelData.hx
                readonly property int hy: modelData.hy
                width: 16; height: 16; radius: 4
                color: Theme.accent
                border.color: Qt.rgba(1, 1, 1, 0.85)
                border.width: 1
                x: hx < 0 ? -8 : (hx > 0 ? p.width - 8 : p.width / 2 - 8)
                y: hy < 0 ? -8 : (hy > 0 ? p.height - 8 : p.height / 2 - 8)
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -6
                    cursorShape: handle.hx * handle.hy === 0 ? (handle.hx !== 0 ? Qt.SizeHorCursor : Qt.SizeVerCursor)
                                                             : (handle.hx * handle.hy > 0 ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor)
                    property point sm
                    property rect sr
                    onPressed: function (m) {
                        p.raised()
                        sm = mapToItem(p.parent, m.x, m.y)
                        sr = Qt.rect(p.x, p.y, p.width, p.height)
                    }
                    onPositionChanged: function (m) {
                        if (!pressed) return
                        var q = mapToItem(p.parent, m.x, m.y)
                        p.resized(handle.hx, handle.hy, sr, q.x - sm.x, q.y - sm.y)
                    }
                }
            }
        }
    }
}
