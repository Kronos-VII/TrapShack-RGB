import QtQuick
import TrapShack 1.0

/* A fan whose blades turn at a speed that follows its RPM */
FanRotor {
    property real size: 64
    width: size; height: size
    color: theme.accent
}
