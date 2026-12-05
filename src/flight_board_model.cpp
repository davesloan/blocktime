// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_board_model.h"

#include <array>
#include <format>

#include <QStringList>
#include <QVariantMap>

#include "dates.h"

using namespace blocktime;

namespace {

QString toneText(BoardTone t) {
    switch (t) {
        case BoardTone::OnTime: return QStringLiteral("good");
        case BoardTone::Late: return QStringLiteral("late");
        case BoardTone::Dim: return QStringLiteral("dim");
        case BoardTone::Plain: break;
    }
    return {};
}

QString count(std::size_t n, const char* one, const char* many) {
    return QString::fromStdString(std::format("{} {}", n, n == 1 ? one : many));
}

// "Fri 4 Dec · 2:12 PM" (D-340 call 14).
QString boardClock(std::chrono::sys_seconds now, const std::chrono::time_zone* zone) {
    using namespace std::chrono;
    static constexpr std::array kDays{"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const auto local = zoned_time{zone, now}.get_local_time();
    const auto day = floor<days>(local);
    const weekday wd{day};
    return QString::fromStdString(std::format("{} {} · {}", kDays[wd.c_encoding()],
                                              localDayMonth(formatInstant(now), zone),
                                              localClock(formatInstant(now), zone)));
}

}  // namespace

int BoardListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant BoardListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= rowCount()) return {};
    const FlightBoardRow& r = rows_[static_cast<std::size_t>(index.row())];
    switch (role) {
        case KeyRole: return QString::fromStdString(r.key);
        case AirplaneIdRole: return static_cast<int>(r.airplaneId);
        case JourneyIdRole: return static_cast<int>(r.journeyId);
        case CellsRole: {
            QStringList cells;
            for (const std::string& c : r.cells) cells.append(QString::fromStdString(c));
            return cells;
        }
        case StatusToneRole: return toneText(r.statusTone);
        case TimeToneRole: return toneText(r.timeTone);
        case RotationNameRole: return QString::fromStdString(r.rotation);
        case LayoutRole: return QString::fromStdString(r.layout);
        default: return {};
    }
}

QHash<int, QByteArray> BoardListModel::roleNames() const {
    return {{KeyRole, "key"},
            {AirplaneIdRole, "airplaneId"},
            {JourneyIdRole, "journeyId"},
            {CellsRole, "cells"},
            {StatusToneRole, "statusTone"},
            {TimeToneRole, "timeTone"},
            {RotationNameRole, "rotationName"},
            {LayoutRole, "layout"}};
}

void BoardListModel::setRows(std::vector<FlightBoardRow> rows) {
    bool sameKeys = rows.size() == rows_.size();
    for (std::size_t i = 0; sameKeys && i < rows.size(); ++i) sameKeys = rows[i].key == rows_[i].key;
    if (!sameKeys) {
        beginResetModel();
        rows_ = std::move(rows);
        endResetModel();
        emit countChanged();
        return;
    }
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] == rows_[i]) continue;
        rows_[i] = std::move(rows[i]);
        const QModelIndex at = index(static_cast<int>(i));
        emit dataChanged(at, at);
    }
}

FlightBoardModel::FlightBoardModel(Read read, const std::chrono::time_zone* zone, QObject* parent)
    : QObject(parent), read_(std::move(read)), zone_(zone) {}

void FlightBoardModel::refresh(std::chrono::sys_seconds now) {
    if (recording_) return;
    FlightBoard b = read_(now);
    available_ = !b.now.empty();
    nowTitle_ = count(b.now.size(), "ship", "ships");
    laterTitle_ = count(b.later.size(), "leg", "legs");
    earlierTitle_ = count(b.earlier.size(), "leg flown", "legs flown") +
                    QString::fromStdString(std::format(" · {} on time", b.earlierOnTime));
    clock_ = boardClock(now, zone_);
    planes_.clear();
    for (const BoardPlane& p : b.planes) {
        planes_.append(QVariantMap{{"airplaneId", static_cast<int>(p.airplaneId)},
                                   {"journeyId", static_cast<int>(p.journeyId)},
                                   {"lat", p.lat},
                                   {"lon", p.lon},
                                   {"heading", p.headingDeg},
                                   {"airborne", p.airborne},
                                   {"label", QString::fromStdString(p.label)}});
    }
    airports_.clear();
    for (const BoardAirport& a : b.airports) {
        airports_.append(QVariantMap{{"icao", QString::fromStdString(a.icao)}, {"lat", a.lat}, {"lon", a.lon}});
    }
    now_.setRows(std::move(b.now));
    later_.setRows(std::move(b.later));
    earlier_.setRows(std::move(b.earlier));
    emit changed();
}
