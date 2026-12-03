// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The counters and lamps across the instrument panel (milestone 20, docs/dashboard-redesign.md): BEACON, STROBE and
// LANDING | IAS, MACH, GS | ALT, FUEL, TIME | SEAT BELTS, APU and GEAR DN. At the top of the Pre-Flight panel at the
// gate and of the in-flight panel from block out, so they show from Accept to Finish Flight.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Item {
    id: band

    required property InFlightModel model
    required property bool glide

    readonly property bool blank: !band.model.hasValues

    implicitWidth: row.implicitWidth
    implicitHeight: row.implicitHeight

    component CounterLabel: Text {
        color: Theme.readoutPlacard
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeCounterLabel
        font.weight: Font.DemiBold
        font.letterSpacing: Theme.counterLabelSpacing
        height: Theme.counterRowHeight
        verticalAlignment: Text.AlignVCenter
    }

    // Every cell has a width: a Grid skips an empty item, which would shift the rows after it.
    component Stack: Grid {
        columns: 3
        columnSpacing: Theme.counterColumnGap
        rowSpacing: Theme.counterRowGap
        verticalItemAlignment: Grid.AlignVCenter
    }

    Row {
        id: row

        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Theme.counterLampGap

        LampStack {
            lamps: band.model.lamps.slice(0, 3)
            flashOn: band.model.flashOn
        }

        Row {
            spacing: Theme.counterStackGap

            Stack {
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "IAS" }
                Odometer { kind: "ias"; target: band.model.iasKt; blank: band.blank; glide: band.glide }
                CounterLabel { width: Theme.counterUnitWidth; text: "KT" }
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "MACH" }
                Odometer { kind: "mach"; target: band.model.machHundredths; blank: band.blank; glide: band.glide }
                CounterLabel { width: Theme.counterUnitWidth; text: "" }
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "GS" }
                Odometer { kind: "gs"; target: band.model.gsKt; blank: band.blank; glide: band.glide }
                CounterLabel { width: Theme.counterUnitWidth; text: "KT" }
            }
            Stack {
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "ALT" }
                Odometer { kind: "alt"; target: band.model.altitudeFt; blank: band.blank; glide: band.glide }
                CounterLabel { width: Theme.counterUnitWidth; text: "FT" }
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "FUEL" }
                Odometer { kind: "fuel"; target: band.model.fuelLb; blank: band.blank; glide: band.glide }
                CounterLabel { width: Theme.counterUnitWidth; text: "LB" }
                CounterLabel { width: Theme.counterLabelWidth; horizontalAlignment: Text.AlignRight; text: "TIME" }
                // Whole minutes: the wheels rest on a digit and roll over when the minute changes.
                Odometer {
                    kind: "time"
                    target: Math.max(0, band.model.enduranceMin)
                    blank: band.blank || band.model.enduranceMin < 0
                    glide: band.glide
                    glideMs: Theme.counterMinuteRollMs
                }
                CounterLabel { width: Theme.counterUnitWidth; text: "H:MM" }
            }
        }

        LampStack {
            lamps: band.model.lamps.slice(3, 6)
            flashOn: band.model.flashOn
        }
    }
}
