// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The in-flight panel (docs/dashboard.md "The in-flight panel", D-194..D-198; redesigned in milestone 20,
// docs/dashboard-redesign.md): from block out to block in, the counters and lamps, then the phase's readouts under them
// in one row. Cards flip when they change, several at once in a wave from left to right (D-198). From InFlightModel.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

InstrumentPanel {
    id: panel

    required property InFlightModel model

    property var waveQueue: []
    readonly property int readoutSlots: 6  // the most any phase shows (milestone 20), so cards persist and flip in place
    // The counters glide only while they can be seen (review 9.1): a gliding wheel keeps the window drawing every frame
    // (about 4% of a core in a 1x replay), so the panel hidden, before block out or on another page, stops it. A
    // minimised window needs nothing: Qt stops drawing it.
    readonly property bool glide: panel.model.animate && panel.visible

    // A card's content changed: it flips in the wave, by its x across the panel, whatever the row (D-198).
    function requestFlip(card: Item): void {
        panel.waveQueue.push(card)
        Qt.callLater(panel.runWave)
    }
    function runWave(): void {
        const queue = panel.waveQueue
        panel.waveQueue = []
        queue.sort((a, b) => {
            const pa = a.mapToItem(panel, 0, 0)
            const pb = b.mapToItem(panel, 0, 0)
            return pa.x - pb.x || pa.y - pb.y
        })
        for (let i = 0; i < queue.length; ++i) queue[i].flip(i * Theme.flipWaveStepMs)
    }

    paddingTop: Theme.inflightPaddingTop
    paddingSide: Theme.inflightPaddingSide

    component Placard: Rectangle {
        id: placardBox

        property string text

        width: placardText.implicitWidth + 2 * Theme.gap8
        height: placardText.implicitHeight + Theme.gap4
        radius: Theme.gap2
        color: Theme.panelTitleBg

        Text {
            id: placardText

            anchors.centerIn: parent
            text: placardBox.text
            color: Theme.panelTitleText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSizePanelTitle
            font.weight: Font.Bold
            font.letterSpacing: Theme.panelTitleSpacing
        }
    }

    Column {
        id: column

        width: parent.width
        spacing: Theme.inflightRowGap

        // The counters and lamps (milestone 20) in place of the lamp strip, the gauges and the ATC card.
        InstrumentBand {
            width: parent.width
            model: panel.model
            glide: panel.glide
        }

        // The phase's readouts (D-194): SOULS first, one row of at most six. After block in, Settle Up on the right gives
        // way to the summary once shut down and deboarded (0.15.1).
        Item {
            width: parent.width
            height: Math.max(phasePlacard.height, finishButton.visible ? finishButton.height : 0)

            Placard {
                id: phasePlacard

                anchors.verticalCenter: parent.verticalCenter
                text: panel.model.phaseTitle
            }
            PrimaryButton {
                id: finishButton

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: panel.model.finishable
                text: qsTr("Settle Up")
                onClicked: panel.model.finishFlight()
            }
        }
        Flow {
            id: readouts

            readonly property real unit: (width - (Theme.readoutColumns - 1) * Theme.readoutGap) / Theme.readoutColumns

            width: parent.width
            spacing: Theme.readoutGap

            Repeater {
                model: panel.readoutSlots

                FlipCard {
                    id: readoutCard

                    required property int index
                    readonly property var item: panel.model.readouts[readoutCard.index]

                    width: readoutCard.item?.wide ? 2 * readouts.unit + Theme.readoutGap : readouts.unit
                    visible: readoutCard.item !== undefined
                    // A value that ticks (fuel remaining) never flips (D-198).
                    key: readoutCard.item ? readoutCard.item.title + "|"
                                            + (readoutCard.item.ticks ? "" : readoutCard.item.value + "|" + readoutCard.item.stars)
                                          : ""
                    payload: readoutCard.item
                    animate: panel.model.animate
                    onFlipRequested: card => panel.requestFlip(card)

                    Readout {
                        width: readoutCard.width
                        title: readoutCard.shown?.title ?? ""
                        value: readoutCard.shown?.value ?? ""
                        unit: readoutCard.shown?.unit ?? ""
                        tag: readoutCard.shown?.tag ?? ""
                        flagged: readoutCard.shown?.flagged ?? false
                        words: readoutCard.shown?.words ?? false
                        stars: readoutCard.shown?.stars ?? -1
                        tagBelow: true
                    }
                }
            }
        }
    }
}
