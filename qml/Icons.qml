pragma Singleton
import QtQuick

// Icônes dessinées en chemins SVG (grille 24×24)
QtObject {
    readonly property string open: "M3 7H10L12 9H21V19H3Z"
    readonly property string save: "M5 4H16L20 8V20H5Z M8 4V9H15V4 M8 20V14H17V20"
    readonly property string load: "M12 4V15 M7 10L12 15L17 10 M5 20H19"
    readonly property string play: "M8 5L19 12L8 19Z"
    readonly property string pause: "M7 5H10V19H7Z M14 5H17V19H14Z"
    readonly property string speed: "M4 6L12 12L4 18Z M12 6L20 12L12 18Z"
    readonly property string volume: "M4 9H8L13 5V19L8 15H4Z M16.5 9.5Q18.5 12 16.5 14.5 M19 7Q23 12 19 17"
    readonly property string mute: "M4 9H8L13 5V19L8 15H4Z M17 9L22 15 M22 9L17 15"
    readonly property string swap: "M7 4L3 8L7 12 M3 8H17 M17 20L21 16L17 12 M21 16H7"
    readonly property string layout: "M6 3H18V11H6Z M8 13H16V21H8Z"
    readonly property string fit: "M3 5H21V19H3Z M7 9H17V15H7Z"
    readonly property string edit: "M4 20L5 15L16 4L20 8L9 19Z M13 7L17 11"
    readonly property string fullscreen: "M4 9V4H9 M15 4H20V9 M20 15V20H15 M9 20H4V15"
    readonly property string film: "M4 5H20V19H4Z M8 5V19 M16 5V19 M4 9.5H8 M4 14.5H8 M16 9.5H20 M16 14.5H20"
    readonly property string settings: "M4 7H20 M4 12H20 M4 17H20 M9 5V9 M15 10V14 M8 15V19"
}
