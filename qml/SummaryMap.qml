// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The flight in one picture (D-235): the map with the track in altitude colours (D-263) and the readouts over its
// corner, BLOCK, FUEL USED and OUT · IN, each against the plan (amber when the flight used more).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: root

    required property var track
    required property var runs
    required property var readouts  // [{label, value, unit, sub, over}]
    required property string tileUrl
    required property string cacheDir
    required property string userAgent

    RouteMap {
        anchors.fill: parent
        radius: Theme.radius
        border.color: Theme.border
        border.width: Theme.borderWidth
        track: root.track
        runs: root.runs
        tileUrl: root.tileUrl
        cacheDir: root.cacheDir
        userAgent: root.userAgent
    }

    Row {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Theme.spacing
        spacing: Theme.gap10

        Repeater {
            model: root.readouts

            Rectangle {
                id: box

                required property var modelData

                width: boxColumn.implicitWidth + 2 * Theme.gap14
                height: boxColumn.implicitHeight + 2 * Theme.gap10
                radius: Theme.radius
                color: Theme.readoutBoxBg
                border.color: Theme.border
                border.width: Theme.borderWidth

                Column {
                    id: boxColumn

                    anchors.centerIn: parent
                    spacing: Theme.gap2

                    Text {
                        text: box.modelData.label
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeLabel
                        font.weight: Font.DemiBold
                        font.letterSpacing: Theme.labelLetterSpacing
                    }

                    RowLayout {
                        spacing: Theme.gap4

                        Text {
                            Layout.alignment: Qt.AlignBaseline
                            text: box.modelData.value
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeValue - 4
                            font.weight: Font.ExtraBold
                        }

                        Text {
                            Layout.alignment: Qt.AlignBaseline
                            visible: text !== ""
                            text: box.modelData.unit
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }

                    Text {
                        visible: text !== ""
                        text: box.modelData.sub
                        color: box.modelData.over ? Theme.starOn : Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeSmall
                    }
                }
            }
        }
    }
}
