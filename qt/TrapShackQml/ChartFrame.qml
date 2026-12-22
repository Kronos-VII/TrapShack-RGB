import QtQuick

/* The grid and labels round a chart. xs and ys: [{ at: 0..1, text }];
   what is put inside fills the plot */
Item {
    id: frame
    property var xs: []
    property var ys: []
    property real gutter: px(69)
    property real foot: px(33)
    default property alias content: plot.data
    readonly property alias plot: plot

    Repeater {
        model: frame.ys
        Item {
            y: px(10) + Math.round((1 - modelData.at) * plot.height)
            Rectangle { x: frame.gutter; width: plot.width; height: 1; color: theme.grid }
            Text { width: frame.gutter - px(13); y: -height / 2; horizontalAlignment: Text.AlignRight; text: modelData.text; color: theme.soft; font.family: theme.body; font.pixelSize: px(16); font.features: { "tnum": 1 } }
        }
    }
    Repeater {
        model: frame.xs
        Item {
            x: frame.gutter + Math.round(modelData.at * plot.width)
            Rectangle { y: px(10); width: 1; height: plot.height; color: theme.grid }
            /* The outer labels stay inside the chart */
            Text {
                x: modelData.at > 0.98 ? -width + px(15) : modelData.at < 0.02 ? -px(8) : -width / 2
                y: plot.height + px(18); text: modelData.text; color: theme.soft; font.family: theme.body; font.pixelSize: plot.width < frame.xs.length * 52 ? px(14) : px(16); font.features: { "tnum": 1 }
            }
        }
    }
    Rectangle { x: frame.gutter; y: px(10); width: plot.width + 1; height: plot.height + 1; color: "transparent"; border.color: theme.line }
    Item { id: plot; x: frame.gutter; y: px(10); width: Math.max(1, frame.width - frame.gutter - px(10)); height: Math.max(1, frame.height - frame.foot - px(10)) }
}
