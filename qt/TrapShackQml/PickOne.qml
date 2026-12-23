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
    model: options
    currentIndex: at
    displayText: at >= 0 ? options[at].text : other
    onActivated: (i) => { var v = options[i].value; currentIndex = Qt.binding(function() { return at }); if(v !== value) chose(v) }
}
