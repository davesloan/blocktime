// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The dashboard's header (docs/dashboard.md, D-151, D-180, D-184; redesigned in milestone 20,
// docs/dashboard-redesign.md, mockup docs/mockups/m20-header-map.html): the flight and the airline with the block
// clock, then the origin, the flight between them and the destination. No route line: the live map beside the header
// shows the progress, and the phase pill and status lines run under both (PhaseBand). Data from DashboardHeader.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    required property DashboardHeader header

    // View Dispatch Report (D-233): Your Flight's accepted flight, not the replay's.
    property bool reportAvailable: false

    signal reportRequested()

    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border
    border.width: Theme.borderWidth
    implicitHeight: column.implicitHeight + 2 * Theme.headerPadding

    // The punctuality line's colour (D-192): early green, delayed red, on time as the other lines.
    function punctualityColor(kind: string): color {
        return kind === "early" ? Theme.good : kind === "delayed" ? Theme.bad : Theme.textSecondary
    }

    // An airport: its code with the airplane glyph, the name on one line (cut with …), then the times. Both blocks sit
    // at the same top, so the codes are level (Dave).
    component AirportBlock: ColumnLayout {
        id: block

        property string glyph
        property real glyphRotation: 0
        property string code
        property string name
        property string line
        // Under the line: On time / Early / Delayed on the destination (D-192), in its colour.
        property string subLine
        property color subLineColor: Theme.textSecondary
        property bool alignRight: false

        spacing: 0

        Row {
            Layout.alignment: block.alignRight ? Qt.AlignRight : Qt.AlignLeft
            layoutDirection: block.alignRight ? Qt.RightToLeft : Qt.LeftToRight
            spacing: Theme.gap10

            Text {
                text: block.code
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeAirportCode
                font.weight: Font.Bold
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: block.glyph
                rotation: block.glyphRotation
                color: Theme.textSecondary
                font.family: Theme.iconFontFamily
                font.pixelSize: Theme.fontSizeAirportIcon
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: block.alignRight ? Text.AlignRight : Text.AlignLeft
            text: block.name
            color: Theme.textSecondary
            elide: Text.ElideRight
            maximumLineCount: 1
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeSmall
        }

        Text {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap6
            horizontalAlignment: block.alignRight ? Text.AlignRight : Text.AlignLeft
            text: block.line
            color: Theme.textPrimary
            wrapMode: Text.WordWrap  // "Arrived 3:28 PM · Gate A1" keeps its gate at half width
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeFeed
        }

        Text {
            Layout.fillWidth: true
            visible: block.subLine !== ""
            horizontalAlignment: block.alignRight ? Text.AlignRight : Text.AlignLeft
            text: block.subLine
            color: block.subLineColor
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeFeed
            font.weight: Font.DemiBold
        }
    }

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: Theme.headerPadding
        spacing: Theme.headerRowGap

        // 1. The flight, the airline and the clock on one line; the name takes what's left, centred, cut with … if it
        // must be.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.headerAirlineHeight
            spacing: Theme.gap10

            Text {
                text: card.header.airlineIcao + " " + card.header.flightNumber
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeHeaderIcao
                font.weight: Font.Bold
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: card.header.airlineName
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeHeaderAirline
                font.weight: Font.DemiBold
            }

            Rectangle {
                implicitWidth: clock.implicitWidth + 2 * Theme.gap14
                implicitHeight: Theme.headerClockPillHeight
                radius: height / 2
                color: "transparent"
                border.color: card.header.clockIsPlan ? Theme.textMuted : Theme.textSecondary
                border.width: Theme.borderWidth

                Text {
                    id: clock

                    anchors.centerIn: parent
                    text: card.header.clockIsPlan ? "Plan " + card.header.clockText : card.header.clockText
                    color: card.header.clockIsPlan ? Theme.textSecondary : Theme.textPrimary
                    font.family: Theme.monoFontFamily
                    font.pixelSize: Theme.fontSizeHeaderClock
                }
            }
        }

        // 2. The origin, the flight between them and the destination, all from the same top.
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing

            AirportBlock {
                Layout.fillWidth: true
                Layout.preferredWidth: 1  // the two ends share what the middle leaves
                Layout.alignment: Qt.AlignTop
                glyph: ""  // Airplane, nose up for the departure
                glyphRotation: -45
                code: card.header.originIcao
                name: card.header.originName
                line: card.header.originLine
            }

            Column {
                Layout.alignment: Qt.AlignTop

                component MidLine: Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: text !== ""
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                }

                MidLine {
                    text: card.header.flightText
                    color: Theme.textSecondary
                }
                MidLine {
                    text: card.header.citiesText
                    color: Theme.textMuted
                }
                // The journey leg being flown (D-314): "Around the World · leg 14 of 32".
                MidLine {
                    text: card.header.journeyText
                    color: Theme.journey
                    font.pixelSize: Theme.fontSizeSmall
                }
                MidLine {
                    topPadding: Theme.gap4
                    text: card.header.distanceText
                    color: Theme.textSecondary
                }
                // "FL370 · M.78" on a line of its own (milestone 20).
                MidLine {
                    text: card.header.altitudeSpeedText
                    color: Theme.textSecondary
                }
                // View Dispatch Report under the flight: at half the page's width the airline line has no room for it.
                Item {
                    width: 1
                    height: Theme.gap10
                    visible: card.reportAvailable
                }
                SecondaryButton {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: card.reportAvailable
                    text: "View Dispatch Report"
                    onClicked: card.reportRequested()
                }
            }

            AirportBlock {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
                alignRight: true
                glyph: ""  // Airplane, nose down for the arrival
                glyphRotation: 45
                code: card.header.destinationIcao
                name: card.header.destinationName
                line: card.header.destinationLine
                subLine: card.header.punctualityText
                subLineColor: card.punctualityColor(card.header.punctuality)
            }
        }
    }
}
