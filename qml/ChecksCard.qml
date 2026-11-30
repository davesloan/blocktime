// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The checks, where they happen (D-235): the dashboard's six stages, and under each its checks as glass lamps (D-179:
// lamps are for what the debrief scores). Green passed, red missed, grey not checked. Clicking one shows on the right
// what was measured and what passes.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    // FlightListModel.summary(row).debrief: stages [{name, emptyText, checks: [{id, shortLabel, label, state,
    // resultText, detail, rule}]}] and countsText.
    required property var debrief

    property string selectedId: ""
    readonly property var selected: {
        for (const s of card.debrief.stages ?? [])
            for (const c of s.checks) if (c.id === card.selectedId) return c
        return null
    }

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

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap14

            Text {
                text: "THE CHECKS, WHERE THEY HAPPEN"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                font.weight: Font.DemiBold
                font.letterSpacing: Theme.labelLetterSpacing
            }

            Text {
                Layout.fillWidth: true
                text: (card.debrief.countsText ?? "") + ". Click a lamp for what was measured."
                elide: Text.ElideRight
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.pagePadding

            // The six stages, each a column: its bar, then its checks.
            RowLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: Theme.gap4

                Repeater {
                    model: card.debrief.stages ?? []

                    ColumnLayout {
                        id: stage

                        required property var modelData

                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        spacing: Theme.gap2

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: Theme.stageBarHeight
                            radius: Theme.radiusSmall
                            color: Theme.phaseDone

                            Text {
                                anchors.centerIn: parent
                                text: stage.modelData.name
                                color: Theme.textOnDone
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                                font.weight: Font.Bold
                            }
                        }

                        Repeater {
                            model: stage.modelData.checks

                            Rectangle {
                                id: row

                                required property var modelData

                                Layout.fillWidth: true
                                implicitHeight: Math.max(Theme.checkRowHeight, rowText.implicitHeight + Theme.gap8)
                                radius: Theme.radiusSmall
                                color: hover.hovered ? Theme.surfaceHover : "transparent"
                                border.width: Theme.borderWidth
                                border.color: card.selectedId === row.modelData.id ? Theme.accent : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.gap8
                                    anchors.rightMargin: Theme.gap8
                                    spacing: Theme.gap10

                                    Lamp {
                                        name: ""
                                        lens: row.modelData.state === "missed" ? "red" : "green"
                                        known: row.modelData.state !== "not_checked"
                                        lit: true
                                    }

                                    Text {
                                        id: rowText

                                        Layout.fillWidth: true
                                        text: row.modelData.shortLabel
                                        color: Theme.textPrimary
                                        wrapMode: Text.WordWrap
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSizeBody
                                    }
                                }

                                HoverHandler {
                                    id: hover

                                    cursorShape: Qt.PointingHandCursor
                                }

                                TapHandler {
                                    onTapped: card.selectedId = card.selectedId === row.modelData.id ? "" : row.modelData.id
                                }

                                Accessible.role: Accessible.Button
                                Accessible.name: row.modelData.label + ": " + row.modelData.resultText
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.margins: Theme.gap8
                            visible: stage.modelData.emptyText !== ""
                            text: stage.modelData.emptyText
                            color: Theme.textMuted
                            wrapMode: Text.WordWrap
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }

            // What the clicked lamp measured, and what passes.
            Rectangle {
                Layout.preferredWidth: Theme.debriefDetailWidth
                Layout.alignment: Qt.AlignTop
                implicitHeight: detail.implicitHeight + 2 * Theme.spacing
                radius: Theme.radius
                color: card.selected ? Theme.bg : "transparent"
                border.width: Theme.borderWidth
                border.color: !card.selected ? Theme.border
                            : card.selected.state === "missed" ? Theme.bad
                            : card.selected.state === "passed" ? Theme.good
                            : Theme.border

                ColumnLayout {
                    id: detail

                    anchors.fill: parent
                    anchors.margins: Theme.spacing
                    spacing: Theme.gap8

                    Text {
                        Layout.fillWidth: true
                        visible: !card.selected
                        text: "Green passed, red missed, grey not checked. Click any lamp."
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        lineHeight: 1.35
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: card.selected !== null
                        text: card.selected ? card.selected.label : ""
                        color: Theme.textPrimary
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                        font.weight: Font.Bold
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: card.selected !== null
                        text: card.selected ? card.selected.resultText : ""
                        color: !card.selected ? Theme.textSecondary
                             : card.selected.state === "missed" ? Theme.costText
                             : card.selected.state === "passed" ? Theme.incomeText
                             : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                        font.weight: Font.DemiBold
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: card.selected !== null && text !== ""
                        text: card.selected ? card.selected.detail : ""
                        color: Theme.textPrimary
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: card.selected !== null
                        text: card.selected ? card.selected.rule : ""
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
        }
    }
}
