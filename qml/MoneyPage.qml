// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The airline's money: the cash, short and in full (D-080), and every ledger line, newest first. A rotation's day of
// background legs is one row; clicking it shows its legs under it (D-337).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page

    required property LedgerModel ledger

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacing

        StatTile {
            Layout.preferredWidth: Theme.cashTileWidth
            label: "Cash"
            value: page.ledger.cashShort
            unit: page.ledger.cashFull
        }

        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: "Ledger"

            Text {
                visible: lines.count === 0
                text: "No money has moved yet."
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            ListView {
                id: lines

                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: page.ledger
                ScrollBar.vertical: ScrollBar {}

                delegate: Rectangle {
                    id: line

                    required property string date
                    required property string text
                    required property string amount
                    required property bool income
                    required property string kind
                    required property bool expanded
                    required property int index

                    width: ListView.view.width
                    implicitHeight: Theme.ledgerRowHeight
                    color: index % 2 === 0 ? Theme.surface : Theme.surfaceRaised

                    MouseArea {
                        anchors.fill: parent
                        enabled: line.kind === "group"
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: page.ledger.toggle(line.index)
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.gap12
                        anchors.rightMargin: Theme.gap12
                        spacing: Theme.spacing

                        Text {
                            Layout.preferredWidth: Theme.ledgerDateWidth
                            text: line.date
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                            font.features: { "tnum": 1 }
                        }

                        Text {
                            Layout.preferredWidth: Theme.ledgerChevronWidth
                            text: line.kind === "group" ? (line.expanded ? "▾" : "▸") : ""
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: line.kind === "leg" ? Theme.ledgerLegIndent : 0
                            text: line.text
                            color: line.kind === "leg" ? Theme.textMuted : Theme.textPrimary
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                        }

                        Text {
                            text: line.amount
                            color: line.kind === "leg" ? Theme.textMuted : line.income ? Theme.good : Theme.textPrimary
                            horizontalAlignment: Text.AlignRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                            font.weight: line.kind === "leg" ? Font.Normal : Font.DemiBold
                            font.features: { "tnum": 1 }
                        }
                    }
                }
            }
        }
    }
}
