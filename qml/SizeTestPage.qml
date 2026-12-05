// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Size Test branch: type an airport's ICAO, and the sim's parking data lists the gates big enough for the 777-300ER
// and the cargo ramps big enough for the 777F. A throwaway test of whether the sim answers at its main menu.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page

    required property RecorderBridge recorder
    readonly property bool done: recorder.sizeTestStatus === "done"

    function load() {
        page.recorder.loadSizeTest(icaoField.text);
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacing

        RowLayout {
            spacing: Theme.gap8

            TextInputField {
                id: icaoField
                Layout.preferredWidth: 160
                placeholderText: "ICAO"
                maximumLength: 4
                font.capitalization: Font.AllUppercase
                onAccepted: page.load()
            }

            PrimaryButton {
                text: "Load"
                onClicked: page.load()
            }
        }

        Text {
            visible: page.recorder.sizeTestStatus !== "" && !page.done
            text: page.recorder.sizeTestStatus === "searching"
                  ? "Asking the sim for " + page.recorder.sizeTestIcao + "..." : page.recorder.sizeTestStatus
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        Text {
            visible: page.done
            text: page.recorder.sizeTestIcao + ": " + page.recorder.sizeTestSpotCount + " parking spots in the sim's data."
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        Text {
            visible: page.done && page.recorder.sizeTestPassenger.length === 0
            text: "A 777-300ER Cannot Land Here"
            color: Theme.bad
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeTitle
        }

        Text {
            visible: page.done && page.recorder.sizeTestCargo.length === 0
            text: "A 777F Cannot Land Here"
            color: Theme.bad
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeTitle
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: page.done
            clip: true

            ColumnLayout {
                spacing: Theme.gap4

                Repeater {
                    model: [
                        { title: "777-300ER (passenger gates)", rows: page.recorder.sizeTestPassenger },
                        { title: "777F (cargo ramps)", rows: page.recorder.sizeTestCargo }
                    ]

                    ColumnLayout {
                        id: section
                        required property var modelData
                        visible: modelData.rows.length > 0
                        spacing: Theme.gap4
                        Layout.bottomMargin: Theme.spacing

                        Text {
                            text: section.modelData.title + " — " + section.modelData.rows.length
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeTitle
                            font.weight: Font.DemiBold
                        }

                        Repeater {
                            model: section.modelData.rows

                            Text {
                                required property var modelData
                                text: modelData.name + "    " + modelData.kind + "    " + modelData.diameterM.toFixed(1)
                                      + " m across"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeBody
                            }
                        }
                    }
                }
            }
        }

        // Keeps the form at the top while there are no results.
        Item {
            Layout.fillHeight: true
            visible: !page.done
        }
    }
}
