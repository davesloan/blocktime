// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the dashboard's header shows (docs/dashboard.md, "The header" and "Milestone 12: how the header is built";
// D-151, D-180, D-182): the identity row, the route arc and its texts. The status lines, checklist and pill come from
// RecorderBridge. The flight, its times, route progress and predictions are the bridge's LiveFlight (review 3.3,
// D-301): this keeps only what it draws, the arc and the TOC, step and TOD marks. Live and the replay window each get
// one.

#pragma once

#include <optional>
#include <string>

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "planned_flight.h"
#include "flight_source.h"
#include "predictions.h"
#include "recorder_bridge.h"
#include "route_marks.h"
#include "route_progress.h"

class DashboardHeader : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")

    // A planned flight, an open flight or a summary.
    Q_PROPERTY(bool visible READ visible NOTIFY changed)
    Q_PROPERTY(QString airlineIcao READ airlineIcao NOTIFY changed)
    Q_PROPERTY(QString airlineName READ airlineName NOTIFY changed)
    Q_PROPERTY(QString flightNumber READ flightNumber NOTIFY changed)
    Q_PROPERTY(QString flightText READ flightText NOTIFY changed)  // "Flight 1231"
    Q_PROPERTY(QString citiesText READ citiesText NOTIFY changed)  // "San Diego to Las Vegas"
    // "Around the World · leg 14 of 32" while the flight is a journey leg (D-314); "" otherwise
    Q_PROPERTY(QString journeyText READ journeyText NOTIFY changed)
    // The plan's block time before block out (clockIsPlan), the running clock, then the final block time.
    Q_PROPERTY(QString clockText READ clockText NOTIFY changed)
    Q_PROPERTY(bool clockIsPlan READ clockIsPlan NOTIFY changed)
    Q_PROPERTY(QString originIcao READ originIcao NOTIFY changed)
    Q_PROPERTY(QString originName READ originName NOTIFY changed)
    // "Departing soon" until liftoff, then "Departed 1:22 PM" (block out; D-184)
    Q_PROPERTY(QString originLine READ originLine NOTIFY changed)
    Q_PROPERTY(QString destinationIcao READ destinationIcao NOTIFY changed)
    Q_PROPERTY(QString destinationName READ destinationName NOTIFY changed)
    // "Arrival 2:27 PM" (the estimate, D-192), then at block in "Arrived 2:24 PM · Gate 4" (D-184)
    Q_PROPERTY(QString destinationLine READ destinationLine NOTIFY changed)
    // From block out: "On time", "Early ~4m", "Delayed ~4m"; at block in without the ~ (D-192). "" before block out.
    Q_PROPERTY(QString punctualityText READ punctualityText NOTIFY changed)
    Q_PROPERTY(QString punctuality READ punctuality NOTIFY changed)  // "", "on_time", "early", "delayed": the colour
    // "127 NM flown · 103 NM to go"
    Q_PROPERTY(QString distanceText READ distanceText NOTIFY changed)
    // "FL350 · M.74" from liftoff to touchdown (D-210), on a line of its own (milestone 20); "" otherwise
    Q_PROPERTY(QString altitudeSpeedText READ altitudeSpeedText NOTIFY changed)
    // D-273: [{kind: "toc" | "step" | "tod", share, reached}], at the plan's places until flown, then where they happened
    Q_PROPERTY(QVariantList routeMarks READ routeMarks NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)                 // 0..1 along the route
    // AltitudeArc::kPieces numbers: each piece's altitude as a share of the plan's cruise (0..1), -1 not flown.
    Q_PROPERTY(QVariantList arcShares READ arcShares NOTIFY changed)

public:
    // Sets the bridge's flight source to `planned` (RecorderBridge::setFlightSource).
    DashboardHeader(RecorderBridge& bridge, FlightSource& planned, QString airlineIcao, QString airlineName,
                    QObject* parent = nullptr);

    bool visible() const;
    QString airlineIcao() const { return airlineIcao_; }
    QString airlineName() const { return airlineName_; }
    QString flightNumber() const;
    QString flightText() const;
    QString citiesText() const;
    QString journeyText() const;
    QString clockText() const;
    bool clockIsPlan() const;
    QString originIcao() const;
    QString originName() const;
    QString originLine() const;
    QString destinationIcao() const;
    QString destinationName() const;
    QString destinationLine() const;
    QString punctualityText() const;
    QString punctuality() const;
    QString distanceText() const;
    QString altitudeSpeedText() const;
    QVariantList routeMarks() const;
    // The predictions for the in-flight panel (InFlightModel) and the lines above; nothing without a plan's times.
    blocktime::Predictions predictions() const;
    double progress() const { return bridge_.live().progress().share(); }
    QVariantList arcShares() const;

signals:
    void changed();

private:
    void refreshFlight();
    void resetFlight();  // block out and interrupts: the arc and the marks start again
    void onSample();
    void onFlightEvent(const QString& type, const QVariantMap& data);
    // The arrival time and the time it is measured against: the predictions, or without navlog times the plan's
    // block time (D-213). The arrival is block in's once blocked in; no reference before block out.
    std::optional<blocktime::TimePoint> arrivalEstimate() const;
    std::optional<blocktime::TimePoint> punctualityReference() const;
    void onBlockEvent(const QString& type);
    void buildMarks();  // the plan's TOC, steps and TOD, none reached
    void updateTimer();
    int planBlockS() const;

    const blocktime::LiveFlight& live() const { return bridge_.live(); }

    RecorderBridge& bridge_;
    FlightSource& planned_;
    QString airlineIcao_, airlineName_;
    int generation_ = -1;  // the LiveFlight generation the arc and marks were built for
    blocktime::AltitudeArc arc_;
    blocktime::RouteMarks marks_{std::nullopt, {}, std::nullopt};
    QTimer timer_;  // once a second, only while a clock or an estimate moves
};
