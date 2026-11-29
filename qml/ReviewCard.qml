// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Claude's review on the debrief (D-235, docs/debrief.md section 5): its opening as prose with "…more" for the landing
// and ATC parts, the "to work on" items as amber chips, or why it isn't there, with Retry.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    required property var debrief    // FlightListModel.summary(row).debrief
    required property string flightId
    required property ReviewWriter reviews  // null in a replay window: it calls nothing (D-175)

    property bool more: false

    readonly property var review: card.debrief.review ?? ({})
    readonly property string reviewState: card.debrief.reviewState ?? ""
    readonly property bool written: card.reviewState === "written"
    readonly property string moreText: card.debrief.reviewMore ?? ""

    implicitHeight: column.implicitHeight + 2 * Theme.pagePadding
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    border.width: Theme.borderWidth

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.gap12

        Text {
            text: "CLAUDE'S REVIEW"
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeLabel
            font.weight: Font.DemiBold
            font.letterSpacing: Theme.labelLetterSpacing
        }

        Text {
            Layout.fillWidth: true
            visible: card.written
            text: (card.review.summary ?? "") + (card.more && card.moreText !== "" ? "\n\n" + card.moreText : "")
            color: Theme.textPrimary
            wrapMode: Text.WordWrap
            lineHeight: 1.35
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeTitle
        }

        Text {
            visible: card.written && card.moreText !== ""
            text: card.more ? "less" : "…more"
            color: Qt.lighter(Theme.accent, 1.4)
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
            font.weight: Font.DemiBold

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: card.more = !card.more
            }
        }

        Flow {
            Layout.fillWidth: true
            visible: card.written
            spacing: Theme.gap10

            Repeater {
                model: card.written ? (card.review.workOn ?? []) : []

                Rectangle {
                    id: chip

                    required property string modelData
                    required property int index

                    width: Math.min(chipText.implicitWidth + 2 * Theme.gap12, card.width - 2 * Theme.pagePadding)
                    height: chipText.implicitHeight + 2 * Theme.gap8
                    radius: Theme.radiusSmall
                    color: Theme.chipBg
                    border.color: Theme.chipBorder
                    border.width: Theme.borderWidth

                    Text {
                        id: chipText

                        anchors.fill: parent
                        anchors.margins: Theme.gap8
                        anchors.leftMargin: Theme.gap12
                        anchors.rightMargin: Theme.gap12
                        textFormat: Text.StyledText
                        text: "<b><font color=\"" + Theme.starOn + "\">To work on " + (chip.index + 1) + "</font></b>&nbsp;&nbsp;"
                              + chip.modelData.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                        color: Theme.textPrimary
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }
                }
            }
        }

        // Why the review isn't there (D-162).
        RowLayout {
            Layout.fillWidth: true
            visible: !card.written
            spacing: Theme.gap12

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: card.reviewState === "writing" ? "Writing the debrief…"
                    : card.reviewState === "no_key" ? "Add a Claude API key to write debriefs"
                    : card.reviewState === "failed" ? "Debrief not written: " + (card.debrief.reviewError ?? "")
                    : "Debrief not written"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            SecondaryButton {
                visible: card.reviews !== null && (card.reviewState === "failed" || card.reviewState === "missing")
                text: "Retry"
                onClicked: card.reviews.retry(card.flightId)
            }
        }
    }
}
