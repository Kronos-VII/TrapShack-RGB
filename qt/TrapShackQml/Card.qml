import QtQuick

/* Glass card: a faint top-lit gradient, a hairline of light on the top
   edge, and the lighting's colour barely tinting the rim */
Rectangle {
    id: card
    radius: 24
    border.width: 1
    border.color: theme.line
    gradient: Gradient {
        GradientStop { position: 0.0; color: theme.cardHi }
        GradientStop { position: 1.0; color: theme.card }
    }

    GlassSheen { strength: 0.8 }
}
