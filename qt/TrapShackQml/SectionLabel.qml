import QtQuick
import QtQuick.Layouts

Text {
    visible: !root.compact
    Layout.leftMargin: 12
    Layout.topMargin: 18
    Layout.bottomMargin: 6
    color: theme.muted
    font.family: theme.body
    font.pixelSize: 10
    font.weight: Font.DemiBold
    font.letterSpacing: 1.8
}
