import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import TrapShack 1.0

/* Beside a screen: what the chosen widget shows and how it looks, or with
   none chosen, how the screen itself sits and shows things */
Card {
    id: panel
    property var desk
    property var faces: []
    property var editor: null               /* the LayoutEditor, while one is open */
    readonly property bool widget: editor !== null && editor.one !== null
    /* The height that shows all of it, up to what any window has */
    readonly property real least: Math.min(px(512), (widget ? form.implicitHeight : whole.implicitHeight) + px(87))

    Heading { x: px(20); y: px(18); text: panel.widget ? "Properties" : "Display Settings" }
    Rectangle { x: px(20); y: px(59); width: parent.width - px(41); height: 1; color: theme.line }

    Flickable {
        id: flick
        x: 1; y: px(60); width: parent.width - 2; height: parent.height - px(61)
        contentHeight: (panel.widget ? form.implicitHeight : whole.implicitHeight) + px(26)
        interactive: contentHeight > height + 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        onContentHeightChanged: returnToBounds()
        ScrollBar.vertical: ScrollBar {
            policy: flick.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
            contentItem: Rectangle { implicitWidth: px(5); radius: 2; color: theme.thumb }
        }
        ColumnLayout {
            id: whole
            visible: !panel.widget
            x: px(19); y: px(13); width: flick.width - px(38)
            spacing: px(10)
            Text { visible: panel.editor !== null; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: "Click a widget on the canvas to change it. Drag one and it snaps into line."; color: theme.text2; font.family: theme.body; font.pixelSize: px(16) }
            RowLayout {
                visible: panel.editor !== null && !panel.editor.cooler.behind
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; text: "Background"; color: theme.text; font.family: theme.body; font.pixelSize: px(18) }
                Dropdown {
                    id: backs
                    implicitHeight: px(41)
                    Layout.preferredWidth: Math.min(px(200), panel.width - px(166))
                    Accessible.name: "Background"
                    readonly property int at: panel.editor ? panel.editor.backs.findIndex(function(b) { return b.value === panel.editor.back }) : 0
                    model: panel.editor ? panel.editor.backs : []
                    currentIndex: at
                    onActivated: (i) => { panel.editor.remember(); panel.editor.back = panel.editor.backs[i].value; panel.editor.send(); currentIndex = Qt.binding(function() { return backs.at }) }
                }
            }
            ScreenSettings { desk: panel.desk; faces: panel.faces; field: Math.min(156, panel.width - 130) }
        }

        Loader {
            id: form
            active: panel.widget
            visible: active
            x: px(24); y: px(10); width: flick.width - px(49)
            sourceComponent: WidgetForm { ed: panel.editor }
        }
    }
}
