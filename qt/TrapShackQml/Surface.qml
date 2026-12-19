import QtQuick
import TrapShack 1.0

/* The body of a panel, button or tab: fills what it is put in, its glow
   and shadow reaching a little past it */
SurfaceArt {
    anchors.fill: parent
    anchors.margins: -12
    radius: theme.r
    accent: theme.accent
}
