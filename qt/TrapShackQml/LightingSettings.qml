import QtQuick
import QtQuick.Layouts

/* How effects reach the devices: on RGB Lighting and in Settings */
ColumnLayout {
    Layout.fillWidth: true
    spacing: 0
    SettingRow { title: "Sync effects across all devices"; text: "Keeps moving effects in step on every device, whatever the brand. Uses a little CPU while one plays. Lian Li wireless devices keep their own timing."
        Toggle { checked: app.settings.syncEffects === true; onToggled: (on) => app.setSetting("syncEffects", on) } }
    SettingRow { title: "Show every effect on every device"; text: "When a device doesn't have an effect built in, TrapShack draws it so everything matches. Off uses the closest built-in one, which costs nothing."
        Toggle { checked: app.settings.fillIn === true; onToggled: (on) => app.setSetting("fillIn", on) } }
}
