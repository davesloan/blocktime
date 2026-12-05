// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One row of the Flight Board (D-340, mockup m21 v4): nine split-flap cells (SHIP FLIGHT FROM TO GATE DEP ARR STATUS
// TIME), then the rotation's name and layout beside a teal border. With `labels` set it's the header row instead.
// When a cell's text changes after the first fill, only its changed tiles flip; each cell's timer runs only while
// it flips (D-144). DEP and ARR are always dim; STATUS and TIME take the row's tones.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: row

    property var cells: []            // nine strings, unpadded
    property string statusTone: ""    // "", "good", "late", "dim"
    property string timeTone: ""
    property string rotationName
    property string layout
    property int airplaneId: 0
    property bool hot: false
    property var labels: []           // the header row: ten labels, the last over the rotation column

    readonly property bool header: row.labels.length > 0

    signal hovering(bool on)
    signal tapped()

    implicitWidth: cellRow.implicitWidth + 2 * Theme.gap4
    implicitHeight: cellRow.implicitHeight + 2 * Theme.hairline * 2
    radius: Theme.radiusSmall
    color: row.hot && !row.header ? Theme.boardRowHot : "transparent"

    function toneColour(tone: string): color {
        return tone === "good" ? Theme.tileGood
             : tone === "late" ? Theme.tileCost
             : tone === "dim" ? Theme.tileWaiting
             : Theme.tileLabel
    }

    function cellTone(column: int): string {
        if (column === 5 || column === 6) return "dim"
        if (column === 7) return row.statusTone
        if (column === 8) return row.timeTone
        return ""
    }

    component BoardCell: Row {
        id: cell

        required property string text
        required property int tiles
        property color colour: Theme.tileLabel

        // The text the tiles settle on, the text before the latest change, and the flip's tick.
        property string settled: ""
        property string before: ""
        property int tick: 0
        property bool filled: false
        readonly property string target: cell.text.toUpperCase()
        readonly property string flapChars: " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-."

        onTargetChanged: {
            if (!cell.filled) return
            cell.before = cell.flipTimer.running ? cell.before : cell.settled
            cell.settled = cell.target
            cell.tick = 0
            cell.flipTimer.restart()
        }
        Component.onCompleted: {
            cell.settled = cell.target
            cell.before = cell.target
            cell.filled = true
        }

        // The character a tile shows of `s`: a space past its end.
        function at(s: string, i: int): string {
            const c = s.charAt(i)
            return c === "" ? " " : c
        }

        function charAt(i: int): string {
            const ch = cell.at(cell.settled, i)
            if (!cell.flipTimer.running || cell.at(cell.before, i) === ch) return ch
            if (cell.tick >= i * Theme.flapColumnDelay + Theme.boardFlapSteps) return ch
            return cell.flapChars.charAt((cell.tick * 7 + i * 13) % cell.flapChars.length)
        }

        property Timer flipTimer: Timer {
            interval: Theme.flapTickMs
            repeat: true
            onTriggered: {
                cell.tick += 1
                if (cell.tick > cell.tiles * Theme.flapColumnDelay + Theme.boardFlapSteps) stop()
            }
        }

        spacing: Theme.boardTileGap

        Repeater {
            model: cell.tiles

            Rectangle {
                id: tile

                required property int index

                width: Theme.flightTileWidth
                height: Theme.flightTileHeight
                radius: Theme.gap4 - 1
                gradient: Gradient {
                    GradientStop { position: 0.0; color: Theme.tileTop }
                    GradientStop { position: 0.5; color: Theme.tileTop }
                    GradientStop { position: 0.501; color: Theme.tileBottom }
                    GradientStop { position: 1.0; color: Theme.tileBottom }
                }

                Text {
                    anchors.centerIn: parent
                    text: cell.charAt(tile.index)
                    color: cell.colour
                    font.family: Theme.boardFontFamily
                    font.pixelSize: Theme.fontSizeFlightTile
                    font.weight: Font.Bold
                }

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    height: Theme.hairline
                    color: Theme.tileSeam
                }
            }
        }
    }

    Row {
        id: cellRow

        anchors.left: parent.left
        anchors.leftMargin: Theme.gap4
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.boardCellGap

        Repeater {
            model: Theme.boardColumns.length

            Item {
                id: slot

                required property int index
                readonly property int tiles: Theme.boardColumns[slot.index]

                width: slot.tiles * Theme.flightTileWidth + (slot.tiles - 1) * Theme.boardTileGap
                height: row.header ? headerText.implicitHeight : Theme.flightTileHeight

                Text {
                    id: headerText

                    visible: row.header
                    text: row.labels[slot.index] ?? ""
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.3
                }

                Loader {
                    active: !row.header
                    sourceComponent: BoardCell {
                        text: row.cells[slot.index] ?? ""
                        tiles: slot.tiles
                        colour: row.toneColour(row.cellTone(slot.index))
                    }
                }
            }
        }

        // The rotation: its name, and its layout under it.
        Item {
            width: Math.max(Theme.boardRotationMinWidth, row.width - x - Theme.gap4)
            height: row.header ? rotationHeader.implicitHeight : Theme.flightTileHeight

            Text {
                id: rotationHeader

                visible: row.header
                text: row.labels[Theme.boardColumns.length] ?? ""
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                font.weight: Font.DemiBold
                font.letterSpacing: 1.3
            }

            Rectangle {
                visible: !row.header
                width: Theme.accentBarWidth
                height: parent.height
                color: Theme.rotation
            }

            Column {
                visible: !row.header
                anchors.left: parent.left
                anchors.leftMargin: Theme.accentBarWidth + Theme.gap8
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                Text {
                    width: parent.width
                    text: row.rotationName
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: row.layout
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideRight
                }
            }
        }
    }

    HoverHandler {
        enabled: !row.header
        cursorShape: Qt.PointingHandCursor
        onHoveredChanged: row.hovering(hovered)
    }

    TapHandler {
        enabled: !row.header
        onTapped: row.tapped()
    }

    Accessible.role: row.header ? Accessible.Row : Accessible.Button
    Accessible.name: row.header ? "" : row.cells.join(" ")
}
