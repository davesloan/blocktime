// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The debrief (docs/dispatch.md "The debrief", D-235; the canvas board `Debrief`): it replaces the summary in place on
// Your Flight and Flights, and ← Summary goes back. The score with how it was reached and the last-10 average;
// Claude's review; the checks as lamps under the six stages; the landing on a drawn runway.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page

    required property var summary   // FlightListModel.summary(row)
    required property ReviewWriter reviews
    property bool replayable: false

    signal back()
    signal replay()

    readonly property var debrief: page.summary.debrief ?? ({})

    ScrollView {
        id: scroll

        anchors.fill: parent
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            width: scroll.availableWidth
            spacing: Theme.spacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap12

                SecondaryButton {
                    text: "← Summary"
                    onClicked: page.back()
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.gap6
                    spacing: Theme.gap2

                    Text {
                        text: "DEBRIEF · " + (page.summary.dateText ?? "").toUpperCase()
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLabel
                        font.weight: Font.DemiBold
                        font.letterSpacing: Theme.labelLetterSpacing
                    }

                    Text {
                        Layout.fillWidth: true
                        text: page.summary.title ?? ""
                        elide: Text.ElideRight
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeValue - 2
                        font.weight: Font.Bold
                    }
                }

                SecondaryButton {
                    visible: page.replayable
                    enabled: (page.summary.replayNote ?? "") === ""
                    text: "Replay"
                    onClicked: page.replay()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacing

                ScoreCard {
                    Layout.preferredWidth: 300
                    Layout.fillHeight: true
                    large: true
                    scoreCard: page.summary.scoreCard ?? ({})
                    breakdownText: page.debrief.breakdownText ?? ""
                    averageText: page.debrief.averageText ?? ""
                }

                ReviewCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    debrief: page.debrief
                    flightId: page.summary.flightId ?? ""
                    reviews: page.reviews
                }
            }

            ChecksCard {
                Layout.fillWidth: true
                debrief: page.debrief
            }

            LandingCard {
                Layout.fillWidth: true
                landing: page.debrief.landing ?? ({})
            }
        }
    }
}
