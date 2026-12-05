// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board (docs/rotations.md "Screens → The Flight Board", D-340, mockup m21 v4): the clock, a map of every
// rotation ship, then Now (one row per ship), Later today and Earlier today (folded). Rows flip when they change,
// never while Dave records (the model stops refreshing). Hovering a row lights its plane and the other way round; a
// click opens the rotation's page.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic

Item {
    id: page

    required property FlightBoardModel board
    required property string mapTileUrl
    required property string mapCacheDir
    required property string mapUserAgent

    property int hotShip: 0

    signal journeyRequested(int journeyId)

    function hover(airplaneId: int, on: bool): void {
        if (on) page.hotShip = airplaneId
        else if (page.hotShip === airplaneId) page.hotShip = 0
    }

    readonly property var columnLabels: ["SHIP", "FLIGHT", "FROM", "TO", "GATE", "DEP", "ARR"]

    Flickable {
        id: flick

        anchors.fill: parent
        contentHeight: content.implicitHeight + 2 * Theme.pagePadding
        contentWidth: content.width + 2 * Theme.pagePadding
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        ScrollBar.horizontal: ScrollBar {}

        Column {
            id: content

            x: Theme.pagePadding
            y: Theme.pagePadding
            width: Math.max(flick.width - 2 * Theme.pagePadding, Theme.boardMinWidth)
            spacing: Theme.gap14

            Item {
                width: parent.width
                height: clockText.implicitHeight

                Text {
                    id: clockText

                    anchors.right: parent.right
                    text: page.board.clock
                    color: Theme.textSecondary
                    font.family: Theme.boardFontFamily
                    font.pixelSize: Theme.fontSizeBody + 1
                }
            }

            Rectangle {
                id: mapSlot

                width: parent.width
                height: Theme.boardMapHeight
                radius: Theme.radius
                color: Theme.boardBg
            }

            BoardSection {
                width: parent.width
                title: "NOW"
                subtitle: page.board.nowTitle
                labels: page.columnLabels.concat(["STATUS", "EXPECTED", "ROTATION"])
                rows: page.board.now
                hotShip: page.hotShip
                onHovered: (airplaneId, on) => page.hover(airplaneId, on)
                onPicked: journeyId => page.journeyRequested(journeyId)
            }

            BoardSection {
                width: parent.width
                title: "LATER TODAY"
                subtitle: page.board.laterTitle
                labels: page.columnLabels.concat(["REMARKS", "EXP DEP", ""])
                rows: page.board.later
                hotShip: page.hotShip
                onHovered: (airplaneId, on) => page.hover(airplaneId, on)
                onPicked: journeyId => page.journeyRequested(journeyId)
            }

            // Folded by default; its fold lasts for the session (the page is never rebuilt).
            BoardSection {
                width: parent.width
                title: "EARLIER TODAY"
                subtitle: page.board.earlierTitle
                labels: page.columnLabels.concat(["STATUS", "ARRIVED", ""])
                rows: page.board.earlier
                foldable: true
                folded: true
                hotShip: page.hotShip
                onHovered: (airplaneId, on) => page.hover(airplaneId, on)
                onPicked: journeyId => page.journeyRequested(journeyId)
            }
        }
    }
}
