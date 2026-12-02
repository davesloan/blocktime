// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Asks before something that can't be undone (D-316, D-317): a question, an optional line under it, "Keep it" and a
// red confirming button. Styled like CloseFlightDialog. Closing it any other way (Esc) is keeping it.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Dialog {
    id: dialog

    property string question   // the bold line
    property string detail     // the line under it; hidden when ""
    property string confirmText  // the red button
    property string keepText: "Keep it"

    signal confirmed()
    signal kept()

    property bool answered: false

    modal: true
    closePolicy: Popup.CloseOnEscape
    parent: Overlay.overlay
    anchors.centerIn: Overlay.overlay
    width: Math.min(Theme.dialogWidth, parent ? parent.width - 2 * Theme.pagePadding : Theme.dialogWidth)
    padding: Theme.pagePadding

    onOpened: dialog.answered = false
    onClosed: if (!dialog.answered) dialog.kept()

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius
        border.color: Theme.border
        border.width: Theme.borderWidth
    }

    Overlay.modal: Rectangle {
        color: "#99000000"
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap12

        Text {
            Layout.fillWidth: true
            text: dialog.question
            color: Theme.textPrimary
            wrapMode: Text.WordWrap
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeTitle
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            visible: dialog.detail !== ""
            text: dialog.detail
            color: Theme.textSecondary
            wrapMode: Text.WordWrap
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap4
            spacing: Theme.gap8

            Item {
                Layout.fillWidth: true
            }

            SecondaryButton {
                text: dialog.keepText
                onClicked: dialog.close()
            }

            DangerButton {
                text: dialog.confirmText
                onClicked: {
                    dialog.answered = true;
                    dialog.close();
                    dialog.confirmed();
                }
            }
        }
    }
}
