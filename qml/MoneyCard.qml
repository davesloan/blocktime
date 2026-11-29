// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The money card (D-234, D-235): the ring, the split-flap board and a working column, shared by the dispatch report
// and the Flight Summary. The working column is whatever the card is given as children: WorkingCard on the report,
// WorkingPanel on the summary. Three columns when there's room (a maximized 1920×1080 window, D-248); narrower, the
// working goes under the ring and the board.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Rectangle {
    id: card

    required property var rows       // FlipBoard's rows
    required property var slices     // MoneyRing's slices
    required property string selectedId
    required property var center     // {label, value, sub, tone}
    property int importCount: 0
    property bool imported: true
    property bool flipOnLoad: false  // the summary flips in once when Settle Up reveals it (D-235)

    default property alias working: workingColumn.data

    signal picked(string id)

    Layout.fillWidth: true
    implicitHeight: money.implicitHeight + 2 * Theme.pagePadding
    radius: Theme.radius
    color: Theme.surface
    border.color: Theme.border
    border.width: Theme.borderWidth

    GridLayout {
        id: money

        readonly property bool wide: width >= Theme.ringSize + board.implicitWidth + Theme.workingWidth
                                              + 2 * Theme.pagePadding

        anchors.fill: parent
        anchors.margins: Theme.pagePadding
        columns: wide ? 3 : 2
        columnSpacing: Theme.pagePadding
        rowSpacing: Theme.pagePadding

        MoneyRing {
            Layout.alignment: Qt.AlignTop
            slices: card.slices
            selectedId: card.selectedId
            centerLabel: card.center.label ?? ""
            centerValue: card.center.value ?? ""
            centerSub: card.center.sub ?? ""
            centerTone: card.center.tone ?? "none"
            onPicked: id => card.picked(id)
        }

        FlipBoard {
            id: board

            Layout.alignment: Qt.AlignTop
            rows: card.rows
            importCount: card.importCount
            imported: card.imported
            selectedId: card.selectedId
            flipOnLoad: card.flipOnLoad
            onPicked: id => card.picked(id)
        }

        ColumnLayout {
            id: workingColumn

            Layout.columnSpan: money.wide ? 1 : 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: money.wide ? Theme.workingWidth : 0
            spacing: Theme.gap12
        }
    }
}
