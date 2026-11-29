pragma Singleton
import QtQuick
import GlassDS

// Les 4 styles glass. Prefs.theme : 0 Frosted Dark, 1 Frosted Light, 2 Aurora, 3 Néo-DS
QtObject {
    readonly property var names: ["Frosted Dark", "Frosted Light", "Aurora", "Néo-DS"]

    readonly property var defs: [
        { bgTop: "#171a26", bgBottom: "#0a0c13", glass: Qt.rgba(1, 1, 1, 0.09), glassStrong: Qt.rgba(0.07, 0.08, 0.12, 0.80),
          border: Qt.rgba(1, 1, 1, 0.20), text: "#f2f4fa", textDim: "#9aa3b8", accent: "#7aa7ff", radius: 18,
          aurora: false, blobs: [] },
        { bgTop: "#eef2fa", bgBottom: "#cdd7ec", glass: Qt.rgba(1, 1, 1, 0.50), glassStrong: Qt.rgba(0.95, 0.97, 1, 0.90),
          border: Qt.rgba(1, 1, 1, 0.90), text: "#1b2233", textDim: "#5b6680", accent: "#3a6df0", radius: 18,
          aurora: false, blobs: [] },
        { bgTop: "#0b1230", bgBottom: "#1a0f38", glass: Qt.rgba(1, 1, 1, 0.10), glassStrong: Qt.rgba(0.08, 0.07, 0.20, 0.82),
          border: Qt.rgba(1, 1, 1, 0.22), text: "#f4f7ff", textDim: "#a9b0d6", accent: "#5cf2c4", radius: 20,
          aurora: true, blobs: ["#2fe3b5", "#8a5cff", "#ff5c9a"] },
        { bgTop: "#23252e", bgBottom: "#15161c", glass: Qt.rgba(0.75, 0.88, 1, 0.09), glassStrong: Qt.rgba(0.10, 0.11, 0.15, 0.85),
          border: Qt.rgba(0.35, 0.8, 1, 0.60), text: "#e9f4ff", textDim: "#8fa6bb", accent: "#35d0ff", radius: 10,
          aurora: false, blobs: [] }
    ]
    readonly property var d: defs[Math.max(0, Math.min(3, Prefs.theme))]

    readonly property color bgTop: d.bgTop
    readonly property color bgBottom: d.bgBottom
    readonly property color glass: d.glass
    readonly property color glassStrong: d.glassStrong
    readonly property color border: d.border
    readonly property color text: d.text
    readonly property color textDim: d.textDim
    readonly property color accent: d.accent
    readonly property int radius: d.radius
    readonly property bool aurora: d.aurora
    readonly property var blobs: d.blobs
}
