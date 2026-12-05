// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A complete journey's rotation (milestone 21, D-328, D-338): its ships with Pause, Resume and Remove, Assign ship and
// the belly cargo option on the left; its background legs by day, with on-time counts and money, on the right. Every
// text comes from JourneyPageModel.rotation.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: block

    required property JourneyPageModel model
    readonly property var info: block.model.rotation

    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.rotation
    border.width: Theme.borderWidth

    RowLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: Theme.spacing

        // Ships and actions.
        ColumnLayout {
            Layout.preferredWidth: Theme.rotationShipsWidth
            Layout.maximumWidth: Theme.rotationShipsWidth
            Layout.fillHeight: true
            spacing: Theme.gap8

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap10

                Text {
                    text: "ROTATION"
                    color: Theme.rotation
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                    font.weight: Font.Bold
                    font.letterSpacing: Theme.labelLetterSpacing
                }

                Text {
                    text: block.info.shipsText ?? ""
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                }

                Item {
                    Layout.fillWidth: true
                }

                CheckBox {
                    visible: block.info.offersBellyCargo ?? false
                    text: "Belly cargo"
                    checked: block.info.bellyCargo ?? false
                    onToggled: block.model.setBellyCargo(checked)
                }

                PrimaryButton {
                    visible: (block.info.canAssign ?? false) && !(block.info.choosing ?? false)
                    text: block.info.assignText ?? ""
                    onClicked: block.model.chooseRotationShip()
                }
            }

            // Assign ship: one button per ship that can join, or why none can.
            RowLayout {
                visible: block.info.choosing ?? false
                Layout.fillWidth: true
                spacing: Theme.gap8

                Text {
                    text: (block.info.noChoiceText ?? "") !== "" ? block.info.noChoiceText : "Assign:"
                    color: (block.info.noChoiceText ?? "") !== "" ? Theme.warn : Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeBody
                    wrapMode: Text.WordWrap
                    Layout.maximumWidth: Theme.rotationShipsWidth / 2
                }

                Repeater {
                    model: block.info.choices ?? []

                    PrimaryButton {
                        required property var modelData

                        text: modelData.text
                        onClicked: block.model.assignShip(modelData.airplaneId)
                    }
                }

                SecondaryButton {
                    text: "Cancel"
                    tone: Theme.bad
                    onClicked: block.model.cancelRotationChoice()
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            Text {
                visible: (block.info.problem ?? "") !== ""
                Layout.fillWidth: true
                text: block.info.problem ?? ""
                color: Theme.warn
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Text {
                visible: (block.info.ships ?? []).length === 0
                text: "No ships yet: assign one parked where one of its legs starts."
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            Repeater {
                model: block.info.ships ?? []

                RowLayout {
                    id: ship

                    required property var modelData

                    Layout.fillWidth: true
                    spacing: Theme.gap8

                    Text {
                        Layout.fillWidth: true
                        text: ship.modelData.text
                        color: ship.modelData.state === "active" ? Theme.textPrimary : Theme.textSecondary
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }

                    SecondaryButton {
                        visible: ship.modelData.canPause
                        text: "Pause"
                        onClicked: block.model.pauseShip(ship.modelData.airplaneId)
                    }

                    SecondaryButton {
                        visible: ship.modelData.canResume
                        text: "Resume"
                        onClicked: block.model.resumeShip(ship.modelData.airplaneId)
                    }

                    SecondaryButton {
                        visible: ship.modelData.canRemove
                        text: "Remove"
                        tone: Theme.bad
                        onClicked: block.model.removeShip(ship.modelData.airplaneId)
                    }
                }
            }

            Item {
                Layout.fillHeight: true
            }
        }

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: Theme.borderWidth
            color: Theme.border
        }

        // Its background legs by day, newest first.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.gap6

            Text {
                text: "BACKGROUND LEGS"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeLabel
                font.weight: Font.DemiBold
                font.letterSpacing: Theme.labelLetterSpacing
            }

            Text {
                visible: (block.info.days ?? []).length === 0
                text: "None flown yet."
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: block.info.days ?? []
                ScrollBar.vertical: ScrollBar {}

                delegate: ColumnLayout {
                    id: day

                    required property var modelData

                    width: ListView.view.width
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.rotationDayRowHeight
                        spacing: Theme.gap10

                        Text {
                            text: day.modelData.text
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                            font.weight: Font.DemiBold
                        }

                        Text {
                            Layout.fillWidth: true
                            text: day.modelData.sub
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                        }

                        Text {
                            text: day.modelData.money
                            color: day.modelData.negative ? Theme.bad : Theme.good
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSizeBody
                            font.weight: Font.DemiBold
                            font.features: { "tnum": 1 }
                        }
                    }

                    Repeater {
                        model: day.modelData.legs

                        RowLayout {
                            id: leg

                            required property var modelData

                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.rotationLegRowHeight
                            Layout.leftMargin: Theme.ledgerLegIndent
                            spacing: Theme.gap10

                            Text {
                                text: leg.modelData.text
                                color: Theme.textSecondary
                                font.family: Theme.monoFontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }

                            Text {
                                Layout.fillWidth: true
                                text: leg.modelData.sub
                                color: leg.modelData.late ? Theme.warn : Theme.textMuted
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }

                            Text {
                                text: leg.modelData.money
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                                font.features: { "tnum": 1 }
                            }
                        }
                    }
                }
            }
        }
    }
}
