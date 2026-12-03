// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The redesigned Live's map (docs/dashboard-redesign.md, milestone 20, D-324): the planned route as dots, the airports,
// the TOC, step and TOD ticks (the header's RouteMarks), the track flown in altitude bands against the plan's cruise
// and the airplane. The track is LiveTrack's, thinned as it grows, so `trackChanged` fires only when a point is kept;
// the airplane moves every sample. Live and the replay window each get one.

#pragma once

#include <vector>

#include <QGeoCoordinate>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "dashboard_header.h"
#include "live_track.h"
#include "recorder_bridge.h"

class LiveMapModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")

    Q_PROPERTY(QVariantList routeDots READ routeDots NOTIFY flightChanged)  // QGeoCoordinate, along the plan
    Q_PROPERTY(QVariantList fitPath READ fitPath NOTIFY flightChanged)      // the route's points: what the map frames
    Q_PROPERTY(QVariantList airports READ airports NOTIFY flightChanged)    // [{code, coordinate}]: origin, destination
    // [{band: "ground" | "low" | "middle" | "cruise", path: [QGeoCoordinate]}]
    Q_PROPERTY(QVariantList runs READ runs NOTIFY trackChanged)
    Q_PROPERTY(QVariantList ticks READ ticks NOTIFY ticksChanged)  // [{label, coordinate, bearing, reached}]
    // From liftoff at the airplane's real position; after block in at the destination.
    Q_PROPERTY(bool planeVisible READ planeVisible NOTIFY planeChanged)
    Q_PROPERTY(QGeoCoordinate plane READ plane NOTIFY planeChanged)

public:
    LiveMapModel(RecorderBridge& bridge, DashboardHeader& header, QObject* parent = nullptr);

    QVariantList routeDots() const { return routeDots_; }
    QVariantList fitPath() const { return fitPath_; }
    QVariantList airports() const { return airports_; }
    QVariantList runs() const { return runs_; }
    QVariantList ticks() const { return ticks_; }
    bool planeVisible() const { return planeVisible_; }
    QGeoCoordinate plane() const { return plane_; }

signals:
    void flightChanged();
    void trackChanged();
    void ticksChanged();
    void planeChanged();

private:
    void refreshFlight();  // a different LiveFlight generation: everything starts over
    void startOver();      // block out and interruptions: the track and the airplane
    void onSample();
    void onBlockEvent(const QString& type);
    void refreshTicks();
    void refreshPlane();
    void publishRuns();

    RecorderBridge& bridge_;
    DashboardHeader& header_;
    int generation_ = -1;
    std::vector<blocktime::RoutePoint> route_;
    blocktime::LiveTrack track_;
    QVariantList routeDots_, fitPath_, airports_, runs_, ticks_;
    QString ticksKey_;  // what the ticks were built from: kind, share and reached of each
    bool planeVisible_ = false;
    QGeoCoordinate plane_;
};
