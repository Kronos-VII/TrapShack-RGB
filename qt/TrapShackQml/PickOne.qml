import QtQuick

/* A dropdown that shows a value kept elsewhere and asks for another */
Dropdown {
    id: pick
    property var options: []                /* { text, value } */
    property var value
    property string name
    property string other: ""               /* shown when the value is none of them */
    signal chose(var value)
    readonly property int at: options.findIndex(function(o) { return o.value === pick.value })
    opacity: enabled ? 1 : 0.4
    Accessible.name: name
    /* An open list holds still, also where its readings change every second. A new
       model puts the index back to the first, so it is asked for again */
    Binding on model { when: !pick.popup.visible; value: pick.options; restoreMode: Binding.RestoreNone }
    onModelChanged: follow()
    function follow() { currentIndex = Qt.binding(function() { return at }) }
    currentIndex: at
    displayText: at >= 0 ? options[at].text : other
    onActivated: (i) => { var v = model[i].value; follow(); if(v !== value) chose(v) }
}
