import QtQuick

/* The grid and labels round a chart. xs and ys: [{ at: 0..1, text }];
   what is put inside fills the plot */
Item {
    id: frame
    property var xs: []
    property var ys: []
    property real gutter: 54
    property real foot: 26
    default property alias content: plot.data
    readonly property alias plot: plot

    Repeater {
        model: frame.ys
        Item {
            y: 8 + Math.round((1 - modelData.at) * plot.height)
            Rectangle { x: frame.gutter; width: plot.width; height: 1; color: theme.grid }
            Text { width: frame.gutter - 10; y: -height / 2; horizontalAlignment: Text.AlignRight; text: modelData.text; color: theme.soft; font.family: theme.body; font.pixelSize: 13; font.features: { "tnum": 1 } }
        }
    }
    Repeater {
        model: frame.xs
        Item {
            x: frame.gutter + Math.round(modelData.at * plot.width)
            Rectangle { y: 8; width: 1; height: plot.height; color: theme.grid }
            /* The outer labels stay inside the chart */
            Text {
                x: modelData.at > 0.98 ? -width + 12 : modelData.at < 0.02 ? -6 : -width / 2
                y: plot.height + 14; text: modelData.text; color: theme.soft; font.family: theme.body; font.pixelSize: plot.width < frame.xs.length * 52 ? 12 : 13; font.features: { "tnum": 1 }
            }
        }
    }
    Rectangle { x: frame.gutter; y: 8; width: plot.width + 1; height: plot.height + 1; color: "transparent"; border.color: theme.lineHi }
    Item { id: plot; x: frame.gutter; y: 8; width: Math.max(1, frame.width - frame.gutter - 8); height: Math.max(1, frame.height - frame.foot - 8) }
}
