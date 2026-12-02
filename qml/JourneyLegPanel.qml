// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The selected row of a journey's page (milestone 19c, mockup m19 v4 screen 2), from JourneyPageModel.detail: the
// whole loop's map and progress; a flown leg's track, times, ground services and money with Open in Flights; or a leg
// to fly's dotted map, the ships parked at its origin, its load, estimate, ground time and money before fuel. Maps are
// on the dark tiles (D-316); without a map key the whole loop is the LoopMap.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: panel

    required property var detail
    required property FlightListModel flights
    required property string mapTileUrl
    required property string mapCacheDir
    required property string mapUserAgent
    // The legs of the row hovered in the leg list, lit on the whole journey's map (D-320).
    property var highlightLegs: []

    signal openFlight(string logFlightId)
    signal flyLeg(int legIndex, int airplaneId)  // a parked ship clicked (D-317)

    readonly property string kind: panel.detail.kind ?? ""
    // A flown leg's track, from Flights' rows (D-301).
    readonly property int flightRow: panel.kind === "flown" ? panel.flights.rowOf(panel.detail.logFlightId) : -1

    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border
    border.width: Theme.borderWidth

    // A small-caps heading over a list.
    component Heading: Text {
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeLabel
        font.weight: Font.DemiBold
        font.letterSpacing: Theme.labelLetterSpacing
        font.capitalization: Font.AllUppercase
    }

    // Key and value rows: {k, v, estimated, negative, bold}.
    component KvList: GridLayout {
        id: kvList

        property var entries: []
        property bool moneyColours: false

        columns: 2
        columnSpacing: Theme.gap14
        rowSpacing: Theme.gap6

        Repeater {
            model: kvList.entries

            Text {
                required property var modelData
                required property int index

                Layout.row: index
                Layout.column: 0
                Layout.preferredWidth: Theme.journeyPanelKeyWidth
                text: modelData.k
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
                font.weight: modelData.bold === true ? Font.DemiBold : Font.Normal
            }
        }

        Repeater {
            model: kvList.entries

            RowLayout {
                id: value

                required property var modelData
                required property int index

                Layout.row: index
                Layout.column: 1
                spacing: Theme.gap8

                Text {
                    text: value.modelData.v
                    color: !kvList.moneyColours ? Theme.textPrimary
                         : value.modelData.negative === true ? Theme.bad : Theme.good
                    font.family: Theme.monoFontFamily
                    font.pixelSize: Theme.fontSizeBody
                    font.weight: value.modelData.bold === true ? Font.DemiBold : Font.Normal
                }

                Rectangle {
                    visible: value.modelData.estimated === true
                    implicitWidth: est.implicitWidth + 2 * Theme.journeyTagPadding
                    implicitHeight: est.implicitHeight
                    radius: Theme.gap2
                    color: Theme.warnSurface

                    Text {
                        id: est

                        anchors.centerIn: parent
                        text: "ESTIMATED"
                        color: Theme.warn
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLabel - 1
                        font.weight: Font.Bold
                    }
                }
            }
        }
    }

    // The whole journey: its loop, large.
    ColumnLayout {
        visible: panel.kind === "whole"
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.gap10

        LoopMap {
            visible: panel.mapTileUrl === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            legs: panel.detail.mapLegs ?? []
        }

        RouteMap {
            visible: panel.mapTileUrl !== ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radiusSmall
            border.color: Theme.border
            border.width: Theme.borderWidth
            legs: panel.kind === "whole" ? (panel.detail.routeLegs ?? []) : []
            highlight: panel.highlightLegs
            tileUrl: panel.mapTileUrl
            cacheDir: panel.mapCacheDir
            userAgent: panel.mapUserAgent
        }

        Text {
            text: panel.detail.progress ?? ""
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
            font.weight: Font.DemiBold
        }

        Text {
            text: panel.detail.where ?? ""
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeFeed
        }
    }

    // A leg: flown or to fly.
    Flickable {
        visible: panel.kind === "flown" || panel.kind === "toFly"
        anchors.fill: parent
        anchors.margins: Theme.spacing
        contentHeight: leg.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: leg

            width: parent.width
            spacing: Theme.gap10

            RouteMap {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.journeyPanelMapHeight
                radius: Theme.radiusSmall
                border.color: Theme.border
                border.width: Theme.borderWidth
                track: panel.flightRow >= 0 ? panel.flights.track(panel.flightRow) : undefined
                runs: panel.flightRow >= 0 ? panel.flights.trackRuns(panel.flightRow) : []
                legs: panel.kind === "toFly" ? (panel.detail.routeLegs ?? []) : []
                tileUrl: panel.mapTileUrl
                cacheDir: panel.mapCacheDir
                userAgent: panel.mapUserAgent
            }

            Text {
                text: panel.detail.eyebrow ?? ""
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                font.letterSpacing: Theme.labelLetterSpacing
            }

            Text {
                text: panel.detail.title ?? ""
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeJourneyName
                font.weight: Font.DemiBold
            }

            Text {
                text: panel.detail.sub ?? ""
                color: Theme.textSecondary
                font.family: Theme.monoFontFamily
                font.pixelSize: Theme.fontSizeFeed
            }

            // The ships parked at a leg to fly's origin: one that can fly it now is a button (D-317).
            RowLayout {
                visible: panel.kind === "toFly" && (panel.detail.shipsText ?? "") !== ""
                Layout.topMargin: Theme.gap6
                spacing: Theme.gap8

                Text {
                    text: panel.detail.shipsText ?? ""
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                }

                Repeater {
                    model: panel.kind === "toFly" ? (panel.detail.ships ?? []) : []

                    Item {
                        id: ship

                        required property var modelData

                        implicitWidth: ship.modelData.clickable ? flyButton.implicitWidth : dimButton.implicitWidth
                        implicitHeight: flyButton.implicitHeight

                        PrimaryButton {
                            id: flyButton

                            visible: ship.modelData.clickable
                            text: ship.modelData.text
                            onClicked: panel.flyLeg(panel.detail.leg, ship.modelData.airplaneId)
                        }

                        SecondaryButton {
                            id: dimButton

                            visible: !ship.modelData.clickable
                            enabled: false
                            text: ship.modelData.text
                        }
                    }
                }
            }

            // Flown: times and ground on the left, money on the right.
            RowLayout {
                visible: panel.kind === "flown"
                Layout.fillWidth: true
                Layout.topMargin: Theme.gap8
                spacing: Theme.spacing * 2

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    Layout.fillWidth: true
                    spacing: Theme.gap6

                    Heading {
                        text: "Times"
                    }

                    KvList {
                        entries: panel.kind === "flown" ? panel.detail.times : []
                    }

                    Heading {
                        Layout.topMargin: Theme.gap10
                        text: "Ground before it"
                    }

                    KvList {
                        entries: panel.kind === "flown" ? panel.detail.ground : []
                    }
                }

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredWidth: Theme.journeyMoneyColumnWidth
                    spacing: Theme.gap6

                    Heading {
                        text: "Money"
                    }

                    KvList {
                        entries: panel.kind === "flown" ? panel.detail.money : []
                        moneyColours: true
                    }

                    Text {
                        Layout.topMargin: Theme.gap10
                        text: "Open in Flights ›"
                        color: openHover.hovered ? Theme.textPrimary : Theme.accent
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody

                        HoverHandler {
                            id: openHover

                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: panel.openFlight(panel.detail.logFlightId)
                        }
                    }
                }
            }

            // To fly: the load and timing on the left, the money preview on the right.
            RowLayout {
                visible: panel.kind === "toFly"
                Layout.fillWidth: true
                Layout.topMargin: Theme.gap8
                spacing: Theme.spacing * 2

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    Layout.fillWidth: true
                    spacing: Theme.gap6

                    Heading {
                        text: panel.kind === "toFly" ? panel.detail.loadHeading : ""
                    }

                    KvList {
                        entries: panel.kind === "toFly" ? panel.detail.load : []
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.WordWrap
                        text: panel.kind === "toFly" ? panel.detail.loadNote : ""
                        color: Theme.journeyChain
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    Heading {
                        Layout.topMargin: Theme.gap10
                        text: "Block, estimated"
                    }

                    Text {
                        text: panel.kind === "toFly" ? panel.detail.block : ""
                        color: Theme.textPrimary
                        font.family: Theme.monoFontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }

                    Heading {
                        Layout.topMargin: Theme.gap10
                        text: "Ground before it"
                    }

                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: panel.kind === "toFly" ? panel.detail.ground : ""
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }
                }

                ColumnLayout {
                    Layout.alignment: Qt.AlignTop
                    Layout.preferredWidth: Theme.journeyMoneyColumnWidth
                    spacing: Theme.gap6

                    Heading {
                        text: panel.kind === "toFly" ? panel.detail.moneyHeading : ""
                    }

                    KvList {
                        entries: panel.kind === "toFly" ? panel.detail.money : []
                        moneyColours: true
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.WordWrap
                        text: panel.kind === "toFly" ? panel.detail.moneyNote : ""
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
        }
    }
}
