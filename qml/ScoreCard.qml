// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The score card (D-235): the score in a ring, the landing's stars and the touchdown. On the summary it sits beside
// the map with a Debrief button; on the debrief it's larger, with how the score was reached and the last-10 average.
// A flight that wasn't measured says so (D-263).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts
import QtQuick.Shapes

Rectangle {
    id: card

    // FlightListModel.summary(row).scoreCard: {measured, scoreText, scoreFraction, stars, hasLanding, sinkText,
    // touchdownText}.
    required property var scoreCard
    property bool large: false
    property string breakdownText: ""
    property string averageText: ""
    property bool showDebriefButton: true

    signal debrief()

    readonly property bool measured: card.scoreCard.measured ?? false
    readonly property int ringSize: card.large ? Theme.scoreRingSizeLarge : Theme.scoreRingSize

    implicitWidth: grid.implicitWidth + 2 * Theme.pagePadding
    implicitHeight: grid.implicitHeight + 2 * Theme.pagePadding
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    border.width: Theme.borderWidth

    Text {
        anchors.centerIn: parent
        visible: !card.measured
        text: "No debrief for this flight"
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeBody
    }

    GridLayout {
        id: grid

        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        visible: card.measured
        columns: card.large ? 1 : 2
        columnSpacing: Theme.pagePadding
        rowSpacing: Theme.gap10

        // The score in a ring: the green arc is the score out of 100.
        Item {
            Layout.alignment: card.large ? Qt.AlignHCenter : Qt.AlignVCenter
            implicitWidth: card.ringSize
            implicitHeight: card.ringSize

            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: Theme.bg
                    strokeWidth: Theme.scoreRingStroke
                    fillColor: "transparent"

                    PathAngleArc {
                        centerX: card.ringSize / 2
                        centerY: card.ringSize / 2
                        radiusX: (card.ringSize - Theme.scoreRingStroke) / 2
                        radiusY: radiusX
                        startAngle: 0
                        sweepAngle: 360
                    }
                }

                ShapePath {
                    strokeColor: Theme.good
                    strokeWidth: Theme.scoreRingStroke
                    fillColor: "transparent"
                    capStyle: ShapePath.FlatCap

                    PathAngleArc {
                        centerX: card.ringSize / 2
                        centerY: card.ringSize / 2
                        radiusX: (card.ringSize - Theme.scoreRingStroke) / 2
                        radiusY: radiusX
                        startAngle: -90
                        sweepAngle: 360 * (card.scoreCard.scoreFraction ?? 0)
                    }
                }
            }

            Column {
                anchors.centerIn: parent

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: card.scoreCard.scoreText ?? ""
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: card.large ? Theme.fontSizeScoreLarge : Theme.fontSizeScore
                    font.weight: Font.ExtraBold
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "SCORE"
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: card.large ? Qt.AlignHCenter : Qt.AlignVCenter
            spacing: Theme.gap4

            Row {
                Layout.alignment: card.large ? Qt.AlignHCenter : Qt.AlignLeft
                visible: card.scoreCard.hasLanding ?? false

                Text {
                    text: "★".repeat(card.scoreCard.stars ?? 0)
                    color: Theme.starOn
                    font.pixelSize: card.large ? Theme.fontSizeStars + 4 : Theme.fontSizeStars
                    font.letterSpacing: 2
                }

                Text {
                    text: "★".repeat(5 - (card.scoreCard.stars ?? 0))
                    color: Theme.starOff
                    font.pixelSize: card.large ? Theme.fontSizeStars + 4 : Theme.fontSizeStars
                    font.letterSpacing: 2
                }
            }

            Text {
                visible: !card.large && text !== ""
                text: card.scoreCard.sinkText ?? ""
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                Layout.fillWidth: true
                visible: !card.large && text !== ""
                text: card.scoreCard.touchdownText ?? ""
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }

            Text {
                Layout.fillWidth: true
                visible: !(card.scoreCard.hasLanding ?? false) && !card.large
                text: "No touchdown was logged"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                visible: card.large && card.breakdownText !== ""
                text: card.breakdownText
                horizontalAlignment: Text.AlignHCenter
                color: Theme.textSecondary
                wrapMode: Text.WordWrap
                Layout.maximumWidth: card.width - 2 * Theme.pagePadding
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                visible: card.large && card.averageText !== ""
                text: card.averageText
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }

            SecondaryButton {
                Layout.topMargin: Theme.gap6
                visible: !card.large && card.showDebriefButton
                text: "Debrief →"
                onClicked: card.debrief()
            }
        }
    }
}
