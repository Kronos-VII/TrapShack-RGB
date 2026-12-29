import QtQuick
import QtQuick.Layouts

/* Coolers and screens need the background service: turned on right here, or a look at why
   it doesn't answer */
EmptyState {
    property string what
    readonly property var s: app.settings
    readonly property bool canStart: s.serviceSupported === true && s.serviceOn !== true
    visible: !screens.reachable
    icon: icons.alert
    title: canStart ? "The background service is off" : "The background service isn't answering"
    text: what + " are run by TrapShack's background service, so they keep going with the app closed. "
        + (canStart ? "Windows asks for permission once, and the app then opens again by itself." : "Settings shows how it is doing.")
    action: s.serviceBusy === true ? "Waiting for Windows…" : canStart ? "Turn It On" : "Open Settings"
    onActed: if(s.serviceBusy !== true) { if(canStart) app.setSetting("serviceOn", true); else root.openSettings("service") }
}
