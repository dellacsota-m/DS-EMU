import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Window
import GlassDS

ApplicationWindow {
    id: win
    visible: true
    width: 1280
    height: 820
    minimumWidth: 640
    minimumHeight: 440
    title: Emulator.romName !== "" ? Emulator.romName + " — GlassDS" : "GlassDS"
    color: Theme.bgBottom

    property bool editMode: false
    property bool barPinned: true
    readonly property bool isFull: visibility === Window.FullScreen
    // En plein écran la barre flotte et se range sur le bord gauche ; sinon elle réserve sa place.
    readonly property bool barReserves: barPinned && !isFull
    readonly property bool barShown: barPinned && (!isFull || edgeArea.containsMouse || barHover.hovered || settings.visible)

    readonly property var speeds: [1, 1.5, 2, 4]

    function toggleFullscreen() { visibility = isFull ? Window.Windowed : Window.FullScreen }
    function say(msg) { toast.show(msg) }

    function doAction(name) {
        switch (name) {
        case "open": openDialog(); break
        case "save": Emulator.quickSave(); break
        case "load": Emulator.quickLoad(); break
        case "pause": Emulator.paused = !Emulator.paused; say(Emulator.paused ? "Pause" : "Reprise"); break
        case "speed":
            var i = speeds.indexOf(Emulator.speed)
            Emulator.speed = speeds[(i + 1) % speeds.length]
            say("Vitesse x" + String(Emulator.speed).replace(".", ","))
            break
        case "mute": Emulator.muted = !Emulator.muted; say(Emulator.muted ? "Son coupé" : "Son activé"); break
        case "swap": screens.swapped = !screens.swapped; say("Écrans échangés"); break
        case "layout": screens.nextPreset(); break
        case "fit": screens.fitToArea(); say("Écrans agrandis au maximum"); break
        case "cinema":
            screens.manualCinema = !screens.manualCinema
            say(screens.manualCinema ? "Mode cinéma" : "Mode cinéma désactivé")
            break
        case "edit":
            editMode = !editMode
            say(editMode ? "Modification des écrans : glisse pour déplacer, poignées pour redimensionner" : "Modification terminée")
            break
        case "fullscreen": toggleFullscreen(); break
        case "settings": settings.open(); break
        }
        keysItem.forceActiveFocus()
    }
    function openDialog() {
        if (Prefs.lastDir !== "") fileDialog.currentFolder = Prefs.lastDir
        fileDialog.open()
    }

    // ------------------------------------------------------------ contenu (ce qui est flouté par le verre)
    Item {
        id: content
        anchors.fill: parent

        Background {
            anchors.fill: parent
            ambientSource: screens.topSurface
        }
        ScreensLayer {
            id: screens
            x: win.barReserves ? bar.width + 24 : 0
            width: parent.width - x
            height: parent.height
            editMode: win.editMode
            onToast: function (t) { win.say(t) }
            Behavior on x { enabled: false }
        }
    }

    // ------------------------------------------------------------ invite quand aucun jeu n'est lancé
    GlassPanel {
        id: welcome
        visible: !Emulator.running
        blurSource: content
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: win.barReserves ? (bar.width + 24) / 2 : 0
        width: Math.min(460, win.width - 160)
        height: welcomeCol.height + 48
        Column {
            id: welcomeCol
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 10
            Text { text: "GlassDS"; color: Theme.text; font.pixelSize: 30; font.bold: true; anchors.horizontalCenter: parent.horizontalCenter }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                   text: "Glisse une ROM Nintendo DS ici, ou clique sur le dossier dans la barre (Ctrl+O)."
                   color: Theme.text; font.pixelSize: 15 }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                   text: Emulator.coreStatus; color: Theme.textDim; font.pixelSize: 12 }
        }
    }

    // ------------------------------------------------------------ barre latérale
    SideBar {
        id: bar
        blurSource: content
        y: 12
        height: win.height - 24
        x: win.barShown ? 12 : -width - 24
        editMode: win.editMode
        presetIndex: screens.presetIndex
        cinema: screens.cinemaActive
        Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        HoverHandler { id: barHover }
        onAction: function (name) { win.doAction(name) }
    }
    MouseArea {  // bande de survol sur le bord gauche (réaffiche la barre en plein écran)
        id: edgeArea
        x: 0; y: 0; width: 14; height: parent.height
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.horizontalCenterOffset: win.barReserves ? (bar.width + 24) / 2 : 0
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 26
        z: 10
        width: Math.min(implicitWidth, win.width - 120)
    }

    SettingsPanel { id: settings }
    Connections {
        target: settings
        function onClosed() { keysItem.forceActiveFocus() }
    }

    // ------------------------------------------------------------ clavier du jeu
    Item {
        id: keysItem
        anchors.fill: parent
        focus: true
        Keys.onPressed: function (e) {
            if (e.isAutoRepeat) { e.accepted = true; return }
            e.accepted = Emulator.keyEvent(e.nativeScanCode, e.key, true)
        }
        Keys.onReleased: function (e) {
            if (e.isAutoRepeat) { e.accepted = true; return }
            e.accepted = Emulator.keyEvent(e.nativeScanCode, e.key, false)
        }
    }
    Component.onCompleted: keysItem.forceActiveFocus()

    // ------------------------------------------------------------ raccourcis
    Shortcut { sequence: "Ctrl+O"; onActivated: win.doAction("open") }
    Shortcut { sequence: "F5"; onActivated: win.doAction("save") }
    Shortcut { sequence: "F8"; onActivated: win.doAction("load") }
    Shortcut { sequence: "P"; onActivated: win.doAction("pause") }
    Shortcut { sequence: "Tab"; onActivated: win.doAction("speed") }
    Shortcut { sequence: "M"; onActivated: win.doAction("mute") }
    Shortcut { sequence: "F2"; onActivated: win.doAction("swap") }
    Shortcut { sequence: "F3"; onActivated: win.doAction("layout") }
    Shortcut { sequence: "F4"; onActivated: win.doAction("fit") }
    Shortcut { sequence: "F7"; onActivated: win.doAction("cinema") }
    Shortcut { sequence: "F6"; onActivated: win.doAction("edit") }
    Shortcut { sequence: "F9"; onActivated: win.doAction("settings") }
    Shortcut { sequence: "F10"; onActivated: win.barPinned = !win.barPinned }
    Shortcut { sequence: "F11"; onActivated: win.toggleFullscreen() }
    Shortcut {
        sequence: "Escape"
        onActivated: { if (win.editMode) win.doAction("edit"); else if (win.isFull) win.toggleFullscreen() }
    }

    // ------------------------------------------------------------ ouverture de ROM
    DropArea {
        anchors.fill: parent
        onDropped: function (d) { if (d.hasUrls) Emulator.loadRom(d.urls[0].toString()) }
    }
    FileDialog {
        id: fileDialog
        title: "Ouvrir une ROM Nintendo DS"
        nameFilters: ["ROM Nintendo DS (*.nds *.dsi *.ids *.srl)", "Tous les fichiers (*)"]
        onAccepted: {
            Prefs.lastDir = currentFolder.toString()
            Emulator.loadRom(selectedFile.toString())
            keysItem.forceActiveFocus()
        }
        onRejected: keysItem.forceActiveFocus()
    }
    Connections {
        target: Emulator
        function onToast(m) { win.say(m) }
    }
}
