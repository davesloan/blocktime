// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Journeys (D-307, mockup m19 v4 screens 1 and 3): New Journey, then a card per journey, flying first; New Journey
// opens its form in place of the list. Start, Resume, Pause, Delete and Edit legs come with a journey's page in 19c
// (D-311).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: page

    required property JourneyListModel journeys
    required property NewJourneyModel newJourney
    property bool formOpen: false  // New Journey (or Edit legs) instead of the list; --new-journey opens it

    signal newJourneyRequested()

    onNewJourneyRequested: {
        page.newJourney.clear();
        page.formOpen = true;
    }

    // Edit legs (D-312): the button comes with a journey's page in 19c.
    function editLegs(journeyId) {
        if (page.newJourney.edit(journeyId)) page.formOpen = true;
    }

    Connections {
        target: page.newJourney

        function onSaved() { page.formOpen = false; }
    }

    NewJourneyPage {
        anchors.fill: parent
        visible: page.formOpen
        model: page.newJourney
        onBack: page.formOpen = false
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !page.formOpen
        anchors.margins: Theme.pagePadding
        spacing: Theme.gap14

        RowLayout {
            Layout.fillWidth: true

            Text {
                text: "Journeys"
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeTitle + 2
                font.weight: Font.DemiBold
            }

            Item {
                Layout.fillWidth: true
            }

            PrimaryButton {
                text: "New Journey"
                onClicked: page.newJourneyRequested()
            }
        }

        Text {
            visible: page.journeys.emptyText !== ""
            text: page.journeys.emptyText
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizeBody
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Theme.gap12
            model: page.journeys
            boundsBehavior: Flickable.StopAtBounds

            delegate: JourneyCard {
                width: ListView.view.width
            }
        }
    }
}
