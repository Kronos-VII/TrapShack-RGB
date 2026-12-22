import QtQuick

/* How far back a chart looks; the same choice on every page */
Dropdown {
    icon: icons.clock
    readonly property int minutes: root.historyMinutes
    implicitWidth: px(204); implicitHeight: px(38)
    Accessible.name: "Time shown"
    model: [5, 15, 30, 60].map(function(m) { return { text: m === 60 ? "1 Hour" : m + " Minutes", value: m } })
    currentIndex: [5, 15, 30, 60].indexOf(minutes)
    onActivated: (i) => { root.historyMinutes = model[i].value; app.setUiSetting("history_minutes", model[i].value); currentIndex = Qt.binding(function() { return [5, 15, 30, 60].indexOf(minutes) }) }
}
