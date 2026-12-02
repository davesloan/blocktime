// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One journey on the Journeys list (D-307, mockup m19 v4 screen 1): the name, the start badge and the layout, the leg
// bar, the progress and where it stands; on the right the loop's mini map with the status pill under it. A click opens
// the journey's page (19c, D-314); Clone This Journey under the pill opens New Journey filled from it (D-316).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    // JourneyListModel's roles
    required property var journeyId
    required property string name
    required property string startIcao
    required property string startCity
    required property string layoutName
    required property string journeyState
    required property string pillText
    required property string progressText
    required property string distanceText
    required property string whereText
    required property var legBar
    required property var mapLegs

    readonly property color stateColour: card.journeyState === "flying" ? Theme.journey
                                       : card.journeyState === "complete" ? Theme.rotation
                                       : card.journeyState === "paused" ? Theme.warn
                                       : Theme.textSecondary
    readonly property color pillSurface: card.journeyState === "flying" ? Theme.journeySurface
                                       : card.journeyState === "complete" ? Theme.rotationSurface
                                       : card.journeyState === "paused" ? Theme.warnSurface
                                       : Theme.surfaceRaised
    readonly property color legColour: card.journeyState === "complete" ? Theme.rotation : Theme.journey

    signal clicked(int journeyId)
    signal cloneRequested(int journeyId)

    implicitHeight: Math.max(body.implicitHeight, side.implicitHeight) + 2 * Theme.gap14
    color: cardHover.hovered ? Theme.surfaceHover : Theme.surface
    radius: Theme.radius
    border.color: Theme.border
    border.width: Theme.borderWidth

    HoverHandler {
        id: cardHover

        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: card.clicked(card.journeyId)
    }

    // The state's bar down the left edge (none while planned).
    Rectangle {
        visible: card.journeyState !== "planned"
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Theme.accentBarWidth
        radius: Theme.legBarRadius
        color: card.stateColour
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.spacing
        anchors.rightMargin: Theme.spacing
        anchors.topMargin: Theme.gap14
        anchors.bottomMargin: Theme.gap14
        spacing: Theme.spacing

        ColumnLayout {
            id: body

            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.gap10

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap12

                Text {
                    text: card.name
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeJourneyName
                    font.weight: Font.DemiBold
                }

                // "⟲ KBOS Boston": where it starts and ends.
                Rectangle {
                    implicitWidth: badge.implicitWidth + 2 * Theme.gap8
                    implicitHeight: badge.implicitHeight + 2 * Theme.gap2
                    radius: Theme.gap6
                    color: Theme.surfaceRaised
                    border.color: Theme.border
                    border.width: Theme.borderWidth

                    Row {
                        id: badge

                        anchors.centerIn: parent
                        spacing: Theme.gap6

                        Text {
                            anchors.baseline: city.baseline
                            text: "⟲ " + card.startIcao
                            color: Theme.textPrimary
                            font.family: Theme.monoFontFamily
                            font.pixelSize: Theme.fontSizeFeed
                        }

                        Text {
                            id: city

                            text: card.startCity
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: card.layoutName
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }
            }

            LegBar {
                Layout.fillWidth: true
                legs: card.legBar
                flownColour: card.legColour
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap12

                Text {
                    textFormat: Text.StyledText
                    text: "<b><font color=\"" + Theme.textPrimary + "\">" + card.progressText + "</font></b>"
                          + card.distanceText
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }

                Item {
                    Layout.fillWidth: true
                }

                Text {
                    text: card.whereText
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                    elide: Text.ElideRight
                    Layout.maximumWidth: body.width / 2
                }
            }
        }

        ColumnLayout {
            id: side

            Layout.preferredWidth: Theme.journeyCardMapWidth
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.gap8

            LoopMap {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.journeyCardMapHeight
                legs: card.mapLegs
                flownColour: card.legColour
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: Theme.journeyPillHeight
                radius: Theme.gap6
                color: card.pillSurface

                Text {
                    anchors.centerIn: parent
                    text: card.pillText.toUpperCase()
                    color: card.stateColour
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizePill
                    font.weight: Font.Bold
                    font.letterSpacing: Theme.pillLetterSpacing
                }
            }

            // The button takes its own press, so the card's TapHandler doesn't open the page too.
            SecondaryButton {
                Layout.fillWidth: true
                text: "Clone This Journey"
                onClicked: card.cloneRequested(card.journeyId)
            }
        }
    }
}
