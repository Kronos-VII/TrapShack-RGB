import QtQuick
import QtQuick.Controls.Basic

/* A colour as #RRGGBB, to read, copy or type */
Field {
    id: field
    property color value
    signal picked(color c)
    function follow() { if(!activeFocus) text = value.toString().toUpperCase() }
    onValueChanged: follow()
    onActiveFocusChanged: follow()
    Component.onCompleted: follow()
    implicitWidth: px(133)
    font.capitalization: Font.AllUppercase
    maximumLength: 7
    Accessible.name: "Color code"
    validator: RegularExpressionValidator { regularExpression: /#?[0-9A-Fa-f]{0,6}/ }
    onEditingFinished: {
        var t = text.replace("#", "")
        if(t.length === 6) picked("#" + t)
        else text = value.toString().toUpperCase()
    }
}
