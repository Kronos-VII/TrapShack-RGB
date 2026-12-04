import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Item {
    id: root
    property string page: "home"
    readonly property var classicPages: ["colour", "looks", "settings", "fans-classic", "devices-detail"]

    function go(p) {
        page = p
        app.openPage(classicPages.indexOf(p) >= 0 ? p : "")
        updateClassicArea()
    }

    function updateClassicArea() {
        var pos = contentArea.mapToItem(root, 0, 0)
        app.setClassicArea(pos.x, pos.y, contentArea.width, contentArea.height)
    }

    /*---------------------------------------------------*\
    | Design tokens                                       |
    \*---------------------------------------------------*/
    QtObject {
        id: theme
        readonly property color accent:  app.accent
        readonly property color text:    "#F4F4F8"
        readonly property color text2:   "#A6A6B4"
        readonly property color muted:   "#6F6F7D"
        readonly property color card:    Qt.rgba(0.08, 0.08, 0.105, 0.74)
        readonly property color cardHi:  Qt.rgba(0.11, 0.11, 0.14, 0.82)
        readonly property color line:    Qt.rgba(1, 1, 1, 0.075)
        readonly property color glass:   Qt.rgba(1, 1, 1, 0.05)
        readonly property string display: "Outfit"
        readonly property string body:    "Inter"
        function tint(a) { return Qt.rgba(accent.r, accent.g, accent.b, a) }
        function tempColor(t) { return t >= 80 ? "#EF4444" : t >= 65 ? "#F59E0B" : "#22C55E" }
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
        function device(kind) {
            switch(kind) {
            case "board": return board; case "ram": return ram; case "gpu": return gpu
            case "keyboard": return keyboard; case "mouse": return mouse; case "mousemat": return mouse
            case "strip": return strip; case "light": return strip; case "cooler": return cooler
            case "headset": return headset; case "case": return devices
            default: return other }
        }
    }

    Ambient { anchors.fill: parent; glow: app.glow }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        /*-----------------------------------------------*\
        | Sidebar                                         |
        \*-----------------------------------------------*/
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 252
            color: Qt.rgba(0.035, 0.035, 0.05, 0.80)
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: theme.line }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                anchors.topMargin: 24
                spacing: 2

                RowLayout {
                    Layout.leftMargin: 8
                    Layout.bottomMargin: 22
                    spacing: 12
                    Rectangle {
                        width: 40; height: 40; radius: 12
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: theme.accent }
                            GradientStop { position: 1; color: Qt.lighter(theme.accent, 1.35) }
                        }
                        Image { anchors.centerIn: parent; width: 32; height: 32; source: "qrc:/images/logo.png"; smooth: true; mipmap: true }
                    }
                    Text { text: "TrapShack"; color: theme.text; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold }
                    Text { text: "RGB"; color: theme.accent; font.family: theme.display; font.pixelSize: 20; font.weight: Font.Bold; Layout.leftMargin: -6 }
                }

                NavItem { label: "Home";        icon: icons.home;    page: "home" }
                SectionLabel { text: "LIGHTING" }
                NavItem { label: "Effects";     icon: icons.effects; page: "effects" }
                NavItem { label: "Colour";      icon: icons.colour;  page: "colour" }
                NavItem { label: "Looks";       icon: icons.looks;   page: "looks" }
                SectionLabel { text: "HARDWARE" }
                NavItem { label: "Devices";     icon: icons.devices; page: "devices"; badge: app.deviceCount > 0 ? String(app.deviceCount) : "" }
                NavItem { label: "Fan Control"; icon: icons.fan;     page: "fans" }

                Item { Layout.fillHeight: true }

                NavItem { label: "Settings";    icon: icons.settings; page: "settings" }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 10
                    implicitHeight: statusColumn.implicitHeight + 26
                    radius: 14
                    color: theme.glass
                    border.color: theme.line
                    ColumnLayout {
                        id: statusColumn
                        anchors.fill: parent
                        anchors.margins: 13
                        spacing: 3
                        RowLayout {
                            spacing: 8
                            Rectangle {
                                width: 8; height: 8; radius: 4
                                color: app.serviceOn ? "#22C55E" : "#F59E0B"
                                SequentialAnimation on opacity {
                                    loops: Animation.Infinite; running: app.serviceOn
                                    NumberAnimation { to: 0.45; duration: 1200; easing.type: Easing.InOutSine }
                                    NumberAnimation { to: 1.0;  duration: 1200; easing.type: Easing.InOutSine }
                                }
                            }
                            Text { text: app.serviceOn ? "Background service on" : "Startup restore is off"; color: theme.text; font.family: theme.body; font.pixelSize: 13; font.weight: Font.DemiBold }
                        }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: app.serviceOn ? "Lighting and fans run with the app closed" : "Turn it on in Settings"
                            color: theme.text2; font.family: theme.body; font.pixelSize: 12
                        }
                        Text {
                            visible: app.updateVersion !== ""
                            text: "Update " + app.updateVersion + " ready"
                            color: theme.accent; font.family: theme.body; font.pixelSize: 12; font.weight: Font.DemiBold
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: app.showUpdate() }
                        }
                    }
                }
            }
        }

        /*-----------------------------------------------*\
        | Content                                         |
        \*-----------------------------------------------*/
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            HealthBanner {
                Layout.fillWidth: true
                Layout.leftMargin: 32; Layout.rightMargin: 32; Layout.topMargin: 18
                visible: app.healthText !== ""
            }

            Item {
                id: contentArea
                Layout.fillWidth: true
                Layout.fillHeight: true
                onWidthChanged: root.updateClassicArea()
                onHeightChanged: root.updateClassicArea()
                onYChanged: root.updateClassicArea()

                Loader {
                    anchors.fill: parent
                    active: root.classicPages.indexOf(root.page) < 0
                    source: root.page === "home"    ? "HomePage.qml"
                          : root.page === "effects" ? "EffectsPage.qml"
                          : root.page === "devices" ? "DevicesPage.qml"
                          : root.page === "fans"    ? "FansPage.qml" : ""
                }
            }

            NowPlaying { Layout.fillWidth: true }
        }
    }

    Connections {
        target: app
        function onPageRequested(p) { root.page = p; root.updateClassicArea() }
    }

    /* Live fan and temperature readings while a page shows them */
    Timer {
        interval: root.page === "fans" ? 1000 : 2500
        repeat: true
        triggeredOnStart: true
        running: (root.page === "fans" || root.page === "home") && root.visible
        onTriggered: app.pollFans()
    }

    Component.onCompleted: updateClassicArea()
}
