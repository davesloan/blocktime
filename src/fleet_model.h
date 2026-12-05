// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Fleet screen (D-241, docs/fleet.md): the airline as a character sheet (slots open, the next slot, hours, cash)
// and a card per airplane in the fleet, in lease order, with its main button. A ship flying a journey has the
// "journey" group and Continue Journey (D-307); a ship on a rotation the "rotation" group (milestone 21, D-328).

#pragma once

#include <map>
#include <vector>

#include <QAbstractListModel>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "airline_queries.h"
#include "logbook.h"
#include "money.h"

// A ship on a rotation: the rotation's name, and whether it's paused (then Dave may fly it, D-328).
struct RotationCardState {
    QString name;
    bool paused = false;
};

// Everything the Fleet screen shows, from the airline session and the planned flight.
struct FleetState {
    std::vector<blocktime::AirplaneView> airplanes;  // returned ones are left out of the cards
    QStringList notices;
    double hoursFlown = 0;
    blocktime::Logbook logbook = blocktime::emptyLogbook();  // D-293
    blocktime::Cents cashCents = 0;
    QString airlineName, airlineCode, callsign;
    std::int64_t plannedAirplaneId = 0;  // the ship with the planned or in-progress flight; 0 for none
    QString plannedLeg;           // "XLY 12 · KSAN → KLAX"
    // Ships flying a journey (D-307): "Around the World · next RCTP → RJTT".
    std::map<std::int64_t, QString> journeyByAirplane;
    std::map<std::int64_t, RotationCardState> rotationByAirplane;  // milestone 21
};

class FleetModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(QString airlineName READ airlineName NOTIFY changed)
    Q_PROPERTY(QString airlineCode READ airlineCode NOTIFY changed)
    Q_PROPERTY(QString callsign READ callsign NOTIFY changed)
    Q_PROPERTY(int slotsOpen READ slotsOpen NOTIFY changed)
    Q_PROPERTY(int slotsMax READ slotsMax CONSTANT)
    Q_PROPERTY(int emptySlots READ emptySlots NOTIFY changed)
    Q_PROPERTY(double nextSlotHours READ nextSlotHours NOTIFY changed)       // 0 once all 20 are open
    Q_PROPERTY(double nextSlotProgress READ nextSlotProgress NOTIFY changed)  // 0..1 through the current 10 h
    Q_PROPERTY(QString nextSlotText READ nextSlotText NOTIFY changed)        // "23.4 / 30 h"
    Q_PROPERTY(QVariantList lockedSlotHours READ lockedSlotHours NOTIFY changed)
    Q_PROPERTY(QString hoursText READ hoursText NOTIFY changed)
    Q_PROPERTY(QString cashText READ cashText NOTIFY changed)
    // The pilot logbook (D-293, D-299): rows 737, 777, Total, each {label, flights, hours, average, splitText} as
    // text and `share`, its fraction of all block hours (0 with none), for the stat tiles' split bar.
    Q_PROPERTY(QVariantList logbookRows READ logbookRows NOTIFY changed)
    Q_PROPERTY(QString longestRoute READ longestRoute NOTIFY changed)        // "KSAN–KSLC  1:59"; "" with no flights
    Q_PROPERTY(QString longestAirplane READ longestAirplane NOTIFY changed)  // "Ship 6 (777-300ER Standard)"; "" with none
    Q_PROPERTY(QStringList notices READ notices NOTIFY changed)

public:
    enum Role { Ship = Qt::UserRole + 1, AirplaneId, Title, Place, Leg, Glyph, Button, ButtonEnabled, Group };

    explicit FleetModel(FleetState state, QObject* parent = nullptr);

    void reset(FleetState state);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE int airplaneIdAt(int row) const;  // 0 for a row that doesn't exist

    QString airlineName() const { return state_.airlineName; }
    QString airlineCode() const { return state_.airlineCode; }
    QString callsign() const { return state_.callsign; }
    int slotsOpen() const;
    int slotsMax() const;
    int emptySlots() const;
    double nextSlotHours() const;
    double nextSlotProgress() const;
    QString nextSlotText() const;
    QVariantList lockedSlotHours() const;
    QString hoursText() const;
    QString cashText() const;
    QVariantList logbookRows() const;
    QString longestRoute() const;
    QString longestAirplane() const;
    QStringList notices() const { return state_.notices; }
    std::int64_t plannedAirplaneId() const { return state_.plannedAirplaneId; }
    QString plannedLeg() const { return state_.plannedLeg; }

signals:
    void changed();

private:
    FleetState state_;
    std::vector<blocktime::AirplaneView> cards_;  // in the fleet, by airplane id (lease order)
};
