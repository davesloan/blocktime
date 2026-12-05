// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board's map (D-340 calls 3 and 13, mockup m21 v4): every rotation ship on the dark tiles, in the
// rotation's teal. In the air (block out to block in) a filled plane along its track, labelled "CCR 1306 · CRUISE
// FL350"; at the gate an outlined plane pointing at its next destination, labelled only when hot. The airports are
// small labelled dots, framed once when they first arrive. The planes jump once a minute; nothing animates. With no
// map key, a plain dark panel with the same airports and planes, equirectangular in the airports' box.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtLocation
import QtPositioning

Rectangle {
    id: root

    required property var planes    // [{airplaneId, journeyId, lat, lon, heading, airborne, label}]
    required property var airports  // [{icao, lat, lon}]
    required property string tileUrl
    required property string cacheDir
    required property string userAgent
    property int hotShip: 0

    signal hovered(int airplaneId, bool on)
    signal picked(int journeyId)

    readonly property bool hasTiles: root.tileUrl !== ""
    readonly property Map map: mapLoader.item as Map
    property bool framed: false

    // The airports' box, longitudes unwrapped so a box across the antimeridian stays narrow:
    // {minLat, maxLat, minLon, maxLon} with minLon possibly below -180 or maxLon above 180; null with no airports.
    readonly property var box: {
        const list = root.airports ?? []
        if (list.length === 0) return null
        const lons = list.map(a => a.lon)
        const plainSpan = Math.max(...lons) - Math.min(...lons)
        const shifted = lons.map(l => l < 0 ? l + 360 : l)
        const useShifted = Math.max(...shifted) - Math.min(...shifted) < plainSpan
        const ls = useShifted ? shifted : lons
        return {minLat: Math.min(...list.map(a => a.lat)), maxLat: Math.max(...list.map(a => a.lat)),
                minLon: Math.min(...ls), maxLon: Math.max(...ls)}
    }

    function frame(): void {
        const b = root.box
        if (root.framed || !b || !root.map || !root.map.mapReady || root.width <= 0 || root.height <= 0) return
        const wrap = lon => ((lon + 540) % 360) - 180
        root.map.fitViewportToGeoShape(QtPositioning.rectangle(QtPositioning.coordinate(b.maxLat, wrap(b.minLon)),
                                                               QtPositioning.coordinate(b.minLat, wrap(b.maxLon))),
                                       Theme.boardMapMargin)
        root.framed = true
    }

    onBoxChanged: root.frame()
    onMapChanged: root.frame()
    onWidthChanged: root.frame()
    onHeightChanged: root.frame()

    Connections {
        target: root.map

        function onMapReadyChanged() { root.frame() }
    }

    radius: Theme.radius
    color: Theme.boardBg
    clip: true

    // A plane: the glyph turned to its heading, and its label to the right.
    component Plane: Item {
        id: plane

        required property var info
        readonly property bool hot: plane.info.airplaneId === root.hotShip

        width: Theme.boardPlaneSize
        height: Theme.boardPlaneSize

        AirplaneGlyph {
            anchors.centerIn: parent
            size: Theme.boardPlaneSize
            rotation: plane.info.heading
            scale: plane.hot ? Theme.boardPlaneHotScale : 1
            colour: Theme.rotation
            outlined: !plane.info.airborne
        }

        Rectangle {
            x: Theme.boardPlaneSize + Theme.gap4
            y: Theme.hairline * 2
            visible: plane.info.airborne || plane.hot
            width: label.implicitWidth + 2 * Theme.gap4
            height: label.implicitHeight + Theme.hairline * 2
            radius: Theme.gap4
            color: Theme.boardMapLabelBg

            Text {
                id: label

                anchors.centerIn: parent
                text: plane.info.label
                color: Theme.textPrimary
                font.family: Theme.boardFontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
        }

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
            onHoveredChanged: root.hovered(plane.info.airplaneId, hovered)
        }

        TapHandler {
            onTapped: root.picked(plane.info.journeyId)
        }
    }

    // An airport: a dot and its ICAO code.
    component Airport: Item {
        id: airport

        required property string icao

        width: Theme.boardAirportDotSize
        height: Theme.boardAirportDotSize

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Theme.boardAirportDot
        }

        Text {
            x: Theme.boardAirportDotSize + Theme.hairline * 2
            anchors.verticalCenter: parent.verticalCenter
            text: airport.icao
            color: Theme.textSecondary
            font.family: Theme.boardFontFamily
            font.pixelSize: Theme.fontSizeLabel
        }
    }

    Loader {
        id: mapLoader

        anchors.fill: parent
        active: root.hasTiles

        // A plain Map, not MapView: MapView's wheel zoom can't be turned off, and the wheel over the map must scroll
        // the page (mockup v4's scrollWheelZoom: false). Dragging pans, as MapView does.
        sourceComponent: Map {
            id: view

            color: Theme.boardBg
            copyrightsVisible: false  // replaced by the credit line below
            center: QtPositioning.coordinate(39, -110)
            zoomLevel: 4
            plugin: DarkTiles {
                tileUrl: root.tileUrl
                cacheDir: root.cacheDir
                userAgent: root.userAgent
            }

            MapItemView {
                id: airportsView

                model: root.airports

                delegate: MapQuickItem {
                    required property var modelData

                    coordinate: QtPositioning.coordinate(modelData.lat, modelData.lon)
                    anchorPoint.x: Theme.boardAirportDotSize / 2
                    anchorPoint.y: Theme.boardAirportDotSize / 2
                    sourceItem: Airport { icao: modelData.icao }
                }
            }

            MapItemView {
                id: planesView

                model: root.planes

                delegate: MapQuickItem {
                    required property var modelData

                    coordinate: QtPositioning.coordinate(modelData.lat, modelData.lon)
                    anchorPoint.x: Theme.boardPlaneSize / 2
                    anchorPoint.y: Theme.boardPlaneSize / 2
                    z: 1
                    sourceItem: Plane { info: modelData }
                }
            }

            DragHandler {
                target: null
                onTranslationChanged: delta => view.pan(-delta.x, -delta.y)
            }

            // The custom URL map type is the last one the plugin offers.
            Component.onCompleted: view.activeMapType = view.supportedMapTypes[view.supportedMapTypes.length - 1]
        }
    }

    // No tiles: the airports and planes alone, equirectangular in the airports' box.
    Item {
        id: plain

        anchors.fill: parent
        visible: !root.hasTiles

        // {k, s, ox, oy} from the box, or null.
        readonly property var xf: {
            const b = root.box
            const m = Theme.boardMapMargin
            if (root.hasTiles || !b || width <= 2 * m || height <= 2 * m) return null
            const k = Math.cos((b.minLat + b.maxLat) / 2 * Math.PI / 180)
            const w = width - 2 * m, h = height - 2 * m
            const spanX = Math.max((b.maxLon - b.minLon) * k, 1e-6), spanY = Math.max(b.maxLat - b.minLat, 1e-6)
            const s = Math.min(w / spanX, h / spanY)
            return {k: k, s: s, ox: m + (w - spanX * s) / 2, oy: m + (h - spanY * s) / 2}
        }

        function at(lat: real, lon: real): point {
            const t = plain.xf
            const b = root.box
            if (!t || !b) return Qt.point(-1000, -1000)
            let x = lon
            while (x < b.minLon - 180) x += 360
            while (x > b.maxLon + 180) x -= 360
            return Qt.point(t.ox + (x - b.minLon) * t.k * t.s, t.oy + (b.maxLat - lat) * t.s)
        }

        Repeater {
            model: plain.visible ? root.airports : []

            Airport {
                required property var modelData

                icao: modelData.icao
                x: plain.at(modelData.lat, modelData.lon).x - width / 2
                y: plain.at(modelData.lat, modelData.lon).y - height / 2
            }
        }

        Repeater {
            model: plain.visible ? root.planes : []

            Plane {
                required property var modelData

                info: modelData
                x: plain.at(modelData.lat, modelData.lon).x - width / 2
                y: plain.at(modelData.lat, modelData.lon).y - height / 2
                z: 1
            }
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.spacing
        visible: !root.hasTiles
        text: "No map key: add carto_key to %LOCALAPPDATA%\\BlockTime\\settings.json"
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
    }

    // CARTO's required credit line, bottom right.
    Rectangle {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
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
