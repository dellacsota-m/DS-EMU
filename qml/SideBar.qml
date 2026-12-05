import QtQuick
import GlassDS

// Barre d'outils latérale, toujours accessible.
GlassPanel {
    id: bar
    width: 68
    property bool editMode: false
    property bool cinema: false
    property int presetIndex: -1
    signal action(string name)

    readonly property string speedText: String(Emulator.speed).replace(".", ",")

    Flickable {
        anchors.fill: parent
        anchors.margins: 11
        clip: true
        contentHeight: col.height
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: col
            width: 46
            spacing: 6

            IconButton { icon: Icons.open; tip: "Ouvrir une ROM  (Ctrl+O)"; onClicked: bar.action("open") }
            IconButton { icon: Icons.save; tip: "Sauvegarde rapide  (F5)"; onClicked: bar.action("save") }
            IconButton { icon: Icons.load; tip: "Charger la sauvegarde rapide  (F8)"; onClicked: bar.action("load") }
            IconButton {
                icon: Emulator.paused ? Icons.play : Icons.pause
                filled: true
                active: Emulator.paused
                tip: Emulator.paused ? "Reprendre  (P)" : "Pause  (P)"
                onClicked: bar.action("pause")
            }
            IconButton {
                icon: Icons.speed
                filled: true
                label: "x" + bar.speedText
                active: Emulator.speed !== 1
                tip: "Vitesse x1 / x1,5 / x2 / x4  (Tab)"
                onClicked: bar.action("speed")
            }
            IconButton {
                icon: (Emulator.muted || Emulator.volume === 0) ? Icons.mute : Icons.volume
                label: Emulator.muted ? "muet" : Emulator.volume + "%"
                active: Emulator.muted
                tip: "Volume : clic = muet (M), molette = réglage"
                onClicked: bar.action("mute")
                onWheel: function (d) { Emulator.volume = Emulator.volume + (d > 0 ? 5 : -5) }
            }

            Rectangle { width: 46; height: 1; color: Theme.border }

            IconButton { icon: Icons.swap; tip: "Échanger l'écran du haut et du bas  (F2)"; onClicked: bar.action("swap") }
            IconButton {
                icon: Icons.layout
                label: bar.presetIndex >= 0 ? String(bar.presetIndex + 1) : "libre"
                tip: "Changer de disposition  (F3)"
                onClicked: bar.action("layout")
            }
            IconButton { icon: Icons.fit; tip: "Remplir : agrandir au maximum sans espace vide  (F4)"; onClicked: bar.action("fit") }
            IconButton {
                icon: Icons.film
                active: bar.cinema
                tip: "Mode cinéma : écran du haut en grand, écran du bas masqué  (F7)\nS'active aussi tout seul pendant les cinématiques (réglable)"
                onClicked: bar.action("cinema")
            }
            IconButton {
                icon: Icons.edit
                active: bar.editMode
                tip: "Modification des écrans : déplacer / redimensionner  (F6)"
                onClicked: bar.action("edit")
            }

            Rectangle { width: 46; height: 1; color: Theme.border }

            IconButton { icon: Icons.fullscreen; tip: "Plein écran  (F11)"; onClicked: bar.action("fullscreen") }
            IconButton { icon: Icons.settings; tip: "Réglages  (F9)"; onClicked: bar.action("settings") }
        }
    }
}
