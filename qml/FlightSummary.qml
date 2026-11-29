// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One settled flight (docs/dispatch.md "The flight summary", D-235; the canvas board `Summary`): the header with
// Replay, Done for now and At Gate Turnaround; the map with the track in altitude colours and the readouts; the score
// card and "what this flight moved forward"; then the money as on the dispatch report, settled, with an amber tag on
// each line that moved since dispatch. Your Flight shows it after Settle Up (the board flips in once); Flights shows
// it for the selected flight, without the buttons. Debrief → swaps it for the debrief in place.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: card

    // FlightListModel.summary(row), .track(row) and .trackRuns(row).
    required property var summary
    required property var track
    property var runs: []
    required property string mapTileUrl
    required property string mapCacheDir
    required property string mapUserAgent
    required property ReviewWriter reviews
    property bool showActions: false
    property bool showDebrief: false
    // The Replay button (D-175): on Flights and on Your Flight, not in the replay window itself.
    property bool replayable: false
    // The board flips in once when the summary appears (Your Flight's Settle Up), not on Flights (D-235).
    property bool flipOnLoad: false
    // Under the buttons when Done for now or At Gate Turnaround was held back: GSX deboarding hasn't finished (D-253).
    property string endWarning: ""

    // The money card's selected line ("" for the whole flight), kept here: the summary is a snapshot, not a model.
    property string selectedId: ""
    property string shownFlightId: ""

    readonly property var money: card.summary.money ?? ({})
    readonly property var debrief: card.summary.debrief ?? ({})
    readonly property bool measured: card.debrief.measured ?? false
    readonly property bool wide: width >= Theme.summaryWideWidth

    signal turnaround()
    signal done()
    signal replay()

    // Another flight chosen on Flights: back to its summary, nothing selected.
    onSummaryChanged: {
        const id = card.summary.flightId ?? ""
        if (id !== card.shownFlightId) {
            card.shownFlightId = id
            card.selectedId = ""
            card.showDebrief = false
        }
    }

    component Label: Text {
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSizeLabel
        font.weight: Font.DemiBold
        font.letterSpacing: Theme.labelLetterSpacing
    }

    ScrollView {
        id: scroll

        anchors.fill: parent
        visible: !(card.measured && card.showDebrief)
        clip: true
        contentWidth: availableWidth

        ColumnLayout {
            width: scroll.availableWidth
            spacing: Theme.spacing

            // The header.
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap10

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gap4

                    Label {
                        text: "FLIGHT SUMMARY · " + (card.summary.dateText ?? "").toUpperCase()
                    }

                    Text {
                        Layout.fillWidth: true
                        text: card.summary.title ?? ""
                        elide: Text.ElideRight
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeValue
                        font.weight: Font.Bold
                    }

                    Text {
                        Layout.fillWidth: true
                        text: (card.summary.routeText ?? "")
                              + (card.summary.parkedText ? " · " + card.summary.parkedText.charAt(0).toLowerCase()
                                                           + card.summary.parkedText.slice(1) : "")
                        elide: Text.ElideRight
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeBody
                    }
                }

                // Why Replay is greyed: the flight's log isn't on this PC.
                Text {
                    visible: card.replayable && (card.summary.replayNote ?? "") !== ""
                    text: card.summary.replayNote ?? ""
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }

                SecondaryButton {
                    visible: card.replayable
                    enabled: (card.summary.replayNote ?? "") === ""
                    text: "Replay"
                    onClicked: card.replay()
                }

                SecondaryButton {
                    visible: card.showActions
                    text: "Done for now"
                    onClicked: card.done()
                }

                PrimaryButton {
                    visible: card.showActions
                    text: "At Gate Turnaround"
                    onClicked: card.turnaround()
                }
            }

            Text {
                Layout.fillWidth: true
                visible: card.showActions && card.endWarning !== ""
                text: card.endWarning
                horizontalAlignment: Text.AlignRight
                color: Theme.warn
                wrapMode: Text.WordWrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSizeBody
            }

            // The flight in one picture, with the score and what it moved forward beside it (under it when narrow).
            GridLayout {
                Layout.fillWidth: true
                columns: card.wide ? 2 : 1
                columnSpacing: Theme.spacing
                rowSpacing: Theme.spacing

                SummaryMap {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.summaryMapHeight
                    track: card.track
                    runs: card.runs ?? []
                    readouts: card.summary.readouts ?? []
                    tileUrl: card.mapTileUrl
                    cacheDir: card.mapCacheDir
                    userAgent: card.mapUserAgent
                }

                ColumnLayout {
                    Layout.fillWidth: !card.wide
                    Layout.preferredWidth: card.wide ? Theme.summarySideWidth : -1
                    Layout.fillHeight: true
                    spacing: Theme.spacing

                    ScoreCard {
                        Layout.fillWidth: true
                        scoreCard: card.summary.scoreCard ?? ({})
                        onDebrief: card.showDebrief = true
                    }

                    ProgressCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        progress: card.summary.progress ?? ({})
                        milestones: card.summary.milestones ?? []
                    }
                }
            }

            // The money as on the dispatch report, settled (D-235).
            MoneyCard {
                rows: card.money.rows ?? []
                slices: (card.money.ring ?? ({})).slices ?? []
                selectedId: card.selectedId
                center: (card.money.centers ?? ({}))[card.selectedId] ?? (card.money.centers ?? ({}))[""] ?? ({})
                flipOnLoad: card.flipOnLoad
                onPicked: id => card.selectedId = (id === card.selectedId) ? "" : id

                WorkingPanel {
                    Layout.fillWidth: true
                    selectedId: card.selectedId
                    hint: card.money.hint ?? ""
                    selection: (card.money.details ?? ({}))[card.selectedId] ?? ({})
                }
            }
        }
    }

    // The debrief, in place of the summary (D-235).
    ColumnLayout {
        anchors.fill: parent
        visible: card.measured && card.showDebrief
        spacing: Theme.spacing

        SecondaryButton {
            text: "← Summary"
            onClicked: card.showDebrief = false
        }

        DebriefPanel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            debrief: card.debrief
            flightId: card.summary.flightId ?? ""
            reviews: card.reviews
        }
    }
}
