// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The phase pill with its marker, the three status lines and the shutdown checklist after block in (D-151, D-152,
// D-135), across the whole page under the header and the map (milestone 20, docs/dashboard-redesign.md). Moved out of
// the header unchanged, except that a click on the pill no longer collapses anything (D-187's collapse is gone).

pragma ComponentBehavior: Bound

import QtQuick
import BlockTime  // explicit, so hot reload from the source folder still sees the module (D-055)
import QtQuick.Layouts

Item {
    id: band

    required property RecorderBridge recorder

    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column

        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0

        // 2. The phase pill: six equal sections, done cyan, current green.
        Row {
            id: pill

            Layout.fillWidth: true
            Layout.preferredHeight: Theme.phasePillHeight
            spacing: Theme.phasePillGap

            readonly property real sectionWidth: (width - Theme.phasePillGap * 5) / 6

            Repeater {
                id: sections

                // A fixed count, so the sections stay and their colours fade when a stage changes (a new list each time
                // would rebuild them in the new colour).
                model: band.recorder.pill.length

                Item {
                    id: section

                    required property int index
                    readonly property var modelData: band.recorder.pill[index]

                    readonly property bool first: index === 0
                    readonly property bool last: index === sections.count - 1
                    readonly property string state_: section.modelData.state
                    readonly property color fill: state_ === "done" ? Theme.phaseDone
                                                : state_ === "current" ? Theme.good : Theme.surfaceRaised

                    width: pill.sectionWidth
                    height: pill.height

                    // The section's shape: rounded at the bar's two ends only.
                    Rectangle {
                        anchors.fill: parent
                        radius: section.first || section.last ? height / 2 : 0
                        color: section.fill

                        Behavior on color { ColorAnimation { duration: Theme.pillColorMs } }
                    }

                    Rectangle {
                        visible: section.first || section.last
                        x: section.first ? parent.width / 2 : 0
                        width: parent.width / 2
                        height: parent.height
                        color: section.fill

                        Behavior on color { ColorAnimation { duration: Theme.pillColorMs } }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: section.modelData.name
                        color: section.state_ === "done" ? Theme.textOnDone
                             : section.state_ === "current" ? Theme.textOnGood : Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSizeFeed
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        // 3. The marker: its point in the pill, sliding to the current sub-phase with a little bounce, the name under it.
        Item {
            id: markerRow

            readonly property var at: band.recorder.pillMarker
            property bool ready: false  // no slide when the page first appears

            Layout.fillWidth: true
            Layout.topMargin: -Theme.pillMarkerOverlap
            implicitHeight: Theme.pillMarkerRowHeight
            Component.onCompleted: Qt.callLater(() => markerRow.ready = true)

            Item {
                id: marker

                // In sections (2.5: the middle of the third), so a window resize moves it without a slide.
                property real position: markerRow.at.section + (markerRow.at.part + 0.5) / markerRow.at.parts

                x: position * pill.sectionWidth + Math.min(Math.floor(position), 5) * Theme.phasePillGap
                height: parent.height

                Behavior on position {
                    enabled: markerRow.ready
                    NumberAnimation {
                        duration: Theme.pillMarkerMoveMs
                        easing.type: Easing.OutBack
                        easing.overshoot: Theme.bounceOvershoot
                    }
                }

                Canvas {
                    id: markerShape

                    // A square with a pointed top, with room around it for the shadow.
                    x: -width / 2
                    width: Theme.pillMarkerWidth + Theme.gap4
                    height: Theme.pillMarkerHeight + Theme.gap4

                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        const w = Theme.pillMarkerWidth - 1
                        const h = Theme.pillMarkerHeight - 1
                        const left = (width - w) / 2
                        const topY = 0.5
                        const shoulder = topY + h * Theme.pillMarkerShoulder
                        const outline = () => {
                            ctx.beginPath()
                            ctx.moveTo(left + w / 2, topY)
                            ctx.lineTo(left + w, shoulder)
                            ctx.lineTo(left + w, topY + h)
                            ctx.lineTo(left, topY + h)
                            ctx.lineTo(left, shoulder)
                            ctx.closePath()
                        }
                        const fill = ctx.createLinearGradient(0, topY, 0, topY + h)
                        fill.addColorStop(0, Theme.pillMarkerTop)
                        fill.addColorStop(0.45, Theme.bad)
                        fill.addColorStop(1, Theme.pillMarkerBottom)
                        ctx.shadowColor = Theme.pillMarkerShadow
                        ctx.shadowOffsetY = Theme.pillMarkerShadowOffset
                        ctx.shadowBlur = Theme.pillMarkerShadowBlur
                        outline()
                        ctx.fillStyle = fill
                        ctx.fill()
                        ctx.shadowColor = "transparent"
                        ctx.lineWidth = 1
                        ctx.lineJoin = "round"
                        ctx.strokeStyle = Theme.pillMarkerEdge
                        outline()
                        ctx.stroke()
                        // The shine along the point.
                        ctx.globalAlpha = Theme.pillMarkerShineOpacity
                        ctx.beginPath()
                        ctx.moveTo(left + 1.5, shoulder + 0.7)
                        ctx.lineTo(left + w / 2, topY + 2.1)
                        ctx.lineTo(left + w - 1.5, shoulder + 0.7)
                        ctx.stroke()
                        ctx.globalAlpha = 1
                    }
                }

                Text {
                    x: -width / 2
                    y: Theme.pillMarkerHeight + Theme.gap2
                    text: markerRow.at.label
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }

        // 4. The status lines: now, the one before (with its time) and the one before that. A new line rolls in from
        // above while the others drop a slot, smaller and greyer, and the oldest fades out.
        Item {
            id: status

            readonly property var source: band.recorder.statusLines
            property bool instant: true  // a rebuild (the first fill, a replay seek) doesn't animate

            // A new line pushed on top, as the recorder adds them, rolls; any other change is set without animation.
            function sync(): void {
                const next = status.source
                let topIndex = -1
                let visible = 0
                for (let i = 0; i < lines.count; ++i) {
                    const place = lines.get(i).place
                    if (place === 0) topIndex = i
                    if (place < 3) ++visible
                }
                const topWords = topIndex >= 0 ? lines.get(topIndex).words : ""
                if (topIndex >= 0 && next.length >= 2 && next[0].text !== topWords && next[1].text === topWords) {
                    for (let i = 0; i < lines.count; ++i) {
                        const place = lines.get(i).place + 1
                        lines.setProperty(i, "place", Math.min(place, 3))
                        if (place < next.length && place < 3) lines.setProperty(i, "time", next[place].time)
                    }
                    lines.append({ words: next[0].text, time: next[0].time, place: 0, entering: true })
                    leaving.restart()
                    return
                }
                if (visible === Math.min(next.length, 3)) {
                    for (let i = 0; i < lines.count; ++i) {
                        const place = lines.get(i).place
                        if (place >= 3) continue
                        lines.setProperty(i, "words", next[place].text)
                        lines.setProperty(i, "time", next[place].time)
                    }
                    return
                }
                status.instant = true
                lines.clear()
                for (let i = 0; i < next.length && i < 3; ++i)
                    lines.append({ words: next[i].text, time: next[i].time, place: i, entering: false })
                Qt.callLater(() => status.instant = false)
            }

            Layout.fillWidth: true
            Layout.topMargin: Theme.gap6
            implicitHeight: Theme.statusBlockHeight
            onSourceChanged: Qt.callLater(status.sync)  // a burst (a replay seek) becomes one rebuild
            Component.onCompleted: sync()

            ListModel {
                id: lines
            }

            Timer {
                id: leaving

                interval: Theme.statusRemoveMs
                onTriggered: {
                    for (let i = lines.count - 1; i >= 0; --i)
                        if (lines.get(i).place >= 3) lines.remove(i)
                }
            }

            Repeater {
                model: lines

                Text {
                    id: line

                    required property string words
                    required property string time
                    required property int place
                    required property bool entering

                    property bool arrived: !entering
                    readonly property int at: arrived ? Math.min(place, 3) : -1

                    width: status.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    text: line.place === 0 || line.time === "" ? line.words : line.words + " · " + line.time
                    y: at < 0 ? Theme.statusEnterY : at === 0 ? 0 : at === 1 ? Theme.statusSlot1Y
                     : at === 2 ? Theme.statusSlot2Y : Theme.statusLeaveY
                    color: at <= 0 ? Theme.textPrimary : at === 1 ? Theme.textSecondary : Theme.textMuted
                    opacity: at < 0 || at >= 3 ? 0 : 1
                    font.family: Theme.fontFamily
                    font.pixelSize: at <= 0 ? Theme.fontSizeStatus : at === 1 ? Theme.fontSizeFeed
                                  : at === 2 ? Theme.fontSizeSmall : Theme.fontSizeStatusLeaving
                    font.weight: at <= 0 ? Font.DemiBold : Font.Normal
                    Component.onCompleted: if (entering) Qt.callLater(() => { if (line) line.arrived = true })

                    transform: Rotation {
                        origin.x: line.width / 2
                        origin.y: 0
                        axis { x: 1; y: 0; z: 0 }
                        angle: line.at < 0 ? Theme.statusEnterAngle : 0

                        Behavior on angle {
                            enabled: !status.instant
                            NumberAnimation {
                                duration: Theme.statusRollMs
                                easing.type: Easing.OutBack
                                easing.overshoot: Theme.bounceOvershoot
                            }
                        }
                    }

                    Behavior on y {
                        enabled: !status.instant
                        NumberAnimation {
                            duration: Theme.statusRollMs
                            easing.type: Easing.OutBack
                            easing.overshoot: Theme.bounceOvershoot
                        }
                    }
                    Behavior on font.pixelSize {
                        enabled: !status.instant
                        NumberAnimation { duration: Theme.statusFadeMs }
                    }
                    Behavior on color {
                        enabled: !status.instant
                        ColorAnimation { duration: Theme.statusFadeMs }
                    }
                    Behavior on opacity {
                        enabled: !status.instant
                        NumberAnimation { duration: Theme.statusFadeMs }
                    }
                }
            }
        }

        // After block in: the shutdown checklist (D-135), informational only.
        Row {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.gap6
            visible: band.recorder.checklist.length > 0
            spacing: Theme.spacing

            Repeater {
                model: band.recorder.checklist

                Text {
                    id: check

                    required property var modelData

                    text: (check.modelData.done ? "✓  " : "○  ") + check.modelData.text
                    color: check.modelData.done ? Theme.good : Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
        }
    }
}
