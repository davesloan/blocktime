// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The live map beside the header (milestone 20, docs/dashboard-redesign.md, D-324): CARTO's dark tiles framed on the
// whole planned route, which stays as grey dots; the track flown in the altitude colours over them; the airports; the
// TOC, step and TOD ticks; and the airplane at its real position, gliding from one sample to the next. It never pans or
// zooms by itself or by the mouse: it reframes only when the flight changes or the map is resized. Without a tile URL
// it's RouteMap's fallback (the track on the dark background). From LiveMapModel.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtLocation
import QtPositioning

Rectangle {
    id: root

    required property LiveMapModel model
    required property string tileUrl
    required property string cacheDir
    required property string userAgent
    // The stored track of a summary shown at startup, which has no samples (D-324): [{band, path}].
    property var fallbackRuns: []
    property bool glide: false

    readonly property var runs: root.model.runs.length > 0 ? root.model.runs : (root.fallbackRuns ?? [])
    readonly property bool hasTiles: root.tileUrl !== ""

    // Frames the route. Longitudes are unwrapped along it, so a route across the antimeridian is framed across it.
    function fit(): void {
        const pts = root.model.fitPath
        if (!map || !map.mapReady || pts.length === 0 || width <= 0 || height <= 0) return
        let minLat = 90, maxLat = -90, minLon = 1e9, maxLon = -1e9, last = null
        for (const p of pts) {
            let lon = p.longitude
            if (last !== null) {
                while (lon - last > 180) lon -= 360
                while (lon - last < -180) lon += 360
            }
            last = lon
            minLat = Math.min(minLat, p.latitude)
            maxLat = Math.max(maxLat, p.latitude)
            minLon = Math.min(minLon, lon)
            maxLon = Math.max(maxLon, lon)
        }
        const wrap = lon => ((lon + 540) % 360) - 180
        map.fitViewportToGeoShape(QtPositioning.rectangle(QtPositioning.coordinate(maxLat, wrap(minLon)),
                                                          QtPositioning.coordinate(minLat, wrap(maxLon))),
                                  Theme.liveMapMargin)
    }

    color: Theme.bg
    radius: Theme.radius
    border.color: Theme.border
    border.width: Theme.borderWidth
    clip: true

    onWidthChanged: root.fit()
    onHeightChanged: root.fit()

    Connections {
        target: root.model

        function onFlightChanged() { root.fit() }
    }

    Map {
        id: map

        anchors.fill: parent
        anchors.margins: Theme.borderWidth
        visible: root.hasTiles
        color: Theme.bg
        copyrightsVisible: false  // replaced by the credit line below, in the theme's colours
        plugin: DarkMapPlugin {
            tileUrl: root.tileUrl
            cacheDir: root.cacheDir
            userAgent: root.userAgent
        }
        onMapReadyChanged: root.fit()
        Component.onCompleted: {
            if (root.hasTiles) map.activeMapType = map.supportedMapTypes[map.supportedMapTypes.length - 1]
        }

        // The planned route: dots that never move.
        MapItemView {
            model: root.model.routeDots

            delegate: MapQuickItem {
                required property var modelData

                coordinate: modelData
                anchorPoint.x: Theme.journeyDotSize / 2
                anchorPoint.y: Theme.journeyDotSize / 2
                sourceItem: Rectangle {
                    width: Theme.journeyDotSize
                    height: Theme.journeyDotSize
                    radius: Theme.journeyDotSize / 2
                    color: Theme.journeyDotColour
                }
            }
        }

        // The track flown, by altitude band.
        MapItemView {
            model: root.runs

            delegate: MapPolyline {
                required property var modelData

                line.width: Theme.routeLineWidth
                line.color: Theme.altitudeColours[modelData.band] ?? Theme.accent
                path: modelData.path
            }
        }

        // TOC, step and TOD: a short bar across the route, white while planned, green once flown (D-273).
        MapItemView {
            model: root.model.ticks

            delegate: MapQuickItem {
                id: tick

                required property var modelData
                readonly property color colour: tick.modelData.reached ? Theme.arcMarkReached : Theme.arcTodTick
                // Left of the route as you look along it: the label sits beyond that end of the bar.
                readonly property real leftAngle: (tick.modelData.bearing - 90) * Math.PI / 180

                coordinate: tick.modelData.coordinate
                anchorPoint.x: Theme.liveMapTickBox / 2
                anchorPoint.y: Theme.liveMapTickBox / 2
                sourceItem: Item {
                    width: Theme.liveMapTickBox
                    height: Theme.liveMapTickBox

                    Rectangle {
                        anchors.centerIn: parent
                        width: Theme.liveMapTickLength
                        height: Theme.liveMapTickWidth
                        rotation: tick.modelData.bearing
                        antialiasing: true
                        color: tick.colour
                    }
                    Text {
                        x: parent.width / 2 + Math.sin(tick.leftAngle) * Theme.liveMapTickLabelOffset - width / 2
                        y: parent.height / 2 - Math.cos(tick.leftAngle) * Theme.liveMapTickLabelOffset - height / 2
                        text: tick.modelData.label
                        color: tick.colour
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLabel
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        // The airports: a small dot with the code beside it.
        MapItemView {
            model: root.model.airports

            delegate: MapQuickItem {
                id: airport

                required property var modelData

                coordinate: airport.modelData.coordinate
                anchorPoint.x: Theme.liveMapAirportDot / 2
                anchorPoint.y: Theme.liveMapAirportDot / 2
                sourceItem: Item {
                    width: Theme.liveMapAirportDot
                    height: Theme.liveMapAirportDot

                    Rectangle {
                        anchors.fill: parent
                        radius: width / 2
                        color: Theme.textPrimary
                    }
                    Text {
                        x: parent.width + Theme.gap4
                        anchors.verticalCenter: parent.verticalCenter
                        text: airport.modelData.code
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        // The airplane: the route line's marker (D-255), at its real position.
        MapQuickItem {
            id: plane

            visible: root.model.planeVisible
            coordinate: root.model.plane
            anchorPoint.x: Theme.arcMarkerSize / 2
            anchorPoint.y: Theme.arcMarkerSize / 2

            Behavior on coordinate {
                enabled: root.glide

                CoordinateAnimation {
                    duration: Theme.needleGlideMs
                    easing.type: Easing.Linear
                }
            }

            sourceItem: Rectangle {
                width: Theme.arcMarkerSize
                height: Theme.arcMarkerSize
                radius: width / 2
                color: Theme.surface
                border.color: Theme.accent
                border.width: Theme.arcMarkerBorder
            }
        }
    }

    // No tiles: RouteMap's fallback, the track alone on the dark background.
    Loader {
        anchors.fill: parent
        active: !root.hasTiles

        sourceComponent: RouteMap {
            tileUrl: ""
            cacheDir: root.cacheDir
            userAgent: root.userAgent
            runs: root.runs
            track: {
                const all = []
                for (const r of root.runs) all.push(...r.path)
                return all.length > 0 ? QtPositioning.path(all) : undefined
            }
        }
    }

    // CARTO's required credit line, bottom right.
    Rectangle {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.borderWidth
        visible: root.hasTiles
        width: credit.implicitWidth + 12
        height: credit.implicitHeight + 6
        color: Theme.mapCreditBg
        topLeftRadius: Theme.radiusSmall

        Text {
            id: credit

            anchors.centerIn: parent
            textFormat: Text.StyledText
            text: "© <a href=\"https://www.openstreetmap.org/copyright\">OpenStreetMap</a> contributors, "
                  + "© <a href=\"https://carto.com/attributions\">CARTO</a>"
            color: Theme.textSecondary
            linkColor: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeLabel
            onLinkActivated: link => Qt.openUrlExternally(link)
        }
    }
}
