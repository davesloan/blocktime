// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Three lamps in a thin bordered box, one beside each counter row (milestone 20, docs/dashboard-redesign.md). The lamps
// look and flash as on the old strip (D-195, D-272).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: stack

    // InFlightModel's lamp entries for this stack, top to bottom.
    required property var lamps
    required property bool flashOn

    implicitWidth: lampColumn.implicitWidth + 2 * Theme.lampStackPad
    implicitHeight: lampColumn.implicitHeight + 2 * Theme.lampStackPad
    color: "transparent"
    radius: Theme.lampStackRadius
    border.width: 1
    border.color: Theme.lampStackBorder

    Column {
        id: lampColumn

        anchors.centerIn: parent
        spacing: Theme.counterRowGap

        Repeater {
            model: stack.lamps

            Item {
                id: row

                required property var modelData

                width: lamp.implicitWidth
                height: Theme.counterRowHeight

                Lamp {
                    id: lamp

                    anchors.centerIn: parent
                    name: row.modelData.name ?? ""
                    lens: row.modelData.lens ?? "amber"
                    known: row.modelData.known ?? false
                    lit: row.modelData.lit ?? false
                    wrong: row.modelData.wrong ?? false
                    flashOn: stack.flashOn
                }
            }
        }
    }
}
