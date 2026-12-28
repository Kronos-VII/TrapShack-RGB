import QtQuick
import TrapShack 1.0

/* A part as it looks right now: its lights play what the real ones do, and
   a cooler's or bar's screen shows what the real one shows */
Item {
    id: pic
    property string model
    default property alias over: face.data      /* lies on the screen, in its shape */
    property var screen: null           /* the cooler or bar in screens.coolers */
    property string source: ""          /* on its screen instead of what it has now */
    property int tick: 0
    property bool animate: root.inFront && visible
    property int effect: app.effect
    property color color: app.color
    property color second: app.second
    property int speed: app.speed
    property bool reverse: app.reverse
    property color badge: theme.bright  /* the logo on a screen that shows nothing */
    property int level: app.isOn ? Math.max(20, app.brightness) : 0        /* how bright its lights are drawn */

    readonly property real w: !screen || !screen.screen ? 320 : (screen.turn || 0) % 180 ? screen.screen.height : screen.screen.width
    readonly property real h: !screen || !screen.screen ? 240 : (screen.turn || 0) % 180 ? screen.screen.width : screen.screen.height
    readonly property string now: !screen || !screen.screen ? ""
        : screen.mode === "face" ? root.faceSource(screen, screen.face || "temps", tick)
        : (screen.mode === "picture" || screen.mode === "gif") && screens.revision >= 0 && screens.hasShown(screen.key) ? "image://screens/shown/" + screen.key + "/" + screens.revision : ""

    HardwareArt {
        id: art
        anchors.fill: parent
        model: pic.model
        effect: pic.effect; color: pic.color
        brightness: pic.level
        speed: pic.speed; second: pic.second; reverse: pic.reverse
        animate: pic.animate
        rounded: pic.model === "pc" ? theme.rHero : 0
    }

    /* The glass: its shape on each part, 480 wide */
    Item {
        id: glass
        readonly property real tall: ({ cooler: 380, pump: 418, panel: 120, pc: 490 })[pic.model] || 0
        visible: tall > 0
        width: 480; height: tall
        transform: Matrix4x4 { matrix: art.aspect > 0 ? art.screenMatrix(480, glass.tall, art.width, art.height) : Qt.matrix4x4() }
        Image {
            id: face
            anchors.centerIn: parent
            /* Keeps its shape on the glass */
            readonly property real k: Math.min(parent.width / pic.w, parent.height / pic.h)
            width: pic.w * k; height: pic.h * k
            cache: false; smooth: true; mipmap: true; antialiasing: true
            /* On a page nobody has open it stays as it was */
            Binding on source { when: pic.visible; restoreMode: Binding.RestoreNone; value: pic.source !== "" ? pic.source : pic.now }
        }
        LogoArt { accent: pic.badge; visible: face.status !== Image.Ready; anchors.centerIn: parent; width: Math.min(parent.height * 0.62, 240); height: width }
    }
}
