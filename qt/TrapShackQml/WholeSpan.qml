import QtQuick

/* Beside the time shown: from a stretch looked at closely back to all of it */
Btn {
    implicitWidth: px(42); implicitHeight: px(38); iconSize: px(21)
    icon: icons.undo; tip: "Back to " + root.stretch(root.historyMinutes)
}
