// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's loop on a dark thumbnail, with no map tiles (D-312): flown legs solid in the state's colour, the rest
// dotted grey, a ring at the start. The legs come in a 640 x 260 box (JourneyListModel.mapLegs), fitted here.

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: map

    // JourneyListModel.mapLegs: {x1, y1, x2, y2, flown} per leg
    required property var legs
    property color flownColour: Theme.journey

    readonly property real fit: Math.min(width / 640, height / 260)
    readonly property real offsetX: (width - 640 * fit) / 2
    readonly property real offsetY: (height - 260 * fit) / 2

    function px(x) { return offsetX + x * fit; }
    function py(y) { return offsetY + y * fit; }

    color: Theme.loopMapBg
    radius: Theme.radiusSmall
    clip: true

    Repeater {
        model: map.legs

        Shape {
            id: leg

            required property var modelData

            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: leg.modelData.flown ? map.flownColour : Theme.textSecondary
                strokeWidth: leg.modelData.flown ? Theme.loopMapLineWidth : Theme.loopMapDotWidth
                strokeStyle: leg.modelData.flown ? ShapePath.SolidLine : ShapePath.DashLine
                dashPattern: [0.5, 3]
                capStyle: ShapePath.RoundCap
                fillColor: "transparent"
                startX: map.px(leg.modelData.x1)
                startY: map.py(leg.modelData.y1)

                // A slight arc, as the mockup draws it.
                PathQuad {
                    x: map.px(leg.modelData.x2)
                    y: map.py(leg.modelData.y2)
                    controlX: map.px((leg.modelData.x1 + leg.modelData.x2) / 2)
                    controlY: map.py((leg.modelData.y1 + leg.modelData.y2) / 2
                                     - Math.abs(leg.modelData.x2 - leg.modelData.x1) * 0.08)
                }
            }
        }
    }

    Rectangle {
        visible: map.legs.length > 0
        x: map.legs.length > 0 ? map.px(map.legs[0].x1) - width / 2 : 0
        y: map.legs.length > 0 ? map.py(map.legs[0].y1) - height / 2 : 0
        width: Theme.loopMapStartSize
        height: Theme.loopMapStartSize
        radius: width / 2
        color: "transparent"
        border.color: Theme.textPrimary
        border.width: Theme.borderWidth + 1
    }
}
