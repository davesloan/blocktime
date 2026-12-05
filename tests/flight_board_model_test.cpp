// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// FlightBoardModel (D-340 calls 11 and 12, D-144): keyed boards, so a changed row updates in place and only its cells
// flip; new keys reset the board; nothing refreshes while Dave records. Boards are made by hand.

#include <QAbstractItemModel>
#include <QStringList>

#include <gtest/gtest.h>

#include "dates.h"
#include "flight_board_model.h"

using namespace blocktime;

namespace {

FlightBoardRow row(const std::string& key, std::int64_t ship, const std::string& status) {
    FlightBoardRow r;
    r.key = key;
    r.airplaneId = ship;
    r.journeyId = 7;
    r.cells = {std::to_string(ship), "CCR 1300", "KSLC", "KPHX", "B7", "6:00 AM", "7:45 AM", status, "7:44 AM"};
    r.rotation = "West Coast Hops";
    r.layout = "737-800 Premium";
    return r;
}

FlightBoard twoShips(const std::string& secondStatus = "CRUISE FL350") {
    FlightBoard b;
    b.now = {row("ship:3", 3, "PUSHBACK"), row("ship:4", 4, secondStatus)};
    b.later = {row("leg:10", 3, "ON TIME"), row("leg:11", 4, "ON TIME")};
    b.earlier = {row("leg:9", 3, "ARRIVED")};
    b.earlierOnTime = 1;
    return b;
}

std::chrono::sys_seconds at(const char* t) { return parseInstant(t).value(); }

struct Signals {
    int resets = 0, changed = 0, firstChangedRow = -1;
    explicit Signals(QAbstractItemModel* m) {
        QObject::connect(m, &QAbstractItemModel::modelReset, [this] { ++resets; });
        QObject::connect(m, &QAbstractItemModel::dataChanged, [this](const QModelIndex& a, const QModelIndex&) {
            ++changed;
            firstChangedRow = a.row();
        });
    }
};

QAbstractItemModel* list(QObject* o) { return qobject_cast<QAbstractItemModel*>(o); }

QString status(QAbstractItemModel* m, int r) {
    const int role = m->roleNames().key("cells");
    return m->data(m->index(r, 0), role).toStringList().value(7);
}

TEST(FlightBoardModel, UnavailableWhenNoShips) {
    FlightBoardModel m([](std::chrono::sys_seconds) { return FlightBoard{}; });
    m.refresh(at("2026-12-04T20:00:00Z"));
    EXPECT_FALSE(m.available());
    EXPECT_EQ(list(m.now())->rowCount(), 0);
    EXPECT_EQ(list(m.later())->rowCount(), 0);
    EXPECT_EQ(list(m.earlier())->rowCount(), 0);
    EXPECT_EQ(m.nowTitle(), "0 ships");
    EXPECT_EQ(m.laterTitle(), "0 legs");
    EXPECT_EQ(m.earlierTitle(), "0 legs flown · 0 on time");
}

TEST(FlightBoardModel, Titles) {
    FlightBoardModel m([](std::chrono::sys_seconds) { return twoShips(); });
    m.refresh(at("2026-12-04T20:00:00Z"));
    EXPECT_TRUE(m.available());
    EXPECT_EQ(m.nowTitle(), "2 ships");
    EXPECT_EQ(m.laterTitle(), "2 legs");
    EXPECT_EQ(m.earlierTitle(), "1 leg flown · 1 on time");
}

TEST(FlightBoardModel, ChangedRowUpdatesInPlace) {
    FlightBoard next = twoShips();
    FlightBoardModel m([&](std::chrono::sys_seconds) { return next; });
    m.refresh(at("2026-12-04T20:00:00Z"));
    Signals s(list(m.now()));
    next = twoShips("DESCENT");
    m.refresh(at("2026-12-04T20:01:00Z"));
    EXPECT_EQ(s.resets, 0);
    EXPECT_EQ(s.changed, 1);
    EXPECT_EQ(s.firstChangedRow, 1);
    EXPECT_EQ(status(list(m.now()), 1), "DESCENT");
}

TEST(FlightBoardModel, NewKeysReset) {
    FlightBoard next = twoShips();
    FlightBoardModel m([&](std::chrono::sys_seconds) { return next; });
    m.refresh(at("2026-12-04T20:00:00Z"));
    Signals s(list(m.later()));
    next.later.pop_back();
    m.refresh(at("2026-12-04T20:01:00Z"));
    EXPECT_EQ(s.resets, 1);
    EXPECT_EQ(list(m.later())->rowCount(), 1);
}

TEST(FlightBoardModel, FrozenWhileRecording) {
    FlightBoard next = twoShips();
    int reads = 0;
    FlightBoardModel m([&](std::chrono::sys_seconds) {
        ++reads;
        return next;
    });
    m.refresh(at("2026-12-04T20:00:00Z"));
    m.setRecording(true);
    next = twoShips("DESCENT");
    m.refresh(at("2026-12-04T20:01:00Z"));
    EXPECT_EQ(reads, 1);
    EXPECT_EQ(status(list(m.now()), 1), "CRUISE FL350");
    m.setRecording(false);
    m.refresh(at("2026-12-04T20:02:00Z"));
    EXPECT_EQ(status(list(m.now()), 1), "DESCENT");
}

TEST(FlightBoardModel, TonesAsText) {
    FlightBoard b = twoShips();
    b.now[0].timeTone = BoardTone::OnTime;
    b.now[0].statusTone = BoardTone::Late;
    b.now[1].timeTone = BoardTone::Dim;
    FlightBoardModel m([&](std::chrono::sys_seconds) { return b; });
    m.refresh(at("2026-12-04T20:00:00Z"));
    QAbstractItemModel* now = list(m.now());
    const int time = now->roleNames().key("timeTone"), st = now->roleNames().key("statusTone");
    EXPECT_EQ(now->data(now->index(0, 0), time).toString(), "good");
    EXPECT_EQ(now->data(now->index(0, 0), st).toString(), "late");
    EXPECT_EQ(now->data(now->index(1, 0), time).toString(), "dim");
    EXPECT_EQ(now->data(now->index(1, 0), st).toString(), "");
}

TEST(FlightBoardModel, ClockInTheDisplayZone) {
    FlightBoardModel m([](std::chrono::sys_seconds) { return FlightBoard{}; }, std::chrono::locate_zone("America/Denver"));
    m.refresh(at("2026-12-04T21:12:00Z"));
    EXPECT_EQ(m.clock(), "Fri 4 Dec · 2:12 PM");
}

}  // namespace
