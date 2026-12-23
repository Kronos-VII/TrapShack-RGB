import QtQuick
import QtQuick.Layouts

/* The profile that is on: pick another, save, rename, copy or delete one */
Row {
    id: tools
    property bool wide: true
    property string title: "Lighting Profile"
    readonly property int active: app.profiles.findIndex(function(p) { return p.active })
    readonly property string current: active >= 0 ? app.profiles[active].name : ""
    spacing: px(13)

    Rectangle { visible: tools.wide; width: 1; height: px(52); color: Qt.rgba(1, 1, 1, 0.14); anchors.verticalCenter: parent.verticalCenter }
    BarTitle { visible: tools.wide; leftPadding: px(20); rightPadding: px(8); anchors.verticalCenter: parent.verticalCenter; icon: icons.layers; text: tools.title }
    Dropdown {
        anchors.verticalCenter: parent.verticalCenter
        width: px(tools.wide ? 245 : 190); height: px(43)
        enabled: app.profiles.length > 0; opacity: enabled ? 1 : 0.4
        Accessible.name: tools.title
        model: app.profiles.map(function(p) { return { text: p.name, value: p.name } })
        currentIndex: tools.active
        displayText: tools.current !== "" ? tools.current : app.profiles.length > 0 ? "No profile on" : "None saved yet"
        onActivated: (i) => { app.applyProfile(model[i].value); currentIndex = Qt.binding(function() { return tools.active }) }
    }
    Repeater {
        model: [ { icon: icons.plus, name: "Save as a profile", needs: false }, { icon: icons.edit, name: "Rename", needs: true },
                 { icon: icons.copy, name: "Copy", needs: true }, { icon: icons.trash, name: "Delete", needs: true } ]
        Btn {
            anchors.verticalCenter: parent.verticalCenter
            width: px(42); height: px(42)
            icon: modelData.icon; tip: modelData.name
            enabled: !modelData.needs || tools.current !== ""
            onClicked: {
                if(index === 0) root.saveLights()
                else if(index === 1) sheets.rename(tools.current)
                else if(index === 2) app.copyProfile(tools.current)
                else sheets.remove(tools.current)
            }
        }
    }

    ProfileSheets { id: sheets }
}
