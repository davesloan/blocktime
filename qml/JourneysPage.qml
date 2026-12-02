// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Journeys (D-307, mockup m19 v4 screens 1 to 3): New Journey, then a card per journey, flying first. A card opens the
// journey's page (19c, D-314); New Journey and Edit legs open the form in place of the list or the page, and come back
// to where they were opened from.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: page

    required property JourneyListModel journeys
    required property NewJourneyModel newJourney
    required property JourneyPageModel journey
    required property FlightListModel flights
    required property string mapTileUrl
    required property string mapCacheDir
    required property string mapUserAgent
    property bool formOpen: false  // New Journey (or Edit legs) instead of the list; --new-journey opens it
    property bool journeyOpen: false  // a journey's page instead of the list; --journey opens it

    signal newJourneyRequested()
    signal continueJourneyRequested(int airplaneId)
    signal yourFlightRequested()
    signal openFlightRequested(string logFlightId)
    signal flyLegRequested(int airplaneId, int legIndex)  // a parked ship clicked on a leg (D-317)

    // Back on Journeys: the page reads its journey again (a leg may have been planned or flown meanwhile).
    onVisibleChanged: if (page.visible && page.journeyOpen) page.journey.reload()

    // The sidebar's Journeys (D-316): the list, closing a journey's page or the form (an unsaved form is dropped).
    function showList() {
        page.formOpen = false;
        page.journeyOpen = false;
    }

    // Clone This Journey (D-316): New Journey filled from the journey.
    function cloneJourney(journeyId) {
        if (page.newJourney.cloneFrom(journeyId)) page.formOpen = true;
    }

    function openJourney(journeyId) {
        if (page.journey.open(journeyId)) page.journeyOpen = true;
    }

    onNewJourneyRequested: {
        page.newJourney.clear();
        page.formOpen = true;
    }

    // Edit legs (D-312), from a journey's page.
    function editLegs(journeyId) {
        if (page.newJourney.edit(journeyId)) page.formOpen = true;
    }

    Connections {
        target: page.newJourney

        function onSaved() { page.formOpen = false; }
    }

    Connections {
        target: page.journey

        function onDeleted() { page.journeyOpen = false; }
    }

    JourneyPage {
        anchors.fill: parent
        visible: page.journeyOpen && !page.formOpen
        model: page.journey
        flights: page.flights
        mapTileUrl: page.mapTileUrl
        mapCacheDir: page.mapCacheDir
        mapUserAgent: page.mapUserAgent
        onBack: page.journeyOpen = false
        onEditLegs: journeyId => page.editLegs(journeyId)
        onContinueJourney: airplaneId => page.continueJourneyRequested(airplaneId)
        onYourFlight: page.yourFlightRequested()
        onOpenFlight: logFlightId => page.openFlightRequested(logFlightId)
        onFlyLeg: (airplaneId, legIndex) => page.flyLegRequested(airplaneId, legIndex)
    }

    NewJourneyPage {
        anchors.fill: parent
        visible: page.formOpen
        model: page.newJourney
        onBack: page.formOpen = false
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !page.formOpen && !page.journeyOpen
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
                onClicked: journeyId => page.openJourney(journeyId)
                onCloneRequested: journeyId => page.cloneJourney(journeyId)
            }
        }
    }
}
