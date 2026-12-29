import QtQuick

/* Where devices would be: that there are none, and what to do about it */
Column {
    property alias text: words.text
    anchors.centerIn: parent
    spacing: px(16)
    Text { id: words; anchors.horizontalCenter: parent.horizontalCenter; color: theme.text2; font.family: theme.body; font.pixelSize: theme.fontText }
    Row {
        visible: !root.scanShown
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: px(12)
        Btn { text: "Look Again"; icon: icons.refresh; implicitHeight: px(38); enabled: !app.userScan; onClicked: app.rescan() }
        Btn { text: "Add Device"; icon: icons.plus; implicitHeight: px(38); onClicked: root.addDevice() }
    }
}
