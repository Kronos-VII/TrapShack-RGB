import QtQuick

/* A quiet dark panel with a hairline of light along its top edge */
Rectangle {
    radius: 24
    border.width: 1
    border.color: theme.line
    color: theme.card

    GlassSheen { }
}
