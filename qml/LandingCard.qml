// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The landing on the debrief (D-235, docs/debrief.md section 3): the runway with the touchdown, the stars and the
// points, then tiles for sink, G, bounce, speed against VREF, pitch, bank and wind, and what the next star needs.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    // FlightListModel.summary(row).debrief.landing: {logged, runwayText, stars, pointsText, nextStarText, tiles,
    // drawing}.
    required property var landing

    readonly property bool wide: width >= Theme.landingTilesWidth * 2

    implicitHeight: grid.implicitHeight + 2 * Theme.pagePadding
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    border.width: Theme.borderWidth

    Text {
        anchors.centerIn: parent
        visible: !(card.landing.logged ?? false)
        text: "No touchdown was logged"
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeBody
    }

    GridLayout {
        id: grid

        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        visible: card.landing.logged ?? false
        columns: card.wide ? 2 : 1
        columnSpacing: Theme.pagePadding
        rowSpacing: Theme.gap12

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: Theme.gap12

            RowLayout {
                spacing: Theme.gap14

                Text {
                    text: "THE LANDING" + ((card.landing.runwayText ?? "") !== "" ? " · " + card.landing.runwayText : "")
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    font.weight: Font.DemiBold
                    font.letterSpacing: Theme.labelLetterSpacing
                }

                Row {
                    Text {
                        text: "★".repeat(card.landing.stars ?? 0)
                        color: Theme.starOn
                        font.pixelSize: Theme.fontSizeStars
                        font.letterSpacing: 2
                    }

                    Text {
                        text: "★".repeat(5 - (card.landing.stars ?? 0))
                        color: Theme.starOff
                        font.pixelSize: Theme.fontSizeStars
                        font.letterSpacing: 2
                    }
                }

                Text {
                    text: card.landing.pointsText ?? ""
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            RunwayDrawing {
                Layout.fillWidth: true
                facts: card.landing.drawing ?? ({})
            }
        }

        GridLayout {
            Layout.preferredWidth: card.wide ? Theme.landingTilesWidth : -1
            Layout.fillWidth: !card.wide
            Layout.alignment: Qt.AlignTop
            columns: 4
            columnSpacing: Theme.gap8
            rowSpacing: Theme.gap8

            Repeater {
                model: card.landing.tiles ?? []

                Rectangle {
                    id: tile

                    required property var modelData
                    required property int index

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.columnSpan: tile.modelData.label === "WIND" ? 2 : 1
                    implicitHeight: tileColumn.implicitHeight + 2 * Theme.gap10
                    radius: Theme.radius
                    color: Theme.bg
                    border.color: Theme.border
                    border.width: Theme.borderWidth

                    Column {
                        id: tileColumn

                        anchors.left: parent.left
                        anchors.leftMargin: Theme.gap12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.gap4

                        Text {
                            text: tile.modelData.label
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeLabel
                            font.weight: Font.DemiBold
                            font.letterSpacing: Theme.labelLetterSpacing
                        }

                        Row {
                            spacing: Theme.gap4

                            Text {
                                text: tile.modelData.value
                                color: tile.modelData.over ? Theme.starOn : Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeTitle + 4
                                font.weight: Font.ExtraBold
                            }

                            Text {
                                y: parent.height - height - 2
                                visible: text !== ""
                                text: tile.modelData.unit
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }
                        }
                    }
                }
            }

            Text {
                Layout.columnSpan: 4
                Layout.fillWidth: true
                text: card.landing.nextStarText ?? ""
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}
