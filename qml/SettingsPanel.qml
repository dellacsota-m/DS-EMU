import QtQuick
import QtQuick.Controls.Basic
import GlassDS

Popup {
    id: pop
    modal: true
    dim: true
    focus: true
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0
    width: Math.min(560, parent ? parent.width - 40 : 560)
    height: Math.min(640, parent ? parent.height - 40 : 640)
    padding: 0
    property int capturing: -1
    closePolicy: capturing >= 0 ? Popup.NoAutoClose : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)
    onClosed: capturing = -1

    background: Rectangle {
        radius: Theme.radius
        color: Theme.glassStrong
        border.color: Theme.border
        border.width: 1
    }

    // --- petits composants réutilisés
    component Section: Text {
        width: parent ? parent.width : 0
        topPadding: 8
        color: Theme.accent
        font.pixelSize: 13
        font.bold: true
        font.capitalization: Font.AllUppercase
    }
    component ToggleRow: Item {
        id: tr
        property string text
        property bool checked
        signal toggled(bool value)
        width: parent ? parent.width : 0
        height: 34
        Text { anchors.verticalCenter: parent.verticalCenter; text: tr.text; color: Theme.text; font.pixelSize: 14
               width: parent.width - 60; elide: Text.ElideRight }
        Rectangle {
            id: track
            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
            width: 44; height: 24; radius: 12
            color: tr.checked ? Theme.accent : Qt.rgba(1, 1, 1, 0.18)
            Rectangle { width: 18; height: 18; radius: 9; y: 3; x: tr.checked ? 23 : 3; color: "white"
                        Behavior on x { NumberAnimation { duration: 120 } } }
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tr.toggled(!tr.checked) }
    }
    component ChoiceRow: Item {
        id: cr
        property string text
        property var options: []
        property int current
        signal picked(int index)
        width: parent ? parent.width : 0
        height: 64
        Text { text: cr.text; color: Theme.text; font.pixelSize: 14 }
        Row {
            y: 26; spacing: 8
            Repeater {
                model: cr.options
                delegate: Rectangle {
                    required property int index
                    required property string modelData
                    width: lbl.implicitWidth + 24; height: 32; radius: 16
                    color: index === cr.current ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.30) : Qt.rgba(1, 1, 1, 0.08)
                    border.color: index === cr.current ? Theme.accent : Theme.border
                    border.width: 1
                    Text { id: lbl; anchors.centerIn: parent; text: modelData; color: Theme.text; font.pixelSize: 13 }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: cr.picked(index) }
                }
            }
        }
    }
    component PillButton: Rectangle {
        id: pb
        property string text
        signal clicked()
        width: pbt.implicitWidth + 28; height: 34; radius: 17
        color: pm.containsMouse ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(1, 1, 1, 0.08)
        border.color: Theme.border; border.width: 1
        Text { id: pbt; anchors.centerIn: parent; text: pb.text; color: Theme.text; font.pixelSize: 13 }
        MouseArea { id: pm; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: pb.clicked() }
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: content.height + 40
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { }

        Column {
            id: content
            x: 24; y: 20
            width: parent.width - 48
            spacing: 6

            Text { text: "Réglages"; color: Theme.text; font.pixelSize: 22; font.bold: true; bottomPadding: 6 }

            Section { text: "Apparence" }
            ChoiceRow { text: "Style glass"; options: Theme.names; current: Prefs.theme; onPicked: function (i) { Prefs.theme = i } }
            ChoiceRow { text: "Netteté de l'image"; options: ["Nette", "Lissée", "Pixels", "HD (4K)"]; current: Prefs.filter
                        onPicked: function (i) { Prefs.filter = i } }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: "« HD (4K) » : rééchantillonnage bicubique avec accentuation, calculé par la carte graphique à la taille réelle de l'écran. Plus net qu'un simple lissage, sans halos ; ce n'est pas un agrandissement par IA."
            }

            ChoiceRow { text: "Résolution de la 3D (jeu redémarré à chaque changement)"; options: ["Native", "x2", "x3", "x4"]; current: Prefs.scale3d - 1
                        onPicked: function (i) { Prefs.scale3d = i + 1; if (Emulator.running) Emulator.reloadRom() } }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: "Ne change que la 3D (décors 2D et textes restent en basse résolution). Demande une carte graphique correcte ; en cas de problème, remets « Native »."
            }
            ToggleRow { text: "Effet verre dépoli (flou derrière les panneaux)"; checked: Prefs.blur; onToggled: function (v) { Prefs.blur = v } }
            ToggleRow { text: "Ambiance : fond flou aux couleurs du jeu"; checked: Prefs.ambient; onToggled: function (v) { Prefs.ambient = v } }

            Section { text: "Écrans" }
            ToggleRow { text: "Mode cinéma automatique pendant les cinématiques"; checked: Prefs.autoCinema; onToggled: function (v) { Prefs.autoCinema = v } }
            ToggleRow { text: "Ajuster automatiquement quand la fenêtre change"; checked: Prefs.autoFit; onToggled: function (v) { Prefs.autoFit = v } }
            ToggleRow { text: "Garder les proportions 4:3 des écrans"; checked: Prefs.lockRatio; onToggled: function (v) { Prefs.lockRatio = v } }
            ToggleRow { text: "Aimantation aux bords et à l'autre écran"; checked: Prefs.snap; onToggled: function (v) { Prefs.snap = v } }

            Section { text: "Confort" }
            ToggleRow { text: "Mettre le jeu en pause quand la fenêtre n'est plus active"; checked: Prefs.pauseInactive; onToggled: function (v) { Prefs.pauseInactive = v } }
            ToggleRow { text: "Masquer le curseur de la souris après quelques secondes en jeu"; checked: Prefs.hideCursor; onToggled: function (v) { Prefs.hideCursor = v } }

            Section { text: "Son" }
            Slider {
                id: vol
                width: parent.width
                from: 0; to: 100; stepSize: 1
                value: Emulator.volume
                onMoved: Emulator.volume = value
                background: Rectangle {
                    x: vol.leftPadding; y: vol.topPadding + vol.availableHeight / 2 - 3
                    width: vol.availableWidth; height: 6; radius: 3; color: Qt.rgba(1, 1, 1, 0.18)
                    Rectangle { width: vol.visualPosition * parent.width; height: parent.height; radius: 3; color: Theme.accent }
                }
                handle: Rectangle {
                    x: vol.leftPadding + vol.visualPosition * (vol.availableWidth - width)
                    y: vol.topPadding + vol.availableHeight / 2 - height / 2
                    width: 20; height: 20; radius: 10; color: Theme.text; border.color: Theme.accent; border.width: 2
                }
            }

            Section { text: "Jeu" }
            Flow {
                width: parent.width; spacing: 8
                PillButton { text: "Redémarrer le jeu"; onClicked: Emulator.reset() }
                PillButton { text: "Dossier des BIOS (system)"; onClicked: Qt.openUrlExternally("file:///" + Emulator.systemDir) }
                PillButton { text: "Dossier des sauvegardes"; onClicked: Qt.openUrlExternally("file:///" + Emulator.saveDir) }
            }

            Section { text: "Touches" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: Emulator.gamepadConnected ? "Manette détectée : croix / stick gauche, boutons en disposition Nintendo, LB/RB (ou gâchettes) = L/R."
                                                : "Aucune manette détectée (les manettes Xbox et compatibles sont reconnues automatiquement)."
            }
            Item {   // capte la prochaine touche pressée quand une ligne est en attente
                id: keyCatcher
                width: 1; height: 1
                Keys.onPressed: function (e) {
                    if (pop.capturing < 0) return
                    if (e.key !== Qt.Key_Escape) Emulator.bindKey(pop.capturing, e.nativeScanCode, e.key)
                    pop.capturing = -1
                    e.accepted = true
                }
            }
            Grid {
                width: parent.width
                columns: 2
                columnSpacing: 16
                rowSpacing: 6
                Repeater {
                    model: ["Haut", "Bas", "Gauche", "Droite", "A", "B", "X", "Y", "L", "R", "Start", "Select"]
                    delegate: Item {
                        id: keyRow
                        required property int index
                        required property string modelData
                        width: (content.width - 16) / 2
                        height: 34
                        Text { anchors.verticalCenter: parent.verticalCenter; text: keyRow.modelData; color: Theme.text; font.pixelSize: 14 }
                        Rectangle {
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(parent.width - 70, 150); height: 30; radius: 15
                            readonly property bool waiting: pop.capturing === keyRow.index
                            color: waiting ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.30) : Qt.rgba(1, 1, 1, 0.08)
                            border.color: waiting ? Theme.accent : Theme.border; border.width: 1
                            Text {
                                anchors.centerIn: parent; width: parent.width - 12; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter
                                text: parent.waiting ? "Appuie sur une touche…" : Emulator.keyLabels[keyRow.index]
                                color: Theme.text; font.pixelSize: 12
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: { pop.capturing = keyRow.index; keyCatcher.forceActiveFocus() }
                            }
                        }
                    }
                }
            }
            Flow {
                width: parent.width; spacing: 8
                PillButton { text: "Touches par défaut"; onClicked: Emulator.resetKeys() }
            }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12; lineHeight: 1.2
                text: "Écran tactile : souris sur l'écran du bas  •  F5 / F8 sauvegarde et chargement rapides  •  P pause  •  Tab vitesse  •  M muet\n"
                    + "F2 échanger les écrans  •  F3 disposition  •  F4 remplir  •  F6 modification des écrans  •  F10 masquer la barre  •  F11 plein écran"
            }

            Section { text: "Mises à jour" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 14
                text: "GlassDS version " + Updater.currentVersion
            }
            Text {
                visible: Updater.message !== ""
                width: parent.width; wrapMode: Text.WordWrap; font.pixelSize: 13
                color: Updater.updateAvailable ? Theme.accent : Theme.textDim
                text: Updater.message
            }
            ToggleRow { text: "Vérifier les mises à jour au démarrage"; checked: Prefs.checkUpdates; onToggled: function (v) { Prefs.checkUpdates = v } }
            Flow {
                width: parent.width; spacing: 8
                PillButton { text: "Rechercher maintenant"; onClicked: Updater.check(false) }
                PillButton { text: "Page des versions"; onClicked: Updater.openReleases() }
            }

            Section { text: "Diagnostic" }
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: Emulator.diagnostics !== "" ? Emulator.diagnostics : Emulator.coreStatus
            }
            Item { width: 1; height: 8 }
        }
    }
}
