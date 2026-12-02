// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's legs on its page (milestone 19c, mockup m19 v4 screen 2): "Whole journey", then the legs in order; early
// flown legs folded into one row, a connecting chain under an amber heading with an amber line down its legs. The next
// leg has the journey's edge, the selected row the accent's. A leg to fly lists the ships parked at its origin; one
// that can fly it now is a link that flies it (D-317). Rows come from JourneyPageModel.rows.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: list

    required property JourneyPageModel model
    // The row under the mouse, and the legs it lights up on the whole journey's map: its chain's if it's in one (D-320).
    property int hoveredRow: -1
    readonly property var hoveredLegs: hoveredRow >= 0 && hoveredRow < view.count
                                       ? (model.rows[hoveredRow].group ?? []) : []

    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border
    border.width: Theme.borderWidth

    ListView {
        id: view

        anchors.fill: parent
        anchors.margins: Theme.gap8
        clip: true
        spacing: Theme.gap2
        model: list.model.rows
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        // The selected row in view when the page opens or a fold opens.
        Connections {
            target: list.model

            function onChanged() { view.positionViewAtIndex(list.model.selectedRow, ListView.Contain); }
        }

        delegate: Rectangle {
            id: row

            required property var modelData
            required property int index

            readonly property string kind: row.modelData.kind
            readonly property bool isLeg: row.kind === "leg"
            readonly property bool selected: row.index === list.model.selectedRow
            readonly property bool next: row.isLeg && row.modelData.state === "next"
            readonly property var ships: row.isLeg ? (row.modelData.ships ?? []) : []

            width: ListView.view.width - Theme.gap10
            height: !row.isLeg ? Theme.journeyHeadingRowHeight
                  : row.ships.length > 0 ? Theme.journeyLegShipsRowHeight : Theme.journeyLegRowHeight
            radius: Theme.radiusSmall
            color: row.selected ? Theme.surfaceRaised
                 : row.next ? Theme.journeySurface
                 : hover.hovered && row.kind !== "chain" ? Theme.surfaceHover : "transparent"

            HoverHandler {
                id: hover

                onHoveredChanged: {
                    if (hovered) list.hoveredRow = row.index;
                    else if (list.hoveredRow === row.index) list.hoveredRow = -1;
                }
            }

            TapHandler {
                enabled: row.kind !== "chain"
                onTapped: list.model.select(row.index)
            }

            // The next or selected leg's edge.
            Rectangle {
                visible: row.selected || row.next
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Theme.journeyRowEdgeWidth
                color: row.selected ? Theme.accent : Theme.journey
            }

            // A connecting chain's line, down its legs.
            Rectangle {
                visible: row.isLeg && row.modelData.inChain === true
                x: Theme.gap8
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Theme.journeyChainLineWidth
                color: Theme.journeyChain
            }

            // Whole journey, the fold and a chain's heading.
            Text {
                visible: !row.isLeg
                anchors.left: parent.left
                anchors.leftMargin: Theme.gap14
                anchors.verticalCenter: parent.verticalCenter
                text: row.kind === "whole" ? "Whole journey" : (row.modelData.text ?? "")
                color: row.kind === "chain" ? Theme.journeyChain
                     : row.kind === "fold" ? Theme.textSecondary : Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: row.kind === "chain" ? Theme.fontSizeLabel : Theme.fontSizeBody
                font.weight: row.kind === "whole" ? Font.DemiBold : Font.Normal
                font.letterSpacing: row.kind === "chain" ? Theme.pillLetterSpacing : 0
            }

            RowLayout {
                visible: row.isLeg
                anchors.fill: parent
                anchors.leftMargin: row.isLeg && row.modelData.inChain === true
                                    ? Theme.gap14 + Theme.journeyChainIndent : Theme.gap14
                anchors.rightMargin: Theme.gap10
                spacing: Theme.gap10

                Text {
                    Layout.preferredWidth: Theme.legSeqWidth
                    text: row.isLeg ? row.modelData.seq : ""
                    color: Theme.textSecondary
                    font.family: Theme.monoFontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gap2

                    RowLayout {
                        spacing: Theme.gap6

                        Text {
                            text: row.isLeg ? row.modelData.route : ""
                            color: row.isLeg && row.modelData.state === "todo" ? Theme.textSecondary : Theme.textPrimary
                            font.family: Theme.monoFontFamily
                            font.pixelSize: Theme.fontSizeBody
                        }

                        Rectangle {
                            visible: row.isLeg && row.modelData.connecting === true
                            implicitWidth: conn.implicitWidth + 2 * Theme.journeyTagPadding
                            implicitHeight: conn.implicitHeight
                            radius: Theme.gap2
                            color: "transparent"
                            border.color: Theme.journeyChain
                            border.width: Theme.borderWidth

                            Text {
                                id: conn

                                anchors.centerIn: parent
                                text: "CONN"
                                color: Theme.journeyChain
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeLabel - 1
                                font.weight: Font.Bold
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: row.isLeg ? row.modelData.sub : ""
                        color: row.next ? Theme.journey : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideRight
                    }

                    // The ships parked at its origin: accent links when they can fly it now, else muted.
                    Row {
                        visible: row.ships.length > 0
                        spacing: Theme.gap10

                        Repeater {
                            model: row.ships

                            Text {
                                id: shipLink

                                required property var modelData

                                text: shipLink.modelData.text
                                color: !shipLink.modelData.clickable ? Theme.textMuted
                                     : linkArea.containsMouse ? Theme.textPrimary : Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                                font.weight: Font.DemiBold

                                // A MouseArea takes the press, so the row isn't selected too.
                                MouseArea {
                                    id: linkArea

                                    anchors.fill: parent
                                    enabled: shipLink.modelData.clickable
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: list.model.flyLeg(row.modelData.leg, shipLink.modelData.airplaneId)
                                }
                            }
                        }
                    }
                }

                Text {
                    text: row.isLeg ? row.modelData.money : ""
                    color: row.isLeg && row.modelData.moneyNegative === true ? Theme.bad : Theme.good
                    font.family: Theme.monoFontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }
            }
        }
    }
}
