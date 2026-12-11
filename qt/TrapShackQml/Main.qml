import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Item {
    id: root
    property string page: "home"
    readonly property var qmlPages: ["home", "effects", "colour", "looks", "devices", "fans", "screens", "devices-detail", "settings"]

    /* Scanning shows only when it matters: nothing found yet, or a rescan
       you asked for, and only once it has taken longer than a moment.
       The quiet check at every start stays out of sight */
    property bool scanLong: false
    Timer { interval: 700; running: app.scanning; onTriggered: root.scanLong = true; onRunningChanged: if(!running) root.scanLong = false }
    readonly property bool scanShown: app.scanning && scanLong && (app.deviceCount === 0 || app.userScan)

    /* Fan speed and CPU temperature over the last few minutes, for the
       small chart on Home. Kept here so it survives page changes */
    property var rpmHistory: []
    property var tempHistory: []
    property real lastSample: 0
    Connections {
        target: app
        function onFansChanged() {
            var now = Date.now()
            if(now - root.lastSample < 1900) return
            root.lastSample = now
            var n = 0, sum = 0
            for(var i = 0; i < app.fans.length; i++) { var f = app.fans[i]; if(!f.gpu && f.hasRpm && f.rpm > 0) { n++; sum += f.rpm } }
            if(n === 0 && root.rpmHistory.length === 0) return
            var r = root.rpmHistory.slice(); r.push(n > 0 ? sum / n : 0); if(r.length > 90) r.shift(); root.rpmHistory = r
            var t = root.tempHistory.slice(); t.push(app.cpuTemp); if(t.length > 90) t.shift(); root.tempHistory = t
        }
    }

    function go(p) {
        page = p
        app.openPage(qmlPages.indexOf(p) >= 0 ? "" : p)
        updateClassicArea()
    }

    function updateClassicArea() {
        /* Lines older pages up with the new ones, the same width cap included */
        var pos = contentArea.mapToItem(root, 0, 0)
        var w = Math.min(contentArea.width - 40, root.pageMax + 72)
        app.setClassicArea(pos.x + (contentArea.width - w) / 2, pos.y, w, contentArea.height - root.dockInset)
    }

    /*---------------------------------------------------*\
    | Design tokens. An Item so the accent can fade from   |
    | one colour to the next                               |
    \*---------------------------------------------------*/
    Item {
        id: theme
        visible: false
        /* With "Match the app to my lighting" on and a scene like Rainbow
           playing, the accent flows slowly through the scene's colours: a
           full lap every 18 seconds, a dozen small steps a second, paused
           while the app is in the background */
        readonly property var  palette: app.accentPalette
        readonly property bool cycling: app.accentCycles && palette.length >= 2
        property real phase: 0
        Timer {
            interval: 80; repeat: true
            running: theme.cycling && (Qt.application.state === Qt.ApplicationActive || app.demo)
            onTriggered: theme.phase = (theme.phase + interval / 18000) % 1
        }
        function flow(p) {
            var list = theme.palette, n = list ? list.length : 0
            /* The palette can change a moment before "cycling" does: never hand back nothing */
            if(n < 2) return app.accent
            var x = p * n, i = Math.floor(x) % n, f = x - Math.floor(x)
            var a = list[i], b = list[(i + 1) % n]
            return Qt.rgba(a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f, 1)
        }
        property color accent: cycling ? flow(phase) : app.accent
        Behavior on accent { enabled: !theme.cycling; ColorAnimation { duration: 450; easing.type: Easing.InOutCubic } }
        /* The accent eased toward grey: for large fills */
        readonly property color soft:    Qt.rgba(accent.r * 0.7 + 0.12, accent.g * 0.7 + 0.12, accent.b * 0.7 + 0.12, 1)
        readonly property color text:    "#F2F2F5"
        readonly property color text2:   "#9C9CA8"
        readonly property color muted:   "#7C7C8A"    /* 4.5:1 on the cards: small text stays readable */
        /* Status colours: fine, needs a look, problem */
        readonly property color good:    "#4ADE80"
        readonly property color warn:    "#FBBF24"
        readonly property color bad:     "#F87171"
        readonly property color card:    Qt.rgba(0.065, 0.065, 0.085, 0.66)
        readonly property color cardHi:  Qt.rgba(0.09, 0.09, 0.115, 0.76)
        readonly property color line:    Qt.rgba(1, 1, 1, 0.08)
        readonly property color lineHi:  Qt.rgba(1, 1, 1, 0.12)
        readonly property color glass:   Qt.rgba(1, 1, 1, 0.045)
        readonly property color panel:   Qt.rgba(0.065, 0.065, 0.085, 0.78)
        readonly property string display: "Outfit"
        readonly property string body:    "Inter"
        function tint(a) { return Qt.rgba(accent.r, accent.g, accent.b, a) }
        /* A colour further along the flowing palette, with alpha */
        function flowAt(offset, a) { var c = flow((phase + offset + 1) % 1); return Qt.rgba(c.r, c.g, c.b, a) }
        /* For a Canvas: a left-to-right wash through the scene's colours
           (a solid accent when nothing is flowing). Spread across part of
           the palette so it reads as a gentle wave, not a stripe chart */
        function wash(ctx, w, a) {
            var g = ctx.createLinearGradient(0, 0, w, 0)
            for(var k = 0; k <= 6; k++) {
                var c = cycling ? flow((phase + k / 6 * 0.45) % 1) : accent
                g.addColorStop(k / 6, Qt.rgba(c.r, c.g, c.b, a))
            }
            return g
        }
        /* Temperatures wear the accent until they're warm or hot */
        function tempColor(t) { return t >= 80 ? "#F87171" : t >= 65 ? "#FBBF24" : accent }
    }

    /*---------------------------------------------------*\
    | Icons: 24 x 24 stroke paths                         |
    \*---------------------------------------------------*/
    QtObject {
        id: icons
        readonly property string home:     "M3 11L12 4L21 11L21 20C21 20.55 20.55 21 20 21L15 21L15 15L9 15L9 21L4 21C3.45 21 3 20.55 3 20Z"
        readonly property string effects:  "M12 3l2.2 5.3L20 9l-4.4 3.8L17 19l-5-3-5 3 1.4-6.2L4 9l5.8-.7z"
        readonly property string colour:   "M12 3C7.03 3 3 7.03 3 12C3 16.97 7.03 21 12 21C13.1 21 13.6 20.2 13.6 19.4C13.6 18.5 13 18.1 13 17.3C13 16.4 13.7 15.7 14.6 15.7L17 15.7C19.21 15.7 21 13.91 21 11.7C21 7 17 3 12 3ZM7.5 11.5L7.51 11.5M10 7.5L10.01 7.5M15 7.5L15.01 7.5"
        readonly property string looks:    "M12 3l9 5-9 5-9-5 9-5zM3 13l9 5 9-5"
        readonly property string devices:  "M8 4v3M16 4v3M8 17v3M16 17v3M4 8h3M4 16h3M17 8h3M17 16h3M7 7h10v10H7z"
        readonly property string fan:      "M12 10.2C12.64 10.2 13.24 10.54 13.56 11.1C13.88 11.66 13.88 12.34 13.56 12.9C13.24 13.46 12.64 13.8 12 13.8C11.01 13.8 10.2 12.99 10.2 12C10.2 11.01 11.01 10.2 12 10.2ZM12 10C12 6 13.2 3.4 16.2 3.4C18.4 3.4 18.4 6.4 15 8.6M14 12C18 12 20.6 13.2 20.6 16.2C20.6 18.4 17.6 18.4 15.4 15M12 14C12 18 10.8 20.6 7.8 20.6C5.6 20.6 5.6 17.6 9 15.4M10 12C6 12 3.4 10.8 3.4 7.8C3.4 5.6 6.4 5.6 8.6 9"
        readonly property string settings: "M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12M20 18h0M14 4v4M8 10v4M16 16v4"
        readonly property string power:    "M12 3L12 11M6.3 7.3C3.21 10.44 3.24 15.48 6.36 18.58C9.48 21.69 14.52 21.69 17.64 18.58C20.76 15.48 20.79 10.44 17.7 7.3"
        readonly property string search:   "M11 4C14.87 4 18 7.13 18 11C18 14.87 14.87 18 11 18C7.13 18 4 14.87 4 11C4 7.13 7.13 4 11 4ZM20 20L16.5 16.5"
        readonly property string chevron:  "M6 9l6 6 6-6"
        readonly property string refresh:  "M20 11C19.96 7.19 17.23 3.93 13.48 3.22C9.73 2.52 6.01 4.56 4.58 8.09C3.15 11.63 4.42 15.68 7.61 17.77C10.8 19.87 15.02 19.42 17.7 16.7M20 4L20 11L13 11"
        readonly property string sun:      "M12 8C14.21 8 16 9.79 16 12C16 14.21 14.21 16 12 16C9.79 16 8 14.21 8 12C8 9.79 9.79 8 12 8ZM12 2L12 4M12 20L12 22M4.9 4.9L6.3 6.3M17.7 17.7L19.1 19.1M2 12L4 12M20 12L22 12M4.9 19.1L6.3 17.7M17.7 6.3L19.1 4.9"
        readonly property string alert:    "M12 8L12 13M12 16.5L12.01 16.5M10.3 3.9L2.4 18C2.05 18.61 2.04 19.37 2.39 19.99C2.74 20.6 3.39 20.99 4.1 21L19.9 21C20.61 20.99 21.26 20.6 21.61 19.99C21.96 19.37 21.95 18.61 21.6 18L13.7 3.9C13.34 3.31 12.69 2.95 12 2.95C11.31 2.95 10.66 3.31 10.3 3.9Z"
        readonly property string target:   "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8C14.21 8 16 9.79 16 12C16 14.21 14.21 16 12 16C9.79 16 8 14.21 8 12C8 9.79 9.79 8 12 8Z"
        readonly property string board:    "M4 4h16v16H4zM8 8h4v4H8zM15 8h1M15 12h1M8 16h8"
        readonly property string ram:      "M3 8h18v8H3zM7 8v8M11 8v8M15 8v8M5 16v2M19 16v2"
        readonly property string gpu:      "M3 7L21 7L21 17L3 17ZM8.5 9.5C9.88 9.5 11 10.62 11 12C11 13.38 9.88 14.5 8.5 14.5C7.12 14.5 6 13.38 6 12C6 10.62 7.12 9.5 8.5 9.5ZM14 10L18 10M14 14L18 14"
        readonly property string keyboard: "M3 7h18v10H3zM6 10h1M9 10h1M12 10h1M15 10h1M18 10h0M7 14h10"
        readonly property string mouse:    "M12 3C15.31 3 18 5.69 18 9L18 15C18 18.31 15.31 21 12 21C8.69 21 6 18.31 6 15L6 9C6 5.69 8.69 3 12 3ZM12 7L12 10"
        readonly property string strip:    "M3 15c3-6 6-6 9 0s6 6 9 0M6 12h.01M12 15h.01M18 12h.01"
        readonly property string cooler:   "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 10C13.1 10 14 10.9 14 12C14 13.1 13.1 14 12 14C10.9 14 10 13.1 10 12C10 10.9 10.9 10 12 10ZM12 6L12 10M18 12L14 12M12 18L12 14M6 12L10 12"
        readonly property string headset:  "M4 15L4 12C4 7.58 7.58 4 12 4C16.42 4 20 7.58 20 12L20 15M4 15L7 15L7 20L4 20ZM17 15L20 15L20 20L17 20Z"
        readonly property string other:    "M12 3C16.97 3 21 7.03 21 12C21 16.97 16.97 21 12 21C7.03 21 3 16.97 3 12C3 7.03 7.03 3 12 3ZM12 8L12 8.01M12 11L12 16"
        readonly property string minimize: "M6 12h12"
        readonly property string maximize: "M6 6h12v12H6z"
        readonly property string restore:  "M8 8h10v10H8zM6 16V6h10"
        readonly property string close:    "M6 6l12 12M18 6L6 18"
        readonly property string panel:    "M4 5h16v14H4zM9 5v14"
        readonly property string save:     "M5 4h11l3 3v13H5zM8 4v5h7V4M8 20v-6h8v6"
        readonly property string edit:     "M4 20h4L19 9l-4-4L4 16zM14 6l4 4"
        readonly property string trash:    "M4 7h16M10 11v6M14 11v6M6 7l1 13h10l1-13M9 7V4h6v3"
        readonly property string check:    "M5 12l5 5 9-10"
        readonly property string drop:     "M12 3C12 3 6 10 6 14C6 17.31 8.69 20 12 20C15.31 20 18 17.31 18 14C18 10 12 3 12 3Z"
        readonly property string bolt:     "M13 3L5 13h6l-1 8 8-10h-6z"
        readonly property string screen:   "M3 5h18v12H3zM8 21h8M12 17v4"
        function device(kind) {
            switch(kind) {
            case "board": return board; case "ram": return ram; case "gpu": return gpu
            case "keyboard": return keyboard; case "mouse": return mouse; case "mousemat": return mouse
            case "strip": return strip; case "light": return strip; case "cooler": return cooler
            case "headset": return headset; case "case": return devices
            default: return other }
        }
    }

    Ambient { anchors.fill: parent; glow: app.isOn ? theme.accent : Qt.rgba(0.35, 0.35, 0.43, 0.43) }

    /* Two soft lights drift slowly behind everything: the app feels alive
       even when the lighting is a still colour. Off when the CPU draws */
    Item {
        anchors.fill: parent
        visible: !app.softwareRendering
        DriftGlow { size: Math.max(root.width, root.height) * 0.75; tint: theme.accent; strength: theme.cycling ? 0.08 : 0.07; fromX: root.width * 0.55; toX: root.width * 0.75; fromY: -size * 0.45; toY: -size * 0.25; duration: 26000 }
        DriftGlow { size: Math.max(root.width, root.height) * 0.6;  tint: theme.cycling ? theme.flow((theme.phase + 0.33) % 1) : theme.soft; strength: theme.cycling ? 0.07 : 0.045; fromX: -size * 0.3; toX: root.width * 0.1; fromY: root.height * 0.55; toY: root.height * 0.75; duration: 34000 }
        /* With a flowing scene (Rainbow, Aurora, Galaxy…) a third light
           joins in, so the colours wash across the app like fans lighting
           up the wall behind a PC */
        DriftGlow {
            visible: theme.cycling
            opacity: theme.cycling ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 900 } }
            size: Math.max(root.width, root.height) * 0.65
            tint: theme.flow((theme.phase + 0.66) % 1); strength: 0.065
            fromX: root.width * 0.15; toX: root.width * 0.45; fromY: -size * 0.35; toY: root.height * 0.05; duration: 30000
        }
    }

    /* Header: brand, the navigation capsule, status and window buttons.
       Its empty parts drag the window */
    TitleBar {
        id: titleBar
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
    }

    /* Pages run to the bottom of the window and scroll under the dock;
       each ends this far up, so the last card always clears it */
    readonly property real dockInset: dock.height + dock.anchors.bottomMargin + 18

    /* On very wide windows pages stop growing at this width and sit in
       the middle, so cards keep their shape instead of stretching */
    readonly property real pageMax: 1760

    /* Endless motion (pulses, glows) runs only while the app is in front */
    readonly property bool inFront: Qt.application.state === Qt.ApplicationActive || app.demo

    Item {
        id: contentArea
        anchors.left: parent.left; anchors.right: parent.right
        anchors.top: titleBar.bottom; anchors.bottom: parent.bottom
        clip: true
        onWidthChanged: root.updateClassicArea()
        onHeightChanged: root.updateClassicArea()
        onYChanged: root.updateClassicArea()

        Loader {
            id: pageLoader
            anchors.fill: parent
            active: root.qmlPages.indexOf(root.page) >= 0
            source: !active ? "" : root.page === "devices-detail" ? "DevicePage.qml" : (root.page.charAt(0).toUpperCase() + root.page.slice(1) + "Page.qml")
            transform: Translate { id: pageShift }
            onLoaded: pageIn.restart()
        }

        /* Each page eases in */
        ParallelAnimation {
            id: pageIn
            NumberAnimation { target: pageLoader; property: "opacity"; from: 0; to: 1; duration: 220; easing.type: Easing.OutCubic }
            NumberAnimation { target: pageShift; property: "y"; from: 10; to: 0; duration: 260; easing.type: Easing.OutCubic }
        }
    }

    /* Pages fade out softly behind the dock instead of stopping in a line */
    Rectangle {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: root.dockInset + 36
        gradient: Gradient {
            GradientStop { position: 0.0;  color: Qt.rgba(0.031, 0.031, 0.043, 0) }
            GradientStop { position: 0.45; color: Qt.rgba(0.031, 0.031, 0.043, 0.72) }
            GradientStop { position: 1.0;  color: Qt.rgba(0.031, 0.031, 0.043, 0.92) }
        }
    }

    /* The floating control dock, on every page */
    Dock {
        id: dock
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 22
    }

    /* Confirmations, just above the dock */
    Toasts {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: dock.top
        anchors.bottomMargin: 14
        z: 50
    }

    /* Underglow: the live effect runs along the window's bottom edge,
       with a soft haze of the colour rising from it */
    Rectangle {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 70
        opacity: app.isOn ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 250 } }
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(app.color.r, app.color.g, app.color.b, 0) }
            GradientStop { position: 1.0; color: Qt.rgba(app.color.r, app.color.g, app.color.b, 0.10) }
        }
    }
    /* A pulse of the new light whenever the effect or colour changes */
    Rectangle {
        id: pulse
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 140
        opacity: 0
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(app.color.r, app.color.g, app.color.b, 0) }
            GradientStop { position: 1.0; color: Qt.rgba(app.color.r, app.color.g, app.color.b, 0.22) }
        }
        SequentialAnimation {
            id: pulseAnim
            NumberAnimation { target: pulse; property: "opacity"; to: 1; duration: 140; easing.type: Easing.OutCubic }
            NumberAnimation { target: pulse; property: "opacity"; to: 0; duration: 900; easing.type: Easing.InOutSine }
        }
        property string last: ""
        Connections {
            target: app
            function onLookChanged() {
                var key = app.effect + "/" + app.color
                if(pulse.last !== "" && key !== pulse.last && app.isOn) pulseAnim.restart()
                pulse.last = key
            }
        }
        Component.onCompleted: last = app.effect + "/" + app.color
    }
    EffectPreview {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        height: 2 + pulse.opacity * 3
        effect: app.effect; color: app.color; brightness: app.isOn ? app.brightness : 0; speed: app.speed
        animate: Qt.application.state === Qt.ApplicationActive || app.demo
    }

    Connections {
        target: app
        function onPageRequested(p) { root.page = p; root.updateClassicArea() }
    }

    /* Ctrl+1..7 jump between pages, in the order of the tabs; Ctrl+, opens Settings */
    Repeater {
        model: ["home", "effects", "colour", "looks", "devices", "fans", "screens"]
        Item {
            Shortcut { sequence: "Ctrl+" + (index + 1); onActivated: root.go(modelData) }
        }
    }
    Shortcut { sequence: "Ctrl+,"; onActivated: root.go("settings") }

    /* Live fan and temperature readings: quick on Fan Control, gentle elsewhere */
    Timer {
        readonly property bool inFront: Qt.application.state === Qt.ApplicationActive
        interval: root.page === "fans" ? (inFront ? 1000 : 5000) : (inFront ? 3000 : 15000)
        repeat: true
        triggeredOnStart: true
        running: true
        onTriggered: app.pollFans()
    }

    /* Every hint in the app shares one tooltip: dressed once here to
       match the cards instead of the plain white box */
    Component {
        id: tipBackground
        Rectangle { color: "#1C1C24"; radius: 8; border.width: 1; border.color: theme.lineHi }
    }
    Component {
        id: tipText
        Text {
            required property ToolTip tip
            text: tip.text
            color: theme.text
            font.family: theme.body; font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
    }

    Component.onCompleted: {
        updateClassicArea()
        var tip = ToolTip.toolTip
        tip.padding = 8; tip.leftPadding = 10; tip.rightPadding = 10
        tip.background = tipBackground.createObject(tip)
        tip.contentItem = tipText.createObject(tip, { tip: tip })
    }

    /* Once, for everyone: why a keyboard or mouse stopped following along.
       The setup guide, when it shows, sits on top of it */
    Sheet {
        id: peripheralsNote
        objectName: "peripheralsNote"
        title: "Keyboards & mice"
        subtitle: "Keyboards and mice are now off until you turn them on in Devices."
        onClosed: app.setUiSetting("peripherals_note_seen", true)
        Component.onCompleted: if(!app.uiSetting("peripherals_note_seen", false)) open()

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Open Devices"; variant: "ghost"; onClicked: { peripheralsNote.close(); root.go("devices") } }
            Btn { text: "OK"; variant: "primary"; onClicked: peripheralsNote.close() }
        }
    }

    /* First start and the setup guide */
    Welcome { id: welcomeOverlay; objectName: "welcome" }
}
