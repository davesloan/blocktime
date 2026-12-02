// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Fleet screen (D-241, docs/fleet.md): the airline as a character sheet on the left (slots open, the next slot,
// hours, cash, leases, its notices) and its slots on the right: a card per airplane in lease order, the empty slots
// ("+ Add aircraft") and the locked ones with the hours that open them.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page

    required property FleetModel fleet
    required property AddAircraftModel addAircraft
    required property AircraftModel aircraft

    signal flyRequested(int airplaneId)
    signal continueRequested()
    signal continueJourneyRequested(int airplaneId)

    // 0 the slots, 1 Add Aircraft, 2 an airplane's screen.
    property int view: 0

    function openAircraft(airplaneId) {
        if (aircraftPage.show(airplaneId)) page.view = 2;
    }

    function openAdd() {
        page.addAircraft.clear();
        page.view = 1;
    }

    Connections {
        target: page.addAircraft

        function onLeased() { page.view = 0; }
    }

    AddAircraftPage {
        anchors.fill: parent
        visible: page.view === 1
        model: page.addAircraft
        onBack: page.view = 0
    }

    AircraftPage {
        id: aircraftPage

        anchors.fill: parent
        visible: page.view === 2
        model: page.aircraft
        onBack: page.view = 0
    }

    component Stat: RowLayout {
        id: stat

        required property string label
        required property string value

        Layout.fillWidth: true

        Text {
            Layout.fillWidth: true
            text: stat.label
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        Text {
            text: stat.value
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacing
        visible: page.view === 0

        // The airline: the character.
        Rectangle {
            Layout.preferredWidth: Theme.fleetPanelWidth
            Layout.alignment: Qt.AlignTop
            implicitHeight: panel.implicitHeight + 2 * Theme.spacing
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.border
            border.width: Theme.borderWidth

            ColumnLayout {
                id: panel

                anchors.fill: parent
                anchors.margins: Theme.spacing
                spacing: Theme.gap14

                RowLayout {
                    spacing: Theme.gap12

                    Rectangle {
                        implicitWidth: Theme.fleetLogoSize
                        implicitHeight: Theme.fleetLogoSize
                        radius: Theme.radius
                        color: Theme.accent

                        Text {
                            anchors.centerIn: parent
                            text: page.fleet.airlineCode
                            color: Theme.textOnAccent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.Bold
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.gap2

                        Text {
                            Layout.fillWidth: true
                            text: page.fleet.airlineName
                            elide: Text.ElideRight
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeFleetTitle
                            font.weight: Font.DemiBold
                        }

                        Text {
                            text: page.fleet.airlineCode + " · " + page.fleet.callsign
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }

                ColumnLayout {
                    spacing: Theme.gap2

                    Text {
                        text: "Slots open"
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    Text {
                        textFormat: Text.StyledText
                        text: page.fleet.slotsOpen + " <font color=\"" + Theme.textSecondary + "\">/ "
                              + page.fleet.slotsMax + "</font>"
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeFleetLevel
                        font.weight: Font.Bold
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gap6

                    Stat {
                        label: "Next slot"
                        value: page.fleet.nextSlotText
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: Theme.progressBarHeight
                        radius: height / 2
                        color: Theme.surfaceRaised
                        border.color: Theme.border
                        border.width: Theme.borderWidth

                        Rectangle {
                            width: parent.width * page.fleet.nextSlotProgress
                            height: parent.height
                            radius: parent.radius
                            color: Theme.accent
                        }
                    }
                }

                // The pilot logbook (D-293, D-299; Dave's stat tiles): flights, hours and average block in total, a bar
                // split by family hours, and the longest flight. Its hours are the Next slot bar's.
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gap8

                    Text {
                        text: "LOGBOOK"
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLabel
                        font.weight: Font.DemiBold
                        font.letterSpacing: Theme.labelLetterSpacing
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.gap8

                        Repeater {
                            model: [
                                {"label": "Flights", "value": page.fleet.logbookRows[2].flights},
                                {"label": "Hours", "value": page.fleet.logbookRows[2].hours},
                                {"label": "Avg block", "value": page.fleet.logbookRows[2].average}
                            ]

                            Rectangle {
                                id: logbookTile

                                required property var modelData

                                Layout.fillWidth: true
                                Layout.preferredWidth: 1  // three equal tiles
                                implicitHeight: tileText.implicitHeight + 2 * Theme.gap8
                                radius: Theme.radiusSmall
                                color: Theme.surfaceRaised
                                border.color: Theme.border
                                border.width: Theme.borderWidth

                                ColumnLayout {
                                    id: tileText

                                    anchors.fill: parent
                                    anchors.margins: Theme.gap8
                                    spacing: Theme.gap2

                                    Text {
                                        text: logbookTile.modelData.label
                                        color: Theme.textSecondary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeSmall
                                    }

                                    Text {
                                        text: logbookTile.modelData.value
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeLogbookTile
                                        font.weight: Font.Bold
                                    }
                                }
                            }
                        }
                    }

                    // The bar split by family hours: 737 then 777; empty until the first flight. clip ignores
                    // radius, so each segment rounds its own outer corners (and its inner ones when it fills the bar).
                    Rectangle {
                        id: splitBar
                        readonly property real share737: page.fleet.logbookRows[0].share
                        readonly property real share777: page.fleet.logbookRows[1].share
                        readonly property real ends: height / 2

                        Layout.fillWidth: true
                        Layout.topMargin: Theme.gap4
                        implicitHeight: Theme.progressBarHeight
                        radius: ends
                        color: Theme.surfaceRaised

                        Row {
                            anchors.fill: parent

                            Rectangle {
                                width: parent.width * splitBar.share737
                                height: parent.height
                                color: Theme.logbook737
                                topLeftRadius: splitBar.ends
                                bottomLeftRadius: splitBar.ends
                                topRightRadius: splitBar.share777 > 0 ? 0 : splitBar.ends
                                bottomRightRadius: splitBar.share777 > 0 ? 0 : splitBar.ends
                            }

                            Rectangle {
                                width: parent.width * splitBar.share777
                                height: parent.height
                                color: Theme.logbook777
                                topLeftRadius: splitBar.share737 > 0 ? 0 : splitBar.ends
                                bottomLeftRadius: splitBar.share737 > 0 ? 0 : splitBar.ends
                                topRightRadius: splitBar.ends
                                bottomRightRadius: splitBar.ends
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            Layout.fillWidth: true
                            text: page.fleet.logbookRows[0].splitText
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Text {
                            text: page.fleet.logbookRows[1].splitText
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: Theme.gap4
                        visible: page.fleet.longestRoute !== ""
                        spacing: Theme.gap2

                        Stat {
                            label: "Longest"
                            value: page.fleet.longestRoute
                        }

                        Text {
                            Layout.alignment: Qt.AlignRight
                            text: page.fleet.longestAirplane
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }

                Stat {
                    label: "Cash"
                    value: page.fleet.cashText
                }

                // The airline's notices, one line each: a missing config file, no airport data.
                Repeater {
                    model: page.fleet.notices

                    Text {
                        required property string modelData

                        Layout.fillWidth: true
                        text: modelData
                        color: Theme.warn
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
        }

        // The slots: the gear.
        Flickable {
            id: slots

            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: slotColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: slotColumn

                width: slots.width
                spacing: Theme.gap12

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.gap12

                    Repeater {
                        model: page.fleet

                        FleetCard {
                            onMainClicked: {
                                if (button === "Continue Flight") page.continueRequested();
                                else if (group === "journey") page.continueJourneyRequested(airplaneId);
                                else page.flyRequested(airplaneId);
                            }
                            onManageClicked: page.openAircraft(airplaneId)
                        }
                    }

                    Repeater {
                        model: page.fleet.emptySlots

                        Item {
                            implicitWidth: Theme.fleetCardWidth
                            implicitHeight: Theme.fleetCardHeight

                            Shape {
                                anchors.fill: parent
                                preferredRendererType: Shape.CurveRenderer

                                ShapePath {
                                    strokeColor: emptyArea.containsMouse ? Theme.accent : Theme.slotEmptyBorder
                                    strokeWidth: Theme.emptySlotBorderWidth
                                    strokeStyle: ShapePath.DashLine
                                    dashPattern: [Theme.dashLength, Theme.dashLength]
                                    fillColor: "transparent"

                                    PathRectangle {
                                        x: Theme.emptySlotBorderWidth / 2
                                        y: Theme.emptySlotBorderWidth / 2
                                        width: Theme.fleetCardWidth - Theme.emptySlotBorderWidth
                                        height: Theme.fleetCardHeight - Theme.emptySlotBorderWidth
                                        radius: Theme.radius
                                    }
                                }
                            }

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: Theme.gap4

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "+"
                                    color: emptyArea.containsMouse ? Theme.textPrimary : Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizePlus
                                    font.weight: Font.Light
                                }

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "Add aircraft"
                                    color: emptyArea.containsMouse ? Theme.textPrimary : Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeBody
                                }
                            }

                            MouseArea {
                                id: emptyArea

                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.openAdd()
                            }
                        }
                    }
                }

                // The locked slots: the hours that open them, the next one amber; then how many more.
                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.gap8
                    visible: page.fleet.lockedSlotHours.length > 0

                    Repeater {
                        model: page.fleet.lockedSlotHours.slice(0, Theme.lockedTilesShown)

                        Rectangle {
                            id: tile

                            required property int modelData
                            required property int index

                            implicitWidth: Theme.lockedTileWidth
                            implicitHeight: Theme.lockedTileHeight
                            radius: Theme.radius
                            color: Theme.slotLockedBg
                            border.color: tile.index === 0 ? Theme.slotNextBorder : Theme.slotLockedBorder
                            border.width: Theme.borderWidth

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: Theme.gap2

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: ""  // Lock
                                    color: tile.index === 0 ? Theme.warn : Theme.textMuted
                                    font.family: Theme.iconFontFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                }

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: tile.modelData + " h"
                                    color: tile.index === 0 ? Theme.warn : Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                }
                            }
                        }
                    }

                    Rectangle {
                        visible: page.fleet.lockedSlotHours.length > Theme.lockedTilesShown
                        implicitWidth: Theme.lockedTileWidth
                        implicitHeight: Theme.lockedTileHeight
                        radius: Theme.radius
                        color: Theme.slotLockedBg
                        border.color: Theme.slotLockedBorder
                        border.width: Theme.borderWidth

                        Text {
                            anchors.centerIn: parent
                            text: "+" + (page.fleet.lockedSlotHours.length - Theme.lockedTilesShown) + " more"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }
        }
    }
}
