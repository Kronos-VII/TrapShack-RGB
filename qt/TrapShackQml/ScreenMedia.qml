import QtQuick
import QtQuick.Layouts

/* A picture or GIF for a screen: drop or choose one, place it on the
   screen's own shape, then send it. Any size works */
Card {
    id: media
    property var desk
    Layout.fillWidth: true
    implicitHeight: px(236)

    readonly property var pick: desk.pick
    /* A comfortable size, however large the window. A long bar lies over its controls, any other shape beside them */
    readonly property bool bar: desk.panelWidth > desk.panelHeight * 2
    readonly property real scale_: bar ? Math.min(Math.min(width - 40, 880) / desk.panelWidth, Math.max(60, height - 40 - controls.implicitHeight - 20) / desk.panelHeight)
        : Math.min((width - 60) * 0.45 / desk.panelWidth, Math.min(height - 40, desk.panelHeight > desk.panelWidth ? 480 : 320) / desk.panelHeight)

    Rectangle {
        id: frame
        objectName: "mediaFrame"
        x: media.bar ? Math.round((media.width - width) / 2) : px(26)
        y: Math.round((media.height - height - (media.bar ? controls.implicitHeight + px(26) : 0)) / 2)
        width: Math.round(media.desk.panelWidth * media.scale_); height: Math.round(media.desk.panelHeight * media.scale_)
        radius: media.desk.hasScreen && media.desk.cooler.screen.round ? width / 2 : px(5)
        color: "#050506"
        border.color: drop.containsDrag ? theme.accent : theme.lineHi
        border.width: drop.containsDrag ? 2 : 1

        Image {
            id: still
            anchors.fill: parent; anchors.margins: 1
            cache: false; smooth: true
            source: media.pick || media.desk.tab === "file" ? media.desk.source : ""
        }
        /* A GIF about to be sent plays, where it will lie on the screen */
        Item {
            anchors.fill: still
            visible: media.pick !== null
            clip: true
            AnimatedImage {
                readonly property rect at: screens.revision >= 0 && media.pick ? screens.placed(media.desk.key) : Qt.rect(0, 0, 1, 1)
                visible: media.pick !== null && media.pick.gif === true
                x: at.x * parent.width; y: at.y * parent.height
                width: at.width * parent.width; height: at.height * parent.height
                playing: visible && root.inFront
                source: visible ? media.pick.url : ""
                cache: false
            }
            /* Drag to move it, scroll to zoom */
            MouseArea {
                property real lastX: 0
                property real lastY: 0
                anchors.fill: parent
                preventStealing: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: (m) => { lastX = m.x; lastY = m.y }
                onPositionChanged: (m) => { screens.move(media.desk.key, (m.x - lastX) / width, (m.y - lastY) / height); lastX = m.x; lastY = m.y }
                onWheel: (w) => { media.desk.zoom = Math.max(1, Math.min(4, media.desk.zoom + w.angleDelta.y / 1200)); screens.setZoom(media.desk.key, media.desk.zoom) }
            }
        }
        Column {
            visible: still.status !== Image.Ready
            anchors.centerIn: parent
            spacing: px(10)
            Icon { anchors.horizontalCenter: parent.horizontalCenter; path: icons.picture; size: px(33); stroke: 1.5; color: theme.text2 }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: drop.containsDrag ? "Drop to preview" : media.desk.mode !== "file" ? "Drop a picture or GIF here" : media.desk.cooler.mode === "gif" ? "Playing your GIF" : "Showing your picture"
                color: theme.text2; font.family: theme.body; font.pixelSize: px(17)
            }
        }
        DropArea {
            id: drop
            anchors.fill: parent
            enabled: media.desk.hasScreen
            keys: ["text/uri-list"]
            onDropped: (d) => { if(d.urls.length > 0) media.desk.pickFile(d.urls[0].toString(), false) }
        }
    }

    ColumnLayout {
        id: controls
        x: media.bar ? frame.x : frame.x + frame.width + px(31)
        y: media.bar ? frame.y + frame.height + px(26) : Math.round((media.height - implicitHeight) / 2)
        width: media.bar ? Math.max(frame.width, px(538)) : Math.min(px(717), media.width - x - px(26))
        spacing: px(13)
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight
            text: media.pick ? media.pick.name : media.desk.mode !== "file" ? "Your own picture or GIF" : media.desk.cooler.mode === "gif" ? "Your GIF is on the screen" : "Your picture is on the screen"
            color: theme.text; font.family: theme.body; font.pixelSize: px(18); font.weight: Font.DemiBold
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
            text: screens.preparing >= 0 ? "Making your GIF fit the screen… " + screens.preparing + " %"
                : media.pick ? media.pick.detail + (media.pick.gif ? ", at a speed it can show" : "") + ". Drag it to move it, scroll to zoom."
                : media.desk.blocked !== "" ? media.desk.blocked : "Any size works: TrapShack makes it fit this screen."
            color: theme.text2; font.family: theme.body; font.pixelSize: px(16)
        }
        RowLayout {
            visible: media.pick !== null
            Layout.fillWidth: true
            spacing: px(18)
            Segmented {
                small: true
                options: [ { text: "Fill", value: "cover" }, { text: "Show it all", value: "contain" }, { text: "Blurred sides", value: "blur" } ]
                current: media.desk.fit
                onPicked: (v) => { media.desk.fit = v; media.desk.zoom = 1; screens.setFit(media.desk.key, v) }
            }
            Text { text: "Zoom"; color: theme.text2; font.family: theme.body; font.pixelSize: px(17) }
            AccentSlider {
                id: zoom
                Layout.fillWidth: true; Layout.maximumWidth: px(307)
                from: 1; to: 4; stepSize: 0
                Accessible.name: "Zoom"
                onMoved2: { media.desk.zoom = value; screens.setZoom(media.desk.key, value) }
                Binding on value { when: !zoom.pressed; value: media.desk.zoom }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: px(13)
            Btn { text: media.pick || media.desk.mode === "file" ? "Choose another" : "Choose a picture or GIF"; variant: media.pick || media.desk.mode === "file" ? "secondary" : "primary"; onClicked: media.desk.pickFile(screens.browse(), media.pick !== null && media.pick.behind === true) }
            Btn {
                visible: media.pick !== null
                text: media.pick && media.pick.behind ? "Use as background" : media.desk.screenOnly ? "Apply to display" : "Apply to AIO"
                variant: "primary"
                enabled: media.pick !== null && (media.desk.screenUsable || media.pick.behind === true) && !(media.pick.gif && screens.preparing >= 0)
                onClicked: media.desk.sendPick()
            }
            Btn { visible: media.pick !== null; text: "Cancel"; variant: "ghost"; onClicked: media.desk.dropPick() }
        }
    }
}
