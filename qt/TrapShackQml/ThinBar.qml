import QtQuick
import QtQuick.Controls.Basic

/* A slim scroll bar that is only there when there is more to see */
ScrollBar {
    policy: size < 1.0 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
    contentItem: Rectangle { implicitWidth: px(5); radius: 2; color: theme.thumb }
}
