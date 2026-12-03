// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "live_map_model.h"

#include <QVariantMap>

using namespace blocktime;

namespace {

// About 50 dots along the route, whatever its length: the map frames the whole route, so they land roughly 8–14 px
// apart (150 drew a solid line on Dave's first replay, D-324).
constexpr int kRouteDots = 50;

QVariant coordinate(double lat, double lon) { return QVariant::fromValue(QGeoCoordinate(lat, lon)); }

QString labelOf(const QString& kind) {
    if (kind == "toc") return QStringLiteral("TOC");
    if (kind == "tod") return QStringLiteral("TOD");
    return QStringLiteral("STEP");
}

}  // namespace

LiveMapModel::LiveMapModel(RecorderBridge& bridge, DashboardHeader& header, QObject* parent)
    : QObject(parent), bridge_(bridge), header_(header) {
    connect(&bridge_, &RecorderBridge::plannedFlightChanged, this, &LiveMapModel::refreshFlight);
    connect(&bridge_, &RecorderBridge::sampleChanged, this, &LiveMapModel::onSample);
    connect(&bridge_, &RecorderBridge::blockEvent, this, [this](const QString& type) { onBlockEvent(type); });
    connect(&bridge_, &RecorderBridge::flightEvent, this, [this](const QString& type) {
        if (type == "liftoff" || type == "touchdown") refreshPlane();
    });
    // The header moves the TOC, step and TOD marks as they're flown (D-273); it signals on every sample and each
    // second, so the ticks are rebuilt only when the marks changed.
    connect(&header_, &DashboardHeader::changed, this, &LiveMapModel::refreshTicks);
    refreshFlight();
}

void LiveMapModel::refreshFlight() {
    const LiveFlight& live = bridge_.live();
    if (live.generation() == generation_) return;
    generation_ = live.generation();
    const auto& flight = live.flight();
    route_ = flight ? flight->route : std::vector<RoutePoint>{};

    routeDots_.clear();
    for (const RoutePoint& p : blocktime::routeDots(route_, kRouteDots)) routeDots_ << coordinate(p.lat, p.lon);
    fitPath_.clear();
    for (const RoutePoint& p : route_) fitPath_ << coordinate(p.lat, p.lon);
    airports_.clear();
    if (flight && route_.size() >= 2) {
        airports_ << QVariantMap{{"code", QString::fromStdString(flight->origin)},
                                 {"coordinate", coordinate(route_.front().lat, route_.front().lon)}};
        airports_ << QVariantMap{{"code", QString::fromStdString(flight->destination)},
                                 {"coordinate", coordinate(route_.back().lat, route_.back().lon)}};
    }
    emit flightChanged();
    startOver();
}

void LiveMapModel::startOver() {
    const auto& flight = bridge_.live().flight();
    track_.reset(flight && flight->plan ? flight->plan->cruiseAltitudeFt : 0, routeLengthNm(route_));
    publishRuns();
    ticksKey_.clear();
    refreshTicks();
    refreshPlane();
}

void LiveMapModel::onSample() {
    const TelemetrySample& s = bridge_.lastSample();
    // From block out to block in (an open flight); a sample without a position yet is skipped.
    if (bridge_.flightOpen() && (s.latitudeDeg != 0 || s.longitudeDeg != 0)) {
        if (track_.add(s.latitudeDeg, s.longitudeDeg, bridge_.altitudeFt())) publishRuns();
    }
    refreshPlane();
}

void LiveMapModel::onBlockEvent(const QString& type) {
    if (type == "block_out" || type == "flight_interrupted") {
        startOver();
    } else {
        refreshPlane();
    }
}

void LiveMapModel::refreshTicks() {
    const QVariantList marks = header_.routeMarks();
    QString key;
    for (const QVariant& v : marks) {
        const QVariantMap m = v.toMap();
        key += m["kind"].toString() + ':' + QString::number(m["share"].toDouble(), 'f', 6) + ':' +
               (m["reached"].toBool() ? '1' : '0') + ';';
    }
    if (key == ticksKey_) return;
    ticksKey_ = key;
    QVariantList ticks;
    if (route_.size() >= 2) {
        for (const QVariant& v : marks) {
            const QVariantMap m = v.toMap();
            const RoutePlace place = placeAtShare(route_, m["share"].toDouble());
            ticks << QVariantMap{{"label", labelOf(m["kind"].toString())},
                                 {"coordinate", coordinate(place.lat, place.lon)},
                                 {"bearing", place.bearingDeg},
                                 {"reached", m["reached"].toBool()}};
        }
    }
    ticks_ = ticks;
    emit ticksChanged();
}

void LiveMapModel::refreshPlane() {
    const LiveFlight& live = bridge_.live();
    bool visible = false;
    QGeoCoordinate at;
    if ((live.blockIn() || live.settledBefore()) && !route_.empty()) {
        visible = true;  // after block in it sits at the destination
        at = QGeoCoordinate(route_.back().lat, route_.back().lon);
    } else if (live.airborne()) {
        const TelemetrySample& s = bridge_.lastSample();
        visible = true;
        at = QGeoCoordinate(s.latitudeDeg, s.longitudeDeg);
    }
    if (visible == planeVisible_ && at == plane_) return;
    planeVisible_ = visible;
    plane_ = at;
    emit planeChanged();
}

void LiveMapModel::publishRuns() {
    QVariantList runs;
    for (const TrackRun& run : track_.runs()) {
        QVariantList path;
        for (const TrackPoint& p : run.points) path << coordinate(p.lat, p.lon);
        runs << QVariantMap{{"band", QString::fromUtf8(bandName(run.band))}, {"path", path}};
    }
    runs_ = runs;
    emit trackChanged();
}
