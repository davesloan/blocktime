// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Flight Board for QML (docs/rotations.md "The Flight Board", D-340): three keyed boards, so a row whose keys
// stay put updates in place and only its changed cells flip; the map's planes and airports; the titles and the clock.
// Refreshed once a minute and after each engine advance, never while Dave records (D-144). Display only: the rows
// come from flightBoard (flight_board.h).

#pragma once

#include <chrono>
#include <functional>
#include <vector>

#include <QAbstractListModel>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "flight_board.h"

class BoardListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role { KeyRole = Qt::UserRole + 1, AirplaneIdRole, JourneyIdRole, CellsRole, StatusToneRole, TimeToneRole,
                RotationNameRole, LayoutRole };

    explicit BoardListModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return rowCount(); }

    // Same keys in the same order: dataChanged for each changed row only. Otherwise a model reset.
    void setRows(std::vector<blocktime::FlightBoardRow> rows);

signals:
    void countChanged();

private:
    std::vector<blocktime::FlightBoardRow> rows_;
};

class FlightBoardModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(BoardListModel* now READ now CONSTANT)
    Q_PROPERTY(BoardListModel* later READ later CONSTANT)
    Q_PROPERTY(BoardListModel* earlier READ earlier CONSTANT)
    Q_PROPERTY(QVariantList planes READ planes NOTIFY changed)      // {airplaneId, journeyId, lat, lon, heading, airborne, label}
    Q_PROPERTY(QVariantList airports READ airports NOTIFY changed)  // {icao, lat, lon}
    Q_PROPERTY(bool available READ available NOTIFY changed)        // a rotation has a ship
    Q_PROPERTY(QString clock READ clock NOTIFY changed)             // "Fri 4 Dec · 2:12 PM"
    Q_PROPERTY(QString nowTitle READ nowTitle NOTIFY changed)       // "6 ships"
    Q_PROPERTY(QString laterTitle READ laterTitle NOTIFY changed)   // "11 legs"
    Q_PROPERTY(QString earlierTitle READ earlierTitle NOTIFY changed)  // "10 legs flown · 9 on time"

public:
    using Read = std::function<blocktime::FlightBoard(std::chrono::sys_seconds)>;
    explicit FlightBoardModel(Read read, const std::chrono::time_zone* zone = blocktime::displayZone(),
                              QObject* parent = nullptr);

    BoardListModel* now() { return &now_; }
    BoardListModel* later() { return &later_; }
    BoardListModel* earlier() { return &earlier_; }
    QVariantList planes() const { return planes_; }
    QVariantList airports() const { return airports_; }
    bool available() const { return available_; }
    QString clock() const { return clock_; }
    QString nowTitle() const { return nowTitle_; }
    QString laterTitle() const { return laterTitle_; }
    QString earlierTitle() const { return earlierTitle_; }

    void setRecording(bool open) { recording_ = open; }  // while true, refresh() does nothing (D-144)
    void refresh(std::chrono::sys_seconds now);

signals:
    void changed();

private:
    Read read_;
    const std::chrono::time_zone* zone_;
    BoardListModel now_, later_, earlier_;
    QVariantList planes_, airports_;
    bool available_ = false, recording_ = false;
    QString clock_, nowTitle_ = "0 ships", laterTitle_ = "0 legs", earlierTitle_ = "0 legs flown · 0 on time";
};
