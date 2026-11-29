// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The landing seen from above (D-235, D-262): the first part of the runway to scale along its length (3,000 ft, or to
// the touchdown + 500 ft), 45 m wide for the sideways offset (D-263), the threshold bars, the centreline, the aim-point
// zone and the touchdown. Landing left to right, so right of the centreline is down. Without a measured touchdown
// (flights before 0.20.0) there's no dot: the caption gives the roll's average offset.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: drawing

    // FlightListModel.summary(row).debrief.landing.drawing: {hasSpot, pastThresholdFt, offCentrelineM,
    // offCentrelineAvgM, aimFromFt, aimToFt, lengthFt, caption}.
    required property var facts

    readonly property real runwayLeft: 30
    readonly property real runwayRight: width - 30
    readonly property real thresholdX: runwayLeft + 16  // past the threshold bars
    readonly property real runwayTop: 30
    readonly property real runwayHeight: 60
    readonly property real metresWide: 45

    function xOfFeet(ft: real): real {
        const length = drawing.facts.lengthFt ?? 3000
        return drawing.thresholdX + ft / length * (drawing.runwayRight - drawing.thresholdX)
    }

    implicitHeight: Theme.runwayDrawingHeight
    radius: Theme.radius
    color: Theme.runwayGround
    clip: true

    // The runway.
    Rectangle {
        x: drawing.runwayLeft
        y: drawing.runwayTop
        width: drawing.runwayRight - drawing.runwayLeft
        height: drawing.runwayHeight
        radius: 2
        color: Theme.runwayTarmac
    }

    // The threshold bars.
    Column {
        x: drawing.runwayLeft + 2
        y: drawing.runwayTop + 4
        spacing: 4

        Repeater {
            model: 6

            Rectangle {
                width: 10
                height: 4
                color: Theme.runwayPaint
            }
        }
    }

    // The centreline.
    Repeater {
        model: Math.max(0, Math.floor((drawing.runwayRight - drawing.thresholdX - 20) / 34))

        Rectangle {
            required property int index

            x: drawing.thresholdX + 14 + index * 34
            y: drawing.runwayTop + drawing.runwayHeight / 2 - 1
            width: 18
            height: 2
            color: Theme.runwayPaint
            opacity: 0.8
        }
    }

    // The aim-point zone (D-262): information only.
    Rectangle {
        x: drawing.xOfFeet(drawing.facts.aimFromFt ?? 1000)
        y: drawing.runwayTop + 4
        width: drawing.xOfFeet(drawing.facts.aimToFt ?? 2000) - x
        height: drawing.runwayHeight - 8
        color: "#14E6EAF0"
        border.color: Theme.textMuted
        border.width: 1
    }

    Text {
        x: drawing.xOfFeet(drawing.facts.aimFromFt ?? 1000)
        y: 8
        text: "aim-point zone"
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
    }

    // The touchdown.
    Rectangle {
        readonly property real centreY: drawing.runwayTop + drawing.runwayHeight / 2
        readonly property real offPx: (drawing.facts.offCentrelineM ?? 0) / drawing.metresWide * drawing.runwayHeight

        visible: drawing.facts.hasSpot ?? false
        width: 14
        height: 14
        radius: 7
        x: Math.max(2, Math.min(drawing.width - 16, drawing.xOfFeet(drawing.facts.pastThresholdFt ?? 0) - 7))
        y: Math.max(2, Math.min(drawing.height - 16, centreY + offPx - 7))
        color: Theme.starOn
    }

    Text {
        x: drawing.runwayLeft
        y: drawing.runwayTop + drawing.runwayHeight + 6
        width: drawing.width - 2 * drawing.runwayLeft
        elide: Text.ElideRight
        text: (drawing.facts.hasSpot ?? false) ? (drawing.facts.caption ?? "")
              : (drawing.facts.caption ?? "") + ((drawing.facts.offCentrelineAvgM ?? 0) > 0
                    ? " · " + Number(drawing.facts.offCentrelineAvgM).toFixed(1) + " m off the centreline on average" : "")
        color: (drawing.facts.hasSpot ?? false) ? Theme.starOn : Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
    }
}
