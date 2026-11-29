// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// "What this flight moved forward" (D-235): hours flown with this flight's share, as a bar to the next slot (D-240),
// the milestones (D-261) and the cash with this flight's result, all as they were after this flight (D-263).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    // FlightListModel.summary(row).progress: {hoursText, shareText, slotText, fromFraction, shareFraction, cashText,
    // resultText, resultTone}; and .milestones.
    required property var progress
    required property var milestones

    implicitHeight: column.implicitHeight + 2 * Theme.pagePadding
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    border.width: Theme.borderWidth

    component Line: Text {
        Layout.fillWidth: true
        color: Theme.textPrimary
        wrapMode: Text.WordWrap
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeBody
    }

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.gap8

        Text {
            text: "WHAT THIS FLIGHT MOVED FORWARD"
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeLabel
            font.weight: Font.DemiBold
            font.letterSpacing: Theme.labelLetterSpacing
        }

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: card.progress.hoursText ?? ""
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                Layout.fillWidth: true
                text: card.progress.shareText ?? ""
                color: Theme.incomeText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                text: card.progress.slotText ?? ""
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }
        }

        // The bar to the next slot: the hours before this flight, then this flight's share in a lighter blue.
        Rectangle {
            id: bar

            Layout.fillWidth: true
            implicitHeight: Theme.progressBarHeight
            radius: Theme.progressBarHeight / 2
            color: Theme.bg
            clip: true

            Rectangle {
                width: bar.width * (card.progress.fromFraction ?? 0)
                height: bar.height
                color: Theme.accent
            }

            Rectangle {
                x: bar.width * (card.progress.fromFraction ?? 0)
                width: bar.width * (card.progress.shareFraction ?? 0)
                height: bar.height
                color: Qt.lighter(Theme.accent, 1.6)
            }
        }

        Repeater {
            model: card.milestones ?? []

            Line {
                required property string modelData

                text: "✦  " + modelData
                color: Theme.textPrimary
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap8

            Text {
                text: "✦  Cash " + (card.progress.cashText ?? "")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                Layout.fillWidth: true
                text: card.progress.resultText ?? ""
                color: card.progress.resultTone === "loss" ? Theme.costText : Theme.incomeText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
