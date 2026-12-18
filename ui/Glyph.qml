import QtQuick
import QtQuick.Shapes

Item {
    id: glyph
    property string name
    property color ink: palette.text
    implicitWidth: 20
    implicitHeight: 20
    readonly property var paths: ({
        books: "M3 4h5v16H3z M3 8h5 M11 6v14 M14 5l4-1 4 15-4 1z",
        open: "M12 6Q7 3 2 5V19Q7 17 12 20Q17 17 22 19V5Q17 3 12 6V20",
        check: "M4 12l5 5L20 6",
        heart: "M12 20L4 12C-2 5 7 0 12 7C17 0 26 5 20 12Z",
        mark: "M5 14L16 3l5 5-11 11z M6 15l-3 5h6 M14 20h7",
        folder: "M2 5h8l2 2h10v13H2z",
        tag: "M3 3h9l10 10-9 9L3 12z M8 8h.5",
        search: "M17 10a7 7 0 1 1-14 0a7 7 0 1 1 14 0 M15 15l6 6",
        grid: "M4 4h6v6H4z M14 4h6v6h-6z M4 14h6v6H4z M14 14h6v6h-6z",
        list: "M4 6h1m4 0h11M4 12h1m4 0h11M4 18h1m4 0h11",
        side: "M3 4h18v16H3z M9 4v16",
        plus: "M5 12h14 M12 5v14",
        minus: "M5 12h14",
        close: "M5 5l14 14 M19 5L5 19",
        sort: "M3 6h12 M3 11h9 M3 16h6 M17 11v10m-4-4 4 4 4-4",
        down: "M6 9l6 6 6-6",
        back: "M20 12H4m7-7-7 7 7 7",
        prev: "M15 5l-7 7 7 7",
        next: "M9 5l7 7-7 7",
        more: "M5 12h.3 M12 12h.3 M19 12h.3",
        bookmark: "M6 4h12v17l-6-5-6 5z",
        full: "M4 9V4h5 M15 4h5v5 M20 15v5h-5 M9 20H4v-5",
        sun: "M17 12a5 5 0 1 1-10 0a5 5 0 1 1 10 0 M12 2v2 M12 20v2 M2 12h2 M20 12h2 M5 5l1 1 M18 18l1 1 M5 19l1-1 M18 6l1-1",
        edit: "M4 16L17 3l4 4-13 13H4z M14 6l4 4",
        trash: "M3 6h18 M9 6V3h6v3 M6 6l1 15h10l1-15 M10 10v7 M14 10v7",
        copy: "M8 8h12v13H8z M4 16H3V3h12v1"
    })
    Shape {
        width: 24; height: 24
        transform: Scale { xScale: glyph.width / 24; yScale: glyph.height / 24 }
        ShapePath {
            strokeWidth: glyph.name === "more" ? 3.5 : 1.75
            strokeColor: glyph.ink
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: glyph.paths[glyph.name] || "" }
        }
    }
}
