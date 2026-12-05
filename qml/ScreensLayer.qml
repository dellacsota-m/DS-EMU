import QtQuick
import GlassDS

// Zone de jeu : deux écrans libres (position + taille), présélections, « Remplir »,
// mémorisation. Les positions sont stockées en proportions de la zone.
Item {
    id: root
    property bool editMode: false
    property bool swapped: false
    property int presetIndex: 0
    property bool initialized: false
    property int zCounter: 2
    readonly property real ar: 256 / 192
    readonly property var presetNames: ["Classique", "Côte à côte", "Haut dominant", "Hybride", "Bas incrusté"]
    property alias topSurface: topPanel.surface
    signal toast(string text)

    // Mode cinéma : l'écran du haut occupe toute la zone, celui du bas est masqué (et inactif).
    // Déclenché à la main (bouton / F7) ou automatiquement quand une cinématique est détectée.
    property bool manualCinema: false
    readonly property bool cinemaActive: !editMode && (manualCinema || (Prefs.autoCinema && Emulator.cinematic))
    property bool animate: false
    readonly property rect cinemaRect: {
        var w = Math.min(width, height * ar), h = w / ar
        return Qt.rect((width - w) / 2, (height - h) / 2, w, h)
    }
    onCinemaActiveChanged: { animate = true; animTimer.restart() }
    Timer { id: animTimer; interval: 420; onTriggered: root.animate = false }

    property var model: ({ top: { cx: 0.5, cy: 0.25, wf: 0.5, hf: 0.5 }, bottom: { cx: 0.5, cy: 0.75, wf: 0.5, hf: 0.5 } })

    // ---------------------------------------------------------------- géométrie
    function pxRect(s) {
        var w = s.wf * width
        var h = Prefs.lockRatio ? w / ar : s.hf * height
        return Qt.rect(s.cx * width - w / 2, s.cy * height - h / 2, w, h)
    }
    function toModel(r) {
        return { cx: (r.x + r.width / 2) / width, cy: (r.y + r.height / 2) / height,
                 wf: r.width / width, hf: r.height / height }
    }
    function setRects(rt, rb) {
        model = { top: toModel(rt), bottom: toModel(rb) }
        saveLater()
    }

    function presetRects(i) {
        var W = width, H = height, w, h, wb, hb, x, y
        if (i === 1) {                                   // côte à côte
            w = Math.min(W / 2, H * ar); h = w / ar
            x = (W - 2 * w) / 2; y = (H - h) / 2
            return [Qt.rect(x, y, w, h), Qt.rect(x + w, y, w, h)]
        }
        if (i === 2) {                                   // haut dominant (vertical)
            w = Math.min(W, H * ar / 1.62); h = w / ar; wb = 0.62 * w; hb = wb / ar
            y = (H - h - hb) / 2
            return [Qt.rect((W - w) / 2, y, w, h), Qt.rect((W - wb) / 2, y + h, wb, hb)]
        }
        if (i === 3) {                                   // hybride : grand à gauche, petit à droite
            w = Math.min(W / 1.55, H * ar); h = w / ar; wb = 0.55 * w; hb = wb / ar
            x = (W - w - wb) / 2
            return [Qt.rect(x, (H - h) / 2, w, h), Qt.rect(x + w, (H - hb) / 2, wb, hb)]
        }
        if (i === 4) {                                   // bas incrusté dans le coin du haut
            w = Math.min(W, H * ar); h = w / ar; wb = 0.34 * w; hb = wb / ar
            x = (W - w) / 2; y = (H - h) / 2
            return [Qt.rect(x, y, w, h), Qt.rect(x + w - wb - 8, y + h - hb - 8, wb, hb)]
        }
        w = Math.min(W, H * ar / 2); h = w / ar                // classique : 2 écrans égaux empilés
        x = (W - w) / 2; y = (H - 2 * h) / 2
        return [Qt.rect(x, y, w, h), Qt.rect(x, y + h, w, h)]
    }
    function applyPreset(i, announce) {
        if (width < 50 || height < 50) return
        presetIndex = i
        var r = presetRects(i)
        setRects(r[0], r[1])
        if (announce) toast("Disposition : " + presetNames[i])
    }
    function nextPreset() { applyPreset((presetIndex < 0 ? 0 : presetIndex + 1) % presetNames.length, true) }

    // Agrandit l'ensemble (en gardant la disposition) pour occuper toute la zone
    function fitToArea() {
        if (!initialized || width < 50 || height < 50) return
        var a = pxRect(model.top), b = pxRect(model.bottom)
        var l = Math.min(a.x, b.x), t = Math.min(a.y, b.y)
        var r = Math.max(a.x + a.width, b.x + b.width), bt = Math.max(a.y + a.height, b.y + b.height)
        var bw = r - l, bh = bt - t
        if (bw <= 1 || bh <= 1) return
        var s = Math.min(width / bw, height / bh)
        var ox = (width - bw * s) / 2, oy = (height - bh * s) / 2
        function tr(q) { return Qt.rect(ox + (q.x - l) * s, oy + (q.y - t) * s, q.width * s, q.height * s) }
        setRects(tr(a), tr(b))
    }

    function snapMove(r, o) {
        if (!Prefs.snap) return r
        var th = 12, dx = 0, dy = 0, bx = th + 1, by = th + 1
        var xs = [0, width, o.x, o.x + o.width], ys = [0, height, o.y, o.y + o.height]
        var ex = [r.x, r.x + r.width], ey = [r.y, r.y + r.height]
        for (var i = 0; i < 2; i++)
            for (var j = 0; j < 4; j++) {
                var d1 = xs[j] - ex[i], d2 = ys[j] - ey[i]
                if (Math.abs(d1) <= th && Math.abs(d1) < bx) { bx = Math.abs(d1); dx = d1 }
                if (Math.abs(d2) <= th && Math.abs(d2) < by) { by = Math.abs(d2); dy = d2 }
            }
        return Qt.rect(r.x + dx, r.y + dy, r.width, r.height)
    }
    function applyUser(key, r) {
        // le centre doit rester dans la zone
        var cx = Math.max(0, Math.min(width, r.x + r.width / 2)), cy = Math.max(0, Math.min(height, r.y + r.height / 2))
        r = Qt.rect(cx - r.width / 2, cy - r.height / 2, r.width, r.height)
        var m = { top: model.top, bottom: model.bottom }
        m[key] = toModel(r)
        model = m
        presetIndex = -1
        saveLater()
    }

    // ---------------------------------------------------------------- mémorisation
    function saveLater() { if (initialized) saveTimer.restart() }
    Timer {
        id: saveTimer
        interval: 400
        onTriggered: Prefs.layout = JSON.stringify({ m: root.model, p: root.presetIndex, s: root.swapped })
    }
    function ensureInit() {
        if (initialized || width < 50 || height < 50) return
        initialized = true
        try {
            var o = JSON.parse(Prefs.layout)
            if (o && o.m && o.m.top && o.m.bottom) {
                model = o.m; presetIndex = (o.p === undefined ? -1 : o.p); swapped = !!o.s
                fitTimer.restart()
                return
            }
        } catch (e) {}
        applyPreset(0, false)
    }
    Timer { id: fitTimer; interval: 60; onTriggered: if (Prefs.autoFit && !root.editMode) root.fitToArea() }
    onWidthChanged: { ensureInit(); if (initialized) fitTimer.restart() }
    onHeightChanged: { ensureInit(); if (initialized) fitTimer.restart() }
    onSwappedChanged: saveLater()

    Connections {
        target: Prefs
        function onLockRatioChanged() {
            if (!root.initialized) return
            if (!Prefs.lockRatio) {   // on fige les hauteurs actuelles avant de lever le verrouillage
                var a = { top: root.model.top, bottom: root.model.bottom }
                a.top.hf = (a.top.wf * root.width / root.ar) / root.height
                a.bottom.hf = (a.bottom.wf * root.width / root.ar) / root.height
                root.model = a
            }
            fitTimer.restart()
        }
    }

    // ---------------------------------------------------------------- les deux écrans
    ScreenPanel {
        id: topPanel
        z: 1
        screenIndex: root.swapped ? 1 : 0
        editing: root.editMode
        readonly property bool cinemaMain: screenIndex === 0   // l'écran « du haut » de la DS grandit, l'autre se cache
        readonly property rect r: !root.initialized ? Qt.rect(0, 0, 0, 0)
                                  : (root.cinemaActive && cinemaMain ? root.cinemaRect : root.pxRect(root.model.top))
        x: r.x; y: r.y; width: r.width; height: r.height
        opacity: root.cinemaActive && !cinemaMain ? 0 : 1
        enabled: !(root.cinemaActive && !cinemaMain)
        Behavior on opacity { enabled: root.animate; NumberAnimation { duration: 260 } }
        Behavior on x { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on y { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on width { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on height { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        onRaised: z = ++root.zCounter
        onMoveRect: function (nr) { root.applyUser("top", root.snapMove(nr, root.pxRect(root.model.bottom))) }
        onResizeRect: function (nr) { root.applyUser("top", nr) }
    }
    ScreenPanel {
        id: bottomPanel
        z: 2
        screenIndex: root.swapped ? 0 : 1
        editing: root.editMode
        readonly property bool cinemaMain: screenIndex === 0
        readonly property rect r: !root.initialized ? Qt.rect(0, 0, 0, 0)
                                  : (root.cinemaActive && cinemaMain ? root.cinemaRect : root.pxRect(root.model.bottom))
        x: r.x; y: r.y; width: r.width; height: r.height
        opacity: root.cinemaActive && !cinemaMain ? 0 : 1
        enabled: !(root.cinemaActive && !cinemaMain)
        Behavior on opacity { enabled: root.animate; NumberAnimation { duration: 260 } }
        Behavior on x { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on y { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on width { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        Behavior on height { enabled: root.animate; NumberAnimation { duration: 300; easing.type: Easing.InOutCubic } }
        onRaised: z = ++root.zCounter
        onMoveRect: function (nr) { root.applyUser("bottom", root.snapMove(nr, root.pxRect(root.model.top))) }
        onResizeRect: function (nr) { root.applyUser("bottom", nr) }
    }
}
