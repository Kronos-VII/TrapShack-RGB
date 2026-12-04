import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

Item {
    id: root
    property string page: "home"
    readonly property var classicPages: ["colour", "looks", "settings"]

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
        readonly property string home:     "M3 11l9-7 9 7v9a1 1 0 01-1 1h-5v-6H9v6H4a1 1 0 01-1-1z"
        readonly property string effects:  "M12 3l2.2 5.3L20 9l-4.4 3.8L17 19l-5-3-5 3 1.4-6.2L4 9l5.8-.7z"
        readonly property string colour:   "M12 3a9 9 0 100 18c1.1 0 1.6-.8 1.6-1.6 0-.9-.6-1.3-.6-2.1 0-.9.7-1.6 1.6-1.6H17a4 4 0 004-4c0-4.7-4-8.7-9-8.7zM7.5 11.5h.01M10 7.5h.01M15 7.5h.01"
        readonly property string looks:    "M12 3l9 5-9 5-9-5 9-5zM3 13l9 5 9-5"
        readonly property string devices:  "M8 4v3M16 4v3M8 17v3M16 17v3M4 8h3M4 16h3M17 8h3M17 16h3M7 7h10v10H7z"
        readonly property string fan:      "M12 10.2a1.8 1.8 0 110 3.6 1.8 1.8 0 010-3.6zM12 10c0-4 1.2-6.6 4.2-6.6 2.2 0 2.2 3-1.2 5.2M14 12c4 0 6.6 1.2 6.6 4.2 0 2.2-3 2.2-5.2-1.2M12 14c0 4-1.2 6.6-4.2 6.6-2.2 0-2.2-3 1.2-5.2M10 12c-4 0-6.6-1.2-6.6-4.2 0-2.2 3-2.2 5.2 1.2"
        readonly property string settings: "M4 6h10M18 6h2M4 12h4M12 12h8M4 18h12M20 18h0M14 4v4M8 10v4M16 16v4"
        readonly property string power:    "M12 3v8M6.3 7.3a8 8 0 1011.4 0"
        readonly property string search:   "M11 4a7 7 0 110 14 7 7 0 010-14zM20 20l-3.5-3.5"
        readonly property string chevron:  "M6 9l6 6 6-6"
        readonly property string refresh:  "M20 11a8 8 0 10-2.3 5.7M20 4v7h-7"
        readonly property string sun:      "M12 8a4 4 0 110 8 4 4 0 010-8zM12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4"
        readonly property string alert:    "M12 8v5M12 16.5h.01M10.3 3.9L2.4 18a2 2 0 001.7 3h15.8a2 2 0 001.7-3L13.7 3.9a2 2 0 00-3.4 0z"
        readonly property string target:   "M12 3a9 9 0 110 18 9 9 0 010-18zM12 8a4 4 0 110 8 4 4 0 010-8z"
        readonly property string board:    "M4 4h16v16H4zM8 8h4v4H8zM15 8h1M15 12h1M8 16h8"
        readonly property string ram:      "M3 8h18v8H3zM7 8v8M11 8v8M15 8v8M5 16v2M19 16v2"
        readonly property string gpu:      "M3 7h18v10H3zM8.5 9.5a2.5 2.5 0 110 5 2.5 2.5 0 010-5zM14 10h4M14 14h4"
        readonly property string keyboard: "M3 7h18v10H3zM6 10h1M9 10h1M12 10h1M15 10h1M18 10h0M7 14h10"
        readonly property string mouse:    "M12 3a6 6 0 016 6v6a6 6 0 01-12 0V9a6 6 0 016-6zM12 7v3"
        readonly property string strip:    "M3 15c3-6 6-6 9 0s6 6 9 0M6 12h.01M12 15h.01M18 12h.01"
        readonly property string cooler:   "M12 3a9 9 0 110 18 9 9 0 010-18zM12 10a2 2 0 110 4 2 2 0 010-4zM12 6v4M18 12h-4M12 18v-4M6 12h4"
        readonly property string headset:  "M4 15v-3a8 8 0 0116 0v3M4 15h3v5H4zM17 15h3v5h-3z"
        readonly property string other:    "M12 3a9 9 0 110 18 9 9 0 010-18zM12 8v.01M12 11v5"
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
