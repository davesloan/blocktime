// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Journeys (D-307). In 19a one line: none yet, or how many; 19b brings the list, New Journey and its buttons.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: page

    required property JourneyListModel journeys

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        spacing: Theme.spacing

        Card {
            Layout.fillWidth: true
            title: "Journeys"

            Text {
                text: page.journeys.emptyText
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
