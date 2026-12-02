// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A journey's leg bar (D-307, mockup m19 v4): one segment per leg, its width by distance; flown filled, the next
// striped, the rest dark; a connecting leg butts onto the leg before it, so a chain reads as one block.

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)

Item {
    id: bar

    // JourneyListModel.legBar: {share, state: "flown" | "next" | "todo", joinsPrevious} per leg
    required property var legs
    property color flownColour: Theme.journey

    readonly property int gaps: {
        let n = 0;
        for (let i = 1; i < legs.length; ++i) if (!legs[i].joinsPrevious) ++n;
        return n;
    }

    implicitHeight: Theme.legBarHeight

    Row {
        anchors.fill: parent

        Repeater {
            model: bar.legs

            Item {
                id: segment

                required property var modelData
                required property int index

                readonly property bool joinedToNext: index + 1 < bar.legs.length && bar.legs[index + 1].joinsPrevious

                width: Math.max(1, segment.modelData.share * (bar.width - bar.gaps * Theme.legBarGap))
                       + (segment.joinedToNext || index + 1 === bar.legs.length ? 0 : Theme.legBarGap)
                height: bar.height

                Rectangle {
                    id: fill

                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: segment.width - (segment.joinedToNext || segment.index + 1 === bar.legs.length
                                            ? 0 : Theme.legBarGap)
                    radius: segment.joinedToNext || segment.modelData.joinsPrevious ? 0 : Theme.legBarRadius
                    color: segment.modelData.state === "flown" ? bar.flownColour
                         : segment.modelData.state === "next" ? Theme.journeyStripe
                         : Theme.legTodo
                    clip: true

                    // The next leg's stripes: drawn once, never animated.
                    Canvas {
                        anchors.fill: parent
                        visible: segment.modelData.state === "next"
                        onWidthChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d");
                            ctx.reset();
                            ctx.strokeStyle = Theme.journey;
                            ctx.lineWidth = Theme.legStripeWidth * 0.7;
                            const step = Theme.legStripeWidth * 2;
                            for (let x = -height; x < width + height; x += step) {
                                ctx.beginPath();
                                ctx.moveTo(x, height);
                                ctx.lineTo(x + height, 0);
                                ctx.stroke();
                            }
                        }
                    }
                }
            }
        }
    }
}
