// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One odometer counter (docs/dashboard-redesign.md, milestone 20): thin wheels in a dark slot, the cream ones on the
// right, a carry pinion's teeth between them. The value glides from one sample to the next (D-205); OdometerWheels
// (odometer.h) turns it into each wheel's position. Blank wheels while there's no value.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Rectangle {
    id: counter

    required property string kind      // "ias", "mach", "gs", "alt", "fuel", "time"
    required property real target      // the latest value in the counter's unit
    property bool blank: false
    property bool glide: false
    property int glideMs: Theme.counterGlideMs

    property real shown: counter.target

    Behavior on shown {
        enabled: counter.glide && !counter.blank

        NumberAnimation {
            duration: counter.glideMs
            easing.type: Easing.Linear
        }
    }

    implicitWidth: wheelRow.implicitWidth + 2 * Theme.counterSlotPadH
    implicitHeight: Theme.counterRowHeight
    radius: 3
    color: Theme.counterSlot
    border.width: 1
    border.color: Theme.counterSlotEdge

    OdometerWheels {
        id: wheels

        kind: counter.kind
        value: counter.shown
    }

    Row {
        id: wheelRow

        anchors.centerIn: parent

        Repeater {
            // A fixed count, not the list: the list changes every frame of a glide, and a Repeater given a new list
            // rebuilds every wheel. Each wheel binds to its entry instead.
            model: wheels.wheels.length

            Row {
                id: cell

                required property int index
                readonly property var modelData: wheels.wheels[cell.index]
                readonly property var leftWheel: cell.index > 0 ? wheels.wheels[cell.index - 1] : undefined
                // The pinion turns with the wheel on its left, which moves only during a carry.
                readonly property bool geared: cell.leftWheel !== undefined && cell.leftWheel.fixed === "" && cell.modelData.fixed === ""

                // The gap before this wheel, with the carry pinion's teeth.
                Item {
                    width: cell.index > 0 ? Theme.counterGap : 0
                    height: Theme.counterWheelHeight
                    clip: true

                    Column {
                        visible: cell.geared
                        x: 2
                        y: -Theme.counterPinionPitch * 2
                           + (cell.geared ? (cell.leftWheel.position * Theme.counterPinionPitch) % Theme.counterPinionPitch : 0)

                        Repeater {
                            model: Math.ceil(Theme.counterWheelHeight / Theme.counterPinionPitch) + 3

                            Item {
                                width: Theme.counterGap - 4
                                height: Theme.counterPinionPitch

                                Rectangle {
                                    width: parent.width
                                    height: 2
                                    color: Theme.counterPinionTooth
                                }
                                Rectangle {
                                    y: 2
                                    width: parent.width
                                    height: Theme.counterPinionPitch - 2
                                    color: Theme.counterPinionGap
                                }
                            }
                        }
                    }
                }

                // The wheel: its digits in one column drawn once; only the column's y follows the position.
                Rectangle {
                    id: wheel

                    readonly property bool fixed: cell.modelData.fixed !== ""
                    readonly property bool white: cell.modelData.white

                    width: Theme.counterWheelWidth
                    height: Theme.counterWheelHeight
                    clip: true
                    color: wheel.white ? Theme.counterWheelWhite : Theme.counterWheelDark

                    Column {
                        visible: !counter.blank || wheel.fixed
                        y: wheel.fixed ? 0 : -cell.modelData.position * Theme.counterWheelHeight

                        Repeater {
                            // 0 … radix−1, then 0 again so a wheel rolling past its top digit shows the 0 coming in.
                            model: wheel.fixed ? 1 : cell.modelData.radix + 1

                            Text {
                                required property int index

                                width: Theme.counterWheelWidth
                                height: Theme.counterWheelHeight
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: wheel.fixed ? cell.modelData.fixed : String(index % cell.modelData.radix)
                                color: wheel.white ? Theme.counterDigitDark : Theme.counterDigitLight
                                font.family: Theme.counterFontFamily
                                font.pixelSize: wheel.fixed ? Theme.fontSizeCounterFixed : Theme.fontSizeCounterDigit
                                font.weight: Font.DemiBold
                            }
                        }
                    }

                    // The rims down each side.
                    Rectangle {
                        width: Theme.counterRimWidth
                        height: parent.height
                        color: wheel.white ? Theme.counterWheelWhiteRim : Theme.counterWheelDarkRim
                    }
                    Rectangle {
                        anchors.right: parent.right
                        width: Theme.counterRimWidth
                        height: parent.height
                        color: wheel.white ? Theme.counterWheelWhiteRim : Theme.counterWheelDarkRim
                    }
                    // The cylinder's shading.
                    Rectangle {
                        anchors.fill: parent
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Theme.counterShadeEdge }
                            GradientStop { position: 0.3; color: Theme.counterShadeNear }
                            GradientStop { position: 0.48; color: Theme.counterShadeShine }
                            GradientStop { position: 0.7; color: Theme.counterShadeNear }
                            GradientStop { position: 1.0; color: Theme.counterShadeEdge }
                        }
                    }
                }
            }
        }
    }
}
