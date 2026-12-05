// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One of the Flight Board's boards (D-340): its title ("NOW", "6 ships"), optionally folded, a header row and one
// BoardRow per row of a BoardListModel. A row changed in place keeps its delegate, so only its changed cells flip.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: section

    required property string title       // "NOW"
    required property string subtitle    // "6 ships"
    required property var labels         // the header's ten labels
    required property BoardListModel rows
    property bool foldable: false
    property bool folded: false
    property int hotShip: 0

    signal hovered(int airplaneId, bool on)
    signal picked(int journeyId)

    readonly property bool open: !section.foldable || !section.folded

    implicitHeight: body.implicitHeight + 2 * Theme.gap14
    radius: Theme.radius
    color: Theme.boardBg

    Column {
        id: body

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.gap14
        spacing: Theme.boardRowGap

        Item {
            width: parent.width
            height: titleRow.implicitHeight + (section.open && section.rows.count > 0 ? Theme.gap8 : 0)

            Row {
                id: titleRow

                spacing: Theme.gap12
                leftPadding: Theme.gap4

                Text {
                    text: (section.foldable ? (section.folded ? "▸ " : "▾ ") : "") + section.title
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1.7
                }
                Text {
                    text: section.subtitle
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            TapHandler {
                enabled: section.foldable
                onTapped: section.folded = !section.folded
            }
            HoverHandler {
                enabled: section.foldable
                cursorShape: Qt.PointingHandCursor
            }
        }

        BoardRow {
            visible: section.open && section.rows.count > 0
            width: parent.width
            labels: section.labels
        }

        Repeater {
            model: section.open ? section.rows : null

            Item {
                id: entry

                required property var cells
                required property string statusTone
                required property string timeTone
                required property string rotationName
                required property string layout
                required property int airplaneId
                required property int journeyId

                width: body.width
                height: boardRow.implicitHeight

                BoardRow {
                    id: boardRow

                    width: parent.width
                    cells: entry.cells
                    statusTone: entry.statusTone
                    timeTone: entry.timeTone
                    rotationName: entry.rotationName
                    layout: entry.layout
                    airplaneId: entry.airplaneId
                    hot: entry.airplaneId === section.hotShip
                    onHovering: on => section.hovered(entry.airplaneId, on)
                    onTapped: section.picked(entry.journeyId)
                }
            }
        }
    }
}
