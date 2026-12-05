// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The side menu (D-062): the brand mark and one NavButton per page. currentIndex is the page shown.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: sidebar

    // 0 = Your Flight, 1 = Flights, 2 = Fleet, 3 = Journeys, 4 = Flight Board, 5 = Money, 6 = Size Test
    property int currentIndex: 0
    // Every click, even on the page already shown: Journeys goes back to its list (D-316).
    signal navClicked(int index)
    // The airline's name under the brand; "" shows none.
    property string airlineName
    // Greyed until a rotation has a ship (D-144, D-340).
    property bool flightBoardEnabled: true
    // Page names, in the same order, for the header.
    readonly property var pageNames: entries.map(e => e.text)

    // Glyphs are Segoe Fluent Icons code points: SpeedHigh, History, Airplane, World (E909),
    // BulletedList (E8FD) for the Flight Board, Money (E8C7).
    readonly property var entries: [
        { glyph: "", text: "Your Flight" },
        { glyph: "", text: "Flights" },
        { glyph: "", text: "Fleet" },
        { glyph: "", text: "Journeys" },
        { glyph: "", text: "Flight Board" },
        { glyph: "", text: "Money" },
        { glyph: "\uED5E", text: "Size Test" }
    ]

    implicitWidth: Theme.sidebarWidth
    color: Theme.surface

    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: Theme.hairline
        color: Theme.border
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gap12
        spacing: Theme.gap4

        // Brand
        RowLayout {
            Layout.preferredHeight: Theme.headerHeight - 12
            Layout.leftMargin: Theme.gap8
            Layout.bottomMargin: Theme.gap8
            spacing: Theme.gap12

            // The app icon (icons/blocktime.svg), drawn at its pixel size so it stays sharp.
            Image {
                Layout.preferredWidth: Theme.logoSize
                Layout.preferredHeight: Theme.logoSize
                source: "qrc:/qt/qml/BlockTime/blocktime.svg"
                sourceSize.width: Theme.logoSize
                sourceSize.height: Theme.logoSize
            }

            Column {
                Text {
                    text: "BlockTime"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeTitle
                    font.weight: Font.DemiBold
                }
                Text {
                    visible: sidebar.airlineName !== ""
                    text: sidebar.airlineName
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
                Text {
                    text: "v" + Qt.application.version
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeLabel
                }
            }
        }

        Repeater {
            model: sidebar.entries

            NavButton {
                required property var modelData
                required property int index

                Layout.fillWidth: true
                glyph: modelData.glyph
                text: modelData.text
                selected: sidebar.currentIndex === index
                enabled: index !== 4 || sidebar.flightBoardEnabled
                opacity: enabled ? 1 : 0.4
                onClicked: {
                    sidebar.currentIndex = index;
                    sidebar.navClicked(index);
                }
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
