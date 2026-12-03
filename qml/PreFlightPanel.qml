// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Pre-Flight panel (docs/dashboard.md, D-153, D-179, D-187, D-189; mockup docs/images/dashboard-preflight-v1.html):
// what Dave needs at the gate, in the instrument panel look. Milestone 20 (docs/dashboard-redesign.md): the counters and
// lamps on top (InFlightModel), then the load sheet and the departure's gate, ATIS, OAT and altimeter (PreFlightModel).
// Shows from Accept until block out.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

InstrumentPanel {
    id: panel

    required property PreFlightModel model
    required property InFlightModel inflight
    property bool glide: false

    // The two groups share the width.
    readonly property real unit: (width - 2 * Theme.panelPaddingSide - Theme.panelColumnGap) / 2

    // "13,439 lb" → "13,439" with "LB" beside it; "30.09 inHg" → "30.09" with "inHg".
    function number(text) { return text.lastIndexOf(" ") < 0 ? text : text.substring(0, text.lastIndexOf(" ")) }
    function unitOf(text) { return text.lastIndexOf(" ") < 0 ? "" : text.substring(text.lastIndexOf(" ") + 1) }
    function holdShort(label) {
        return ({ "Forward": "FWD", "Aft": "AFT", "Main deck": "MAIN", "Bulk": "BULK" })[label] ?? label.toUpperCase()
    }

    component Group: Column {
        id: group

        property string title

        spacing: Theme.readoutGap

        Rectangle {
            width: groupTitle.implicitWidth + 2 * Theme.gap8
            height: groupTitle.implicitHeight + Theme.gap6
            radius: Theme.gap2
            color: Theme.panelTitleBg

            Text {
                id: groupTitle

                anchors.centerIn: parent
                text: group.title
                color: Theme.panelTitleText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizePanelTitle
                font.weight: Font.Bold
                font.letterSpacing: Theme.panelTitleSpacing
            }
        }
    }

    // Two readouts side by side in a group.
    component Pair: Row {
        spacing: Theme.readoutGap
    }

    Column {
        width: parent.width
        spacing: Theme.panelColumnGap

        InstrumentBand {
            width: parent.width
            model: panel.inflight
            glide: panel.glide
        }

        Row {
            spacing: Theme.panelColumnGap

            Group {
                id: loadSheet

                width: panel.unit
                title: "LOAD SHEET"

                Readout {
                    width: loadSheet.width
                    title: "Block fuel"
                    value: panel.number(panel.model.blockFuelText)
                    unit: "LB"
                }
                Readout {
                    width: loadSheet.width
                    title: "Zero fuel weight"
                    value: panel.number(panel.model.zfwText)
                    unit: "LB"
                }
                Flow {
                    width: loadSheet.width
                    spacing: Theme.readoutGap

                    Repeater {
                        model: panel.model.passengers

                        Readout {
                            required property var modelData

                            width: panel.model.passengers.length > 1 ? (loadSheet.width - Theme.readoutGap) / 2 : loadSheet.width
                            title: modelData.label
                            value: modelData.value
                        }
                    }
                }
                Readout {
                    width: loadSheet.width
                    title: "Cargo"
                    value: panel.number(panel.model.cargoText)
                    unit: "LB"

                    Row {
                        spacing: Theme.gap14
                        visible: panel.model.holds.length > 0

                        Repeater {
                            model: panel.model.holds

                            Text {
                                required property var modelData

                                text: panel.holdShort(modelData.label) + " " + panel.number(modelData.value)
                                color: Theme.amberDim
                                font.family: Theme.monoFontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }
                        }
                    }
                }
                Pair {
                    Readout {
                        width: (loadSheet.width - Theme.readoutGap) / 2
                        title: "Cruise"
                        value: panel.model.cruiseText
                    }
                    Readout {
                        width: (loadSheet.width - Theme.readoutGap) / 2
                        title: "Trans alt"
                        value: panel.model.transitionText
                    }
                }
                Text {
                    visible: !panel.model.hasPlan
                    text: qsTr("Waiting for the SimBrief plan")
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }

            Group {
                id: departure

                width: panel.unit
                title: "DEPARTURE"

                // Where to load in first: the spot it last parked at (D-148, 0.15.1).
                Pair {
                    Readout {
                        width: (departure.width - Theme.readoutGap) / 2
                        title: "Gate"
                        value: panel.model.gate
                    }
                    Readout {
                        width: (departure.width - Theme.readoutGap) / 2
                        title: "ATIS"
                        value: panel.model.atisLetter
                    }
                }
                Pair {
                    Readout {
                        width: (departure.width - Theme.readoutGap) / 2
                        title: "OAT"
                        value: panel.model.temperatureText
                    }
                    Readout {
                        width: (departure.width - Theme.readoutGap) / 2
                        title: "Altimeter"
                        value: panel.number(panel.model.altimeterText)
                        unit: panel.unitOf(panel.model.altimeterText)
                    }
                }
            }
        }
    }
}
