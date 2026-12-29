import QtQuick
import QtQuick.Controls.Basic

/* While something lies over the app the keyboard stays with it: Tab goes round in "of", not on
   to what is dimmed behind. Afterwards the keyboard is back where it was */
Item {
    id: hold
    property Item of: parent
    property bool on: false
    property Item before: null      /* what had the keyboard */
    property Item under: null       /* the one this lies over, which waits */

    onOnChanged: {
        if(on) {
            before = Window.activeFocusItem
            under = root.keysHeld
            root.keysHeld = hold
            of.forceActiveFocus()
        } else if(root.keysHeld === hold) {
            root.keysHeld = under
            if(before && before.visible) before.forceActiveFocus()
            else of.focus = false
        }
    }
    function has(item) {
        for(var p = item; p; p = p.parent) if(p === of || p === Overlay.overlay) return true
        return false
    }
    Connections {
        target: hold.on && root.keysHeld === hold ? hold.Window.window : null
        function onActiveFocusItemChanged() {
            var item = hold.Window.activeFocusItem
            if(item && item !== hold.Window.contentItem && !hold.has(item)) hold.of.nextItemInFocusChain(true).forceActiveFocus()
        }
    }
}
