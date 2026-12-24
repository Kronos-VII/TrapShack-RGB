import QtQuick

/* How far back a chart looks; the same choice on every page */
Dropdown {
    icon: icons.clock
    readonly property int minutes: root.historyMinutes
    readonly property var choices: [5, 15, 30, 60, 360, 1440]
    implicitWidth: px(204); implicitHeight: px(38)
    Accessible.name: "Time shown"
    model: choices.map(function(m) { return { text: root.stretch(m), value: m } })
    currentIndex: choices.indexOf(minutes)
    onActivated: (i) => { root.historyMinutes = model[i].value; app.setUiSetting("history_minutes", model[i].value); currentIndex = Qt.binding(function() { return choices.indexOf(minutes) }) }
}
