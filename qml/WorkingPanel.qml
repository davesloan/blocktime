// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The money card's right-hand column (D-234, D-235): a hint before a line is chosen, then the chosen line, its amount
// and how it was worked out, with what moved and the way back to the whole flight. Shared by the dispatch report
// (WorkingCard adds Start Recording and Cancel under it) and the Flight Summary.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

ColumnLayout {
    id: panel

    required property string selectedId
    required property string hint
    required property var selection  // {label, amountText, tone, lines, note}

    spacing: Theme.gap12

    // Before a selection: what to do next.
    Rectangle {
        Layout.fillWidth: true
        visible: panel.selectedId === ""
        implicitHeight: hintText.implicitHeight + 2 * Theme.spacing
        radius: Theme.radius
        color: "transparent"
        border.color: Theme.border
        border.width: Theme.borderWidth

        Text {
            id: hintText

            anchors.fill: parent
            anchors.margins: Theme.spacing
            text: panel.hint
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            lineHeight: 1.4
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }
    }

    // The selected line and its working.
    Rectangle {
        id: selected

        readonly property var line: panel.selection ?? ({})

        Layout.fillWidth: true
        visible: panel.selectedId !== ""
        implicitHeight: selectedColumn.implicitHeight + 2 * Theme.spacing
        radius: Theme.radius
        color: Theme.bg
        border.color: Theme.accent
        border.width: Theme.borderWidth

        ColumnLayout {
            id: selectedColumn

            anchors.fill: parent
            anchors.margins: Theme.spacing
            spacing: Theme.gap8

            RowLayout {
                Layout.fillWidth: true

                Text {
                    Layout.fillWidth: true
                    text: selected.line.label ?? ""
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.Bold
                }

                Text {
                    text: selected.line.amountText ?? ""
                    color: selected.line.tone === "income" || selected.line.tone === "profit" ? Theme.incomeText
                                                                                             : Theme.costText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.Bold
                }
            }

            Repeater {
                model: selected.line.lines ?? []

                Text {
                    required property string modelData

                    Layout.fillWidth: true
                    text: modelData
                    color: Theme.textPrimary
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                }
            }

            Text {
                Layout.fillWidth: true
                visible: text !== ""
                text: selected.line.note ?? ""
                color: Theme.noteText
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeFeed
            }

            // The way back (D-258): the ring's centre, or the selected line again.
            Text {
                Layout.fillWidth: true
                text: "Click the centre of the ring to see the whole flight again."
                color: Theme.textMuted
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
}
