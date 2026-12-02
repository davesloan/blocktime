// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// New Journey and Edit legs (D-307, D-312, mockup m19 v4 screen 3): name, layout and start; the starting flight number
// and skipped digits; a row per leg typed one code at a time; the footer with Close the loop, the rules and Create.
// Every text comes from NewJourneyModel.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: page

    required property NewJourneyModel model
    // The row whose To field takes the keyboard once the rows are rebuilt: the next one after a code is applied, so
    // Dave can type a loop with Enter or Tab between codes (the rows are rebuilt on every change).
    property int focusRow: -1

    signal back()

    component Label: Text {
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeSmall
    }

    component HeaderCell: Text {
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeLabel
        font.letterSpacing: Theme.labelLetterSpacing
    }

    ScrollView {
        id: scroll

        anchors.fill: parent
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: scroll.availableWidth - 2 * Theme.pagePadding
            x: Theme.pagePadding
            y: Theme.pagePadding
            spacing: Theme.gap14

            RowLayout {
                Layout.fillWidth: true

                Text {
                    text: page.model.title
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeTitle + 2
                    font.weight: Font.DemiBold
                }

                Item {
                    Layout.fillWidth: true
                }

                SecondaryButton {
                    text: "Cancel"
                    tone: Theme.bad
                    onClicked: page.back()
                }
            }

            // Name, layout, start and end.
            RowLayout {
                spacing: Theme.spacing

                ColumnLayout {
                    spacing: Theme.gap4

                    Label {
                        text: "Name"
                    }

                    TextInputField {
                        Layout.preferredWidth: Theme.journeyNameWidth
                        text: page.model.name
                        onTextEdited: page.model.name = text
                    }
                }

                ColumnLayout {
                    spacing: Theme.gap4

                    Label {
                        text: "Layout"
                    }

                    ComboBox {
                        id: layout

                        Layout.preferredWidth: Theme.journeyLayoutWidth
                        enabled: !page.model.layoutLocked
                        model: page.model.layouts
                        currentIndex: page.model.layoutIndex
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                        onActivated: index => page.model.layoutIndex = index

                        contentItem: Text {
                            leftPadding: Theme.gap10
                            text: layout.displayText
                            font: layout.font
                            color: Theme.textPrimary
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }

                        background: Rectangle {
                            implicitHeight: Theme.controlHeight
                            radius: Theme.radiusSmall
                            color: Theme.bg
                            border.color: Theme.border
                            border.width: Theme.borderWidth
                        }
                    }
                }

                ColumnLayout {
                    spacing: Theme.gap4

                    Label {
                        text: "Start and end"
                    }

                    TextInputField {
                        Layout.preferredWidth: Theme.icaoFieldWidth
                        enabled: !page.model.startLocked
                        text: page.model.startIcao
                        font.family: Theme.monoFontFamily
                        font.capitalization: Font.AllUppercase
                        onEditingFinished: if (text.trim().toUpperCase() !== page.model.startIcao) page.model.startIcao = text
                    }
                }

                Text {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: Theme.gap10
                    text: page.model.startText
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeFeed
                }
            }

            // Starting flight number and skipped last digits.
            RowLayout {
                spacing: Theme.spacing

                ColumnLayout {
                    spacing: Theme.gap4

                    Label {
                        text: "Starting flight no."
                    }

                    TextInputField {
                        Layout.preferredWidth: Theme.icaoFieldWidth
                        enabled: !page.model.numbersLocked
                        text: page.model.firstNumber
                        font.family: Theme.monoFontFamily
                        onTextEdited: page.model.firstNumber = text
                    }
                }

                ColumnLayout {
                    spacing: Theme.gap4

                    Label {
                        text: "Skip last digits"
                    }

                    Row {
                        spacing: Theme.gap4

                        Repeater {
                            model: 10

                            Rectangle {
                                id: digit

                                required property int index
                                readonly property bool skipped: page.model.skipDigits[index] === true

                                width: Theme.digitToggleSize
                                height: Theme.controlHeight
                                radius: Theme.radiusSmall
                                color: digit.skipped ? Theme.warnSurface : Theme.bg
                                border.color: digit.skipped ? Theme.warn : Theme.border
                                border.width: Theme.borderWidth
                                opacity: page.model.numbersLocked ? 0.45 : 1

                                Text {
                                    anchors.centerIn: parent
                                    text: digit.index
                                    color: digit.skipped ? Theme.warn : Theme.textPrimary
                                    font.family: Theme.monoFontFamily
                                    font.pixelSize: Theme.fontSizeBody
                                    font.strikeout: digit.skipped
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    enabled: !page.model.numbersLocked
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: page.model.setSkipDigit(digit.index, !digit.skipped)
                                }
                            }
                        }
                    }
                }
            }

            // The legs.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: legs.implicitHeight
                color: Theme.surface
                radius: Theme.radius
                border.color: Theme.border
                border.width: Theme.borderWidth

                ColumnLayout {
                    id: legs

                    anchors.left: parent.left
                    anchors.right: parent.right
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.margins: Theme.gap12
                        spacing: Theme.gap8

                        HeaderCell { Layout.preferredWidth: Theme.legSeqWidth; text: "#" }
                        HeaderCell { Layout.preferredWidth: Theme.legFromWidth; text: "FROM" }
                        HeaderCell { Layout.preferredWidth: Theme.legArrowWidth; text: "" }
                        HeaderCell { Layout.preferredWidth: Theme.icaoFieldWidth; text: "TO" }
                        HeaderCell { Layout.fillWidth: true; text: "AIRPORT" }
                        HeaderCell { Layout.preferredWidth: Theme.legDistanceWidth; text: "DISTANCE" }
                        HeaderCell { Layout.preferredWidth: Theme.legNumberWidth; text: "FLIGHT" }
                        HeaderCell { Layout.preferredWidth: Theme.legConnectingWidth; text: "CONNECTING" }
                        HeaderCell { Layout.preferredWidth: Theme.legRemoveWidth; text: "" }
                    }

                    Repeater {
                        model: page.model.rows

                        ColumnLayout {
                            id: leg

                            required property var modelData
                            required property int index

                            Layout.fillWidth: true
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: Theme.hairline
                                color: Theme.border
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.margins: Theme.gap6
                                Layout.leftMargin: Theme.gap12
                                Layout.rightMargin: Theme.gap12
                                spacing: Theme.gap8
                                opacity: leg.modelData.locked ? 0.55 : 1

                                Text {
                                    Layout.preferredWidth: Theme.legSeqWidth
                                    text: leg.modelData.seq
                                    color: Theme.textSecondary
                                    font.family: Theme.monoFontFamily
                                    font.pixelSize: Theme.fontSizeFeed
                                }

                                Text {
                                    Layout.preferredWidth: Theme.legFromWidth
                                    text: leg.modelData.from
                                    color: Theme.textSecondary
                                    font.family: Theme.monoFontFamily
                                    font.pixelSize: Theme.fontSizeBody
                                }

                                Text {
                                    Layout.preferredWidth: Theme.legArrowWidth
                                    text: "→"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeBody
                                }

                                TextInputField {
                                    id: legField

                                    Layout.preferredWidth: Theme.icaoFieldWidth
                                    readOnly: leg.modelData.locked
                                    text: leg.modelData.to
                                    placeholderText: leg.modelData.trailing ? "····" : ""
                                    font.family: Theme.monoFontFamily
                                    font.capitalization: Font.AllUppercase
                                    Component.onCompleted: {
                                        if (leg.index === page.focusRow) {
                                            page.focusRow = -1;
                                            forceActiveFocus();
                                        }
                                    }
                                    // Enter, leaving the field, or Save Airport on the add row (D-316).
                                    function apply() {
                                        const typed = text.trim().toUpperCase();
                                        if (typed === leg.modelData.to) return;
                                        page.focusRow = typed === "" ? leg.index : leg.index + 1;
                                        page.model.setLegDestination(leg.index, text);
                                    }

                                    onEditingFinished: apply()
                                }

                                // Takes no focus, so the field keeps it and doesn't apply the code a second time.
                                SecondaryButton {
                                    visible: leg.modelData.trailing
                                    focusPolicy: Qt.NoFocus
                                    enabled: legField.text.trim() !== ""
                                    text: "Save Airport"
                                    onClicked: legField.apply()
                                }

                                Text {
                                    Layout.fillWidth: true
                                    textFormat: Text.StyledText
                                    text: leg.modelData.trailing ? "next airport"
                                        : leg.modelData.warning === "" ? leg.modelData.airport
                                        : leg.modelData.airport + " <font color=\"" + Theme.warn + "\">· "
                                          + leg.modelData.warning + "</font>"
                                    color: leg.modelData.trailing ? Theme.textSecondary : Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeFeed
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.preferredWidth: Theme.legDistanceWidth
                                    text: leg.modelData.distance
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeFeed
                                }

                                Text {
                                    Layout.preferredWidth: Theme.legNumberWidth
                                    text: leg.modelData.number
                                    color: Theme.textPrimary
                                    font.family: Theme.monoFontFamily
                                    font.pixelSize: Theme.fontSizeBody
                                }

                                Item {
                                    Layout.preferredWidth: Theme.legConnectingWidth
                                    implicitHeight: connecting.implicitHeight

                                    CheckBox {
                                        id: connecting

                                        visible: !leg.modelData.trailing
                                        enabled: leg.modelData.canConnect
                                        opacity: enabled ? 1 : 0.35
                                        checked: leg.modelData.connecting
                                        onToggled: page.model.setConnecting(leg.index, checked)
                                    }

                                    // Where the chain's passengers boarded, so a tick on the wrong leg shows (D-319).
                                    Text {
                                        visible: leg.modelData.connectingFrom !== ""
                                        anchors.top: connecting.bottom
                                        anchors.topMargin: -Theme.gap6
                                        anchors.left: connecting.left
                                        anchors.leftMargin: connecting.leftPadding
                                        text: "FROM " + leg.modelData.connectingFrom
                                        color: Theme.journeyChain
                                        font.family: Theme.monoFontFamily
                                        font.pixelSize: Theme.fontSizeLabel
                                    }
                                }

                                Text {
                                    Layout.preferredWidth: Theme.legRemoveWidth
                                    visible: !leg.modelData.trailing && !leg.modelData.locked
                                    horizontalAlignment: Text.AlignHCenter
                                    text: "✕"
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeBody

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: page.model.removeLeg(leg.index)
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: Theme.hairline
                        color: Theme.border
                    }

                    // The footer: Close the loop, the rules, Create.
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.margins: Theme.gap12
                        spacing: Theme.spacing

                        Item {
                            Layout.preferredWidth: closeLoop.implicitWidth
                            implicitHeight: closeLoop.implicitHeight

                            SecondaryButton {
                                id: closeLoop

                                visible: page.model.closeLoopText !== ""
                                text: page.model.closeLoopText
                                onClicked: page.model.closeLoop()
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        // Flies the closed loop the other way (D-316).
                        SecondaryButton {
                            visible: page.model.canReverse
                            text: "Reverse Legs"
                            onClicked: page.model.reverseLegs()
                        }

                        ColumnLayout {
                            spacing: Theme.gap2

                            Text {
                                text: page.model.totalText
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSizeSmall
                            }

                            Repeater {
                                model: page.model.checks

                                Text {
                                    required property var modelData

                                    text: (modelData.ok ? "✓ " : "✕ ") + modelData.text
                                    color: modelData.ok ? Theme.good : Theme.bad
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSizeSmall
                                }
                            }
                        }

                        PrimaryButton {
                            text: page.model.saveText
                            enabled: page.model.canSave
                            onClicked: page.model.save()
                        }
                    }
                }
            }

            Item {
                implicitHeight: Theme.pagePadding
            }
        }
    }
}
