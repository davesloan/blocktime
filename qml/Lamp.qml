// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// An indicator lamp (D-195, D-272): the light of a Boeing switch, a short bar with rounded ends, in the lens colour with
// a soft glow when lit and grey when off, an engraved placard under it. Lit means the switch is on; while it's wrong
// the lamp flashes with the model's 1 s timer; without data it stays dark. Without a name (the debrief's checks,
// D-235) it's the bar alone, and its label sits beside it.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Item {
    id: lamp

    property string name
    property string lens: "amber"  // "red", "white", "amber" or "green"
    property bool known: false
    property bool lit: false
    property bool wrong: false
    property bool flashOn: true    // the model's flash phase

    readonly property bool shown: known && (wrong ? flashOn : lit)
    readonly property var colours: Theme.lampLenses[lens]
    readonly property int barWidth: lamp.name === "" ? Theme.lampDebriefBarWidth : Theme.lampBarWidth

    implicitWidth: lamp.name === "" ? lamp.barWidth : Theme.lampWidth
    implicitHeight: lamp.name === "" ? Theme.lampBarHeight : slot.height + Theme.gap6 + placard.height

    // The bar's room on the strip, so the glow doesn't push the placard down.
    Item {
        id: slot

        anchors.horizontalCenter: parent.horizontalCenter
        width: lamp.barWidth
        height: lamp.name === "" ? Theme.lampBarHeight : Theme.lampBarSlot

        // The glow: two soft rounded halos behind a lit bar (no blur, so nothing to animate or re-render).
        Repeater {
            model: lamp.shown ? [Theme.lampGlowOuter, Theme.lampGlowInner] : []

            Rectangle {
                required property int modelData

                anchors.centerIn: parent
                width: lamp.barWidth + 2 * modelData
                height: Theme.lampBarHeight + 2 * modelData
                radius: height / 2
                color: lamp.colours.glow
                opacity: Theme.lampGlowOpacity
            }
        }

        Rectangle {
            id: bar

            anchors.centerIn: parent
            width: lamp.barWidth
            height: Theme.lampBarHeight
            radius: height / 2
            color: Theme.lampOff
            gradient: lamp.shown ? litGradient : null

            Gradient {
                id: litGradient

                GradientStop { position: 0; color: lamp.colours.on[1] }
                GradientStop { position: 0.55; color: lamp.colours.on[2] }
                GradientStop { position: 1; color: lamp.colours.on[3] }
            }
        }
    }

    Rectangle {
        id: placard

        visible: lamp.name !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: slot.bottom
        anchors.topMargin: Theme.gap6
        width: placardText.implicitWidth + 2 * Theme.gap6
        height: placardText.implicitHeight + Theme.gap4
        radius: Theme.gap2
        color: Theme.panelTitleBg

        Text {
            id: placardText

            anchors.centerIn: parent
            text: lamp.name
            color: Theme.lampPlacardText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeLampPlacard
            font.weight: Font.DemiBold
            font.letterSpacing: Theme.lampPlacardSpacing
        }
    }
}
