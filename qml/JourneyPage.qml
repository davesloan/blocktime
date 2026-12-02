// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's page (milestone 19c, D-314, mockup m19 v4 screen 2): its name, start and state; the tiles; the buttons
// for what it can do now (Edit legs, Pause, Delete and Start, Continue Journey, Your flight or Resume); the ship choice
// or the delete question in their place when open; then the legs on the left and the selected one on the right.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: page

    required property JourneyPageModel model
    required property FlightListModel flights
    required property string mapTileUrl
    required property string mapCacheDir
    required property string mapUserAgent

    signal back()
    signal editLegs(int journeyId)
    signal continueJourney(int airplaneId)
    signal yourFlight()
    signal openFlight(string logFlightId)
    signal flyLeg(int airplaneId, int legIndex)  // a parked ship clicked: the form for that leg (D-317)

    Connections {
        target: page.model

        function onFlyRequested(airplaneId, legIndex) { page.flyLeg(airplaneId, legIndex); }
    }

    readonly property string journeyState: page.model.journeyState
    readonly property color stateColour: page.journeyState === "flying" ? Theme.journey
                                       : page.journeyState === "complete" ? Theme.rotation
                                       : page.journeyState === "paused" ? Theme.warn
                                       : Theme.textSecondary
    readonly property color pillSurface: page.journeyState === "flying" ? Theme.journeySurface
                                       : page.journeyState === "complete" ? Theme.rotationSurface
                                       : page.journeyState === "paused" ? Theme.warnSurface
                                       : Theme.surfaceRaised

    function main() {
        const action = page.model.mainAction;
        if (action === "start" || action === "resume") page.model.chooseShip();
        else if (action === "continue") page.continueJourney(page.model.airplaneId);
        else if (action === "yourFlight") page.yourFlight();
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.gap14

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.gap6

                Text {
                    text: "‹ Journeys"
                    color: backHover.hovered ? Theme.textPrimary : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed

                    HoverHandler {
                        id: backHover

                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: page.back()
                    }
                }

                RowLayout {
                    spacing: Theme.gap12

                    Text {
                        text: page.model.name
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeTitle + 4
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
                                text: "⟲ " + page.model.startIcao
                                color: Theme.textPrimary
                                font.family: Theme.monoFontFamily
                                font.pixelSize: Theme.fontSizeFeed
                            }

                            Text {
                                id: city

                                text: page.model.startCity
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }
                        }
                    }

                    Rectangle {
                        implicitWidth: pill.implicitWidth + 2 * Theme.gap10
                        implicitHeight: Theme.journeyPillHeight
                        radius: Theme.gap6
                        color: page.pillSurface

                        Text {
                            id: pill

                            anchors.centerIn: parent
                            text: page.model.pillText.toUpperCase()
                            color: page.stateColour
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizePill
                            font.weight: Font.Bold
                            font.letterSpacing: Theme.pillLetterSpacing
                        }
                    }
                }

                Text {
                    text: page.model.layoutText
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }
            }

            StatTile {
                label: "Legs"
                value: page.model.legsText
            }

            StatTile {
                label: "Block"
                value: page.model.blockText
            }

            StatTile {
                label: "Profit"
                value: page.model.profitText
                accent: page.model.profitNegative ? Theme.bad : Theme.good
            }
        }

        // The buttons, or the ship choice or delete question in their place.
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap10

            Item {
                Layout.fillWidth: true
            }

            // Buttons
            SecondaryButton {
                visible: !page.model.choosing && !page.model.confirmingDelete && page.model.canEdit
                text: "Edit legs"
                onClicked: page.editLegs(page.model.journeyId)
            }

            SecondaryButton {
                visible: !page.model.choosing && !page.model.confirmingDelete && page.model.canPause
                text: "Pause"
                onClicked: page.model.pause()
            }

            SecondaryButton {
                visible: !page.model.choosing && !page.model.confirmingDelete && page.model.canDelete
                text: "Delete"
                onClicked: page.model.askDelete()
            }

            PrimaryButton {
                visible: !page.model.choosing && !page.model.confirmingDelete && page.model.mainText !== ""
                text: page.model.mainText
                onClicked: page.main()
            }

            // The ship choice (Start, Resume): one button per ship that can, or why none can.
            Text {
                visible: page.model.choosing
                text: page.model.choiceText
                color: page.model.noShipText !== "" ? Theme.warn : Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
                wrapMode: Text.WordWrap
                Layout.maximumWidth: parent.width * 0.6
            }

            Repeater {
                model: page.model.choosing ? page.model.shipChoices : []

                PrimaryButton {
                    required property var modelData

                    text: modelData.text
                    onClicked: page.model.pickShip(modelData.airplaneId)
                }
            }

            SecondaryButton {
                visible: page.model.choosing
                text: "Cancel"
                onClicked: page.model.cancelChoice()
            }

            // Delete asks first.
            ColumnLayout {
                visible: page.model.confirmingDelete
                spacing: Theme.gap2

                Text {
                    text: page.model.deleteQuestion
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                    font.weight: Font.DemiBold
                }

                Text {
                    text: page.model.deleteText
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }
            }

            SecondaryButton {
                visible: page.model.confirmingDelete
                text: "Cancel"
                onClicked: page.model.cancelDelete()
            }

            PrimaryButton {
                visible: page.model.confirmingDelete
                text: "Delete"
                onClicked: page.model.confirmDelete()
            }
        }

        Text {
            visible: page.model.message !== ""
            Layout.alignment: Qt.AlignRight
            text: page.model.message
            color: Theme.bad
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.spacing

            JourneyLegList {
                Layout.preferredWidth: Theme.journeyLegListWidth
                Layout.fillHeight: true
                model: page.model
            }

            JourneyLegPanel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                detail: page.model.detail
                flights: page.flights
                mapTileUrl: page.mapTileUrl
                mapCacheDir: page.mapCacheDir
                mapUserAgent: page.mapUserAgent
                onOpenFlight: logFlightId => page.openFlight(logFlightId)
                onFlyLeg: (legIndex, airplaneId) => page.model.flyLeg(legIndex, airplaneId)
            }
        }
    }
}
