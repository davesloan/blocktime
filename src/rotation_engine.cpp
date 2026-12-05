// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_engine.h"

#include <algorithm>
#include <format>
#include <vector>

#include <sqlite3.h>

#include "airline_queries.h"
#include "dates.h"
#include "journey_store.h"
#include "pricing.h"
#include "rotation_dispatch.h"
#include "rotation_roll.h"
#include "rotation_timeline.h"
#include "taxi_history.h"

namespace blocktime {

using namespace std::chrono;

namespace {

constexpr int kMostEvents = 200'000;  // a guard against a bug looping forever; years of catch-up stay far below it

// A day with legs is followed by the next morning: the first dispatch time at least this long after it began, so a
// day that ends a few time zones west doesn't get a second "morning" the same night (D-338).
constexpr auto kNextMorningAfter = hours(6);

struct LegRow {
    std::int64_t scheduledLegId = 0, shipDayId = 0, journeyLegId = 0;
    int daySeq = 0;
    Instant out, in;
    bool departed = false, settled = false;
    Instant blockOut, blockIn;  // departed legs only
};

struct Ship {
    std::int64_t airplaneId = 0, journeyId = 0;
    bool paused = false, removing = false;
    Instant activeSince;
    std::string icao, zone;
    int fuelOnBoardLb = 0;
    Cents leaseCentsPerHour = 0;
    std::optional<Instant> latestDayAt;  // the latest ship_day's dispatch
    bool latestDayHasLegs = false;
    bool dayAfterActive = false;          // a ship_day since active_since
    std::vector<LegRow> legs;             // every scheduled leg of the ship, by scheduled departure
    const LegRow* lastDeparted = nullptr;  // by block out
};

enum class Kind { None, Settle, Free, DropPaused, DropCurfew, Depart, Dispatch };

struct Event {
    Kind kind = Kind::None;
    Instant at;
    const LegRow* leg = nullptr;
    Instant blockOut;  // Depart, DropCurfew: when it pushes back
    Instant ready;     // Depart: when it was ready
};

std::optional<Instant> instant(db::Statement& q, int col) {
    if (q.isNull(col)) return std::nullopt;
    return parseInstant(q.text(col));
}

std::vector<Ship> loadShips(db::Database& db) {
    std::vector<Ship> ships;
    db::Statement q(db, "SELECT r.airplane_id, r.journey_id, r.paused, r.removing, r.active_since, p.icao_code,"
                        " p.time_zone, a.fuel_on_board_lb, a.hourly_lease_cents"
                        " FROM rotation_ship r JOIN airplane a USING (airplane_id)"
                        " JOIN airport p ON p.airport_id = a.location_airport_id ORDER BY r.airplane_id");
    while (q.next()) {
        Ship s;
        s.airplaneId = q.integer(0);
        s.journeyId = q.integer(1);
        s.paused = q.integer(2) != 0;
        s.removing = q.integer(3) != 0;
        s.activeSince = instant(q, 4).value_or(Instant{});
        s.icao = q.text(5);
        s.zone = q.text(6);
        s.fuelOnBoardLb = static_cast<int>(q.integer(7));
        s.leaseCentsPerHour = q.integer(8);
        ships.push_back(std::move(s));
    }
    for (Ship& s : ships) {
        db::Statement d(db, "SELECT d.dispatched_at, EXISTS (SELECT 1 FROM scheduled_leg x WHERE x.ship_day_id ="
                            " d.ship_day_id) FROM ship_day d WHERE d.airplane_id = ? ORDER BY d.dispatched_at DESC"
                            " LIMIT 1");
        d.bind(1, s.airplaneId);
        if (d.next()) {
            s.latestDayAt = instant(d, 0);
            s.latestDayHasLegs = d.integer(1) != 0;
            s.dayAfterActive = s.latestDayAt && *s.latestDayAt >= s.activeSince;
        }
        db::Statement l(db, "SELECT s.scheduled_leg_id, s.ship_day_id, s.journey_leg_id, s.day_seq, s.scheduled_out_at,"
                            " s.scheduled_in_at, b.block_out_at, b.block_in_at,"
                            " EXISTS (SELECT 1 FROM background_leg_settlement t WHERE t.scheduled_leg_id ="
                            " s.scheduled_leg_id)"
                            " FROM scheduled_leg s JOIN ship_day d USING (ship_day_id)"
                            " LEFT JOIN background_leg b USING (scheduled_leg_id)"
                            " WHERE d.airplane_id = ? ORDER BY s.scheduled_out_at, s.scheduled_leg_id");
        l.bind(1, s.airplaneId);
        while (l.next()) {
            LegRow r;
            r.scheduledLegId = l.integer(0);
            r.shipDayId = l.integer(1);
            r.journeyLegId = l.integer(2);
            r.daySeq = static_cast<int>(l.integer(3));
            r.out = instant(l, 4).value_or(Instant{});
            r.in = instant(l, 5).value_or(Instant{});
            r.departed = !l.isNull(6);
            if (r.departed) {
                r.blockOut = instant(l, 6).value_or(Instant{});
                r.blockIn = instant(l, 7).value_or(Instant{});
            }
            r.settled = l.integer(8) != 0;
            s.legs.push_back(r);
        }
        for (const LegRow& r : s.legs) {
            if (r.departed && (!s.lastDeparted || r.blockOut > s.lastDeparted->blockOut)) s.lastDeparted = &r;
        }
    }
    return ships;
}

std::optional<std::size_t> legIndex(const RotationFacts& f, std::int64_t journeyLegId) {
    for (std::size_t i = 0; i < f.legs.size(); ++i) {
        if (f.legs[i].journeyLegId == journeyLegId) return i;
    }
    return std::nullopt;
}

std::optional<Instant> lastIn(const Ship& s) {
    if (!s.lastDeparted) return std::nullopt;
    return s.lastDeparted->blockIn;
}

// When the ship's next leg can push back: the last arrival plus the varied turn, or (idle since it was assigned or
// resumed) that moment plus the varied preparation.
Instant readyAt(const Ship& s, const RotationLeg& next, const LegRow& leg, const RotationConfig& config) {
    const Roll roll = seededRoll("ground", s.airplaneId, leg.journeyLegId, leg.out);
    const auto in = lastIn(s);
    if (in && *in >= s.activeSince) return *in + seconds(rollGroundS(next, config, true, roll));
    return s.activeSince + seconds(rollGroundS(next, config, false, roll));
}

bool continuesChain(const RotationLeg& leg, const LegRow& row) { return leg.connecting && row.daySeq > 1; }

Event nextEvent(const Ship& s, const RotationFacts* f, const RotationConfig& config) {
    Event e;
    if (!f) return e;
    for (const LegRow& r : s.legs) {
        if (r.departed && !r.settled) return {Kind::Settle, r.blockIn, &r, {}, {}};
    }
    const LegRow* undeparted = nullptr;
    for (const LegRow& r : s.legs) {
        if (!r.departed) {
            undeparted = &r;
            break;
        }
    }
    const Instant idleSince = lastIn(s).value_or(s.activeSince);
    if (s.removing) return {Kind::Free, idleSince, undeparted, {}, {}};
    if (s.paused) {
        if (undeparted) return {Kind::DropPaused, idleSince, undeparted, {}, {}};
        return e;
    }
    if (undeparted) {
        const auto i = legIndex(*f, undeparted->journeyLegId);
        if (!i) return e;
        const RotationLeg& leg = f->legs[*i];
        const Instant ready = readyAt(s, leg, *undeparted, config);
        const Instant out = std::max(undeparted->out, ready);
        const bool curfew = f->role != "freighter" && !continuesChain(leg, *undeparted) &&
                            inCurfew(config, leg.originZone, out);
        return {curfew ? Kind::DropCurfew : Kind::Depart, out, undeparted, out, ready};
    }
    // The next day: at once after an assign or resume; else the next morning there, or the block in if later.
    Instant at;
    if (!s.dayAfterActive) {
        at = std::max(s.activeSince, idleSince);
    } else {
        const Instant from = *s.latestDayAt + (s.latestDayHasLegs ? kNextMorningAfter : hours(0));
        const auto morning = nextLocalTime(s.zone, from, config.dispatchHour, config.dispatchMinute);
        if (!morning) return e;
        at = std::max(*morning, idleSince);
    }
    return {Kind::Dispatch, at, nullptr, {}, {}};
}

bool fail(std::string* error, std::string message) {
    if (error) *error = std::move(message);
    return false;
}

bool exec(db::Statement& s, std::string* error) {
    if (s.run()) return true;
    return fail(error, s.error());
}

// Deletes the ship's undeparted legs, `fromDay` only when set. The count deleted.
int dropUndeparted(db::Database& db, std::int64_t airplaneId, std::optional<std::int64_t> fromDay, int fromSeq,
                   std::string* error) {
    db::Statement d(db, "DELETE FROM scheduled_leg WHERE ship_day_id IN (SELECT ship_day_id FROM ship_day WHERE"
                        " airplane_id = ?1) AND (?2 IS NULL OR (ship_day_id = ?2 AND day_seq >= ?3))"
                        " AND NOT EXISTS (SELECT 1 FROM background_leg b WHERE b.scheduled_leg_id ="
                        " scheduled_leg.scheduled_leg_id)");
    d.bind(1, airplaneId);
    if (fromDay) {
        d.bind(2, *fromDay);
    } else {
        d.bindNull(2);
    }
    d.bind(3, static_cast<std::int64_t>(fromSeq));
    if (!d.run()) {
        fail(error, d.error());
        return -1;
    }
    return sqlite3_changes(db.handle());
}

}  // namespace

RotationEngine::RotationEngine(db::Database& db, const Catalog& catalog) : db_(db), catalog_(catalog) {}

const RotationFacts* RotationEngine::facts(std::int64_t journeyId) {
    auto it = facts_.find(journeyId);
    if (it == facts_.end()) it = facts_.emplace(journeyId, rotationFacts(db_, catalog_, journeyId)).first;
    return it->second ? &*it->second : nullptr;
}

std::optional<EngineStep> RotationEngine::advanceTo(sys_seconds now, const Rates& rates, const RotationConfig& config,
                                                    std::string* error) {
    EngineStep step;
    for (int n = 0; n < kMostEvents; ++n) {
        const std::vector<Ship> ships = loadShips(db_);
        const Ship* who = nullptr;
        Event next;
        for (const Ship& s : ships) {
            const Event e = nextEvent(s, facts(s.journeyId), config);
            if (e.kind == Kind::None || e.at > now) continue;
            if (!who || e.at < next.at) {
                who = &s;
                next = e;
            }
        }
        if (!who) return step;
        const Ship& s = *who;
        const RotationFacts& f = *facts(s.journeyId);

        db::Transaction tx(db_);
        if (!tx.active()) return fail(error, "Couldn't begin a transaction: " + tx.error()), std::nullopt;
        std::string why;
        bool ok = true;
        switch (next.kind) {
            case Kind::Settle: {
                const LegRow& r = *next.leg;
                const RotationLeg& leg = f.legs[*legIndex(f, r.journeyLegId)];
                db::Statement b(db_, "SELECT fuel_on_record_lb, fuel_out_lb, fuel_in_lb FROM background_leg"
                                     " WHERE scheduled_leg_id = ?");
                b.bind(1, r.scheduledLegId);
                if (!b.next()) {
                    ok = fail(&why, "the departed leg isn't in the database");
                    break;
                }
                const int onRecord = static_cast<int>(b.integer(0)), fuelOut = static_cast<int>(b.integer(1));
                const int fuelIn = static_cast<int>(b.integer(2));
                PriceInput in;
                in.kind = journeyKind(f.role);
                in.family = f.family;
                in.role = f.role;
                for (const Cabin& c : f.layout.cabins) in.seatsInstalled += c.seats;
                db::Statement c(db_, "SELECT cabin_class, passengers FROM scheduled_leg_cabin WHERE scheduled_leg_id ="
                                     " ? ORDER BY cabin_class");
                c.bind(1, r.scheduledLegId);
                while (c.next()) in.cabins.push_back({c.text(0), static_cast<int>(c.integer(1))});
                db::Statement g(db_, "SELECT cargo_lb FROM scheduled_leg WHERE scheduled_leg_id = ?");
                g.bind(1, r.scheduledLegId);
                if (g.next()) in.cargoLb = static_cast<int>(g.integer(0));
                in.distanceNm = leg.distanceNm;
                in.cruiseSpeedKt = f.layout.cruiseSpeedKt;
                in.planBlockS = leg.measured.blockS;
                const double blockHours = static_cast<double>((r.blockIn - r.blockOut).count()) / 3600.0;
                in.actualBlockHours = blockHours;
                in.mlwLb = f.layout.limits.mlwLb;
                in.fuelOnRecordLb = onRecord;
                in.fuelAddedLb = std::max(0, fuelOut - onRecord);
                in.fuelPriceCentsPer100Lb = rates.fuelPer100Lb;
                in.leaseCentsPerHour = s.leaseCentsPerHour;
                Preview money = pricePreview(in, rates);
                const std::string postedAt = formatInstant(r.blockIn);
                const double hours = hoursFlownBefore(db_, postedAt).value_or(0);
                const MoneyLine admin = adminFeeLine(config, f.family, blockHours, leg.distanceNm, hours);
                money.costs.push_back(admin);
                db::Statement settle(db_, "INSERT INTO background_leg_settlement VALUES (?, ?)");
                settle.bind(1, r.scheduledLegId);
                settle.bind(2, postedAt);
                if (!(ok = exec(settle, &why))) break;
                for (const auto* lines : {&money.income, &money.costs}) {
                    for (const MoneyLine& line : *lines) {
                        if (line.cents == 0 || !ok) continue;
                        db::Statement l(db_, "INSERT INTO ledger_line (category, posted_at, amount_cents) VALUES"
                                             " (?, ?, ?)");
                        l.bind(1, line.category);
                        l.bind(2, postedAt);
                        l.bind(3, line.cents);
                        if (!(ok = exec(l, &why))) break;
                        db::Statement link(db_, "INSERT INTO background_leg_money_line VALUES (?, ?)");
                        link.bind(1, db_.lastInsertRowId());
                        link.bind(2, r.scheduledLegId);
                        ok = exec(link, &why);
                    }
                }
                if (!ok) break;
                if (failBeforeAirplaneMove && failBeforeAirplaneMove()) {
                    ok = fail(&why, "the test hook failed the move");
                    break;
                }
                db::Statement move(db_, "UPDATE airplane SET fuel_on_board_lb = ?, location_airport_id = (SELECT"
                                        " airport_id FROM airport WHERE icao_code = ?) WHERE airplane_id = ?");
                move.bind(1, static_cast<std::int64_t>(fuelIn));
                move.bind(2, leg.destinationIcao);
                move.bind(3, s.airplaneId);
                if ((ok = exec(move, &why))) ++step.legsSettled;
                break;
            }
            case Kind::Free:
            case Kind::DropPaused: {
                const int dropped = dropUndeparted(db_, s.airplaneId, std::nullopt, 0, &why);
                if (dropped < 0) {
                    ok = false;
                    break;
                }
                step.legsDropped += dropped;
                if (next.kind == Kind::Free) {
                    db::Statement d(db_, "DELETE FROM rotation_ship WHERE airplane_id = ?");
                    d.bind(1, s.airplaneId);
                    if ((ok = exec(d, &why))) ++step.shipsFreed;
                }
                break;
            }
            case Kind::DropCurfew: {
                const int dropped = dropUndeparted(db_, s.airplaneId, next.leg->shipDayId, next.leg->daySeq, &why);
                if (dropped < 0) {
                    ok = false;
                    break;
                }
                step.legsDropped += dropped;
                break;
            }
            case Kind::Depart: {
                const LegRow& r = *next.leg;
                const RotationLeg& leg = f.legs[*legIndex(f, r.journeyLegId)];
                const TaxiHistory taxi = taxiHistory(db_, leg.originIcao, leg.destinationIcao, formatInstant(r.out));
                const TaxiBase base{taxi.outS.value_or(leg.outToTakeoffS), taxi.inS.value_or(leg.landingToInS)};
                const LegTimeline t = rollTimeline(leg, config, r.out, next.ready, base, s.fuelOnBoardLb,
                                                   seededRoll("fly", s.airplaneId, r.journeyLegId, r.out));
                db::Statement b(db_, "INSERT INTO background_leg VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
                b.bind(1, r.scheduledLegId);
                b.bind(2, formatInstant(t.blockOut));
                b.bind(3, formatInstant(t.takeoff));
                b.bind(4, formatInstant(t.landing));
                b.bind(5, formatInstant(t.blockIn));
                b.bind(6, static_cast<std::int64_t>(t.fuelOnRecordLb));
                b.bind(7, static_cast<std::int64_t>(t.fuelOutLb));
                b.bind(8, static_cast<std::int64_t>(t.fuelInLb));
                if (!(ok = exec(b, &why))) break;
                for (std::size_t k = 0; k < t.phases.size() && ok; ++k) {
                    db::Statement p(db_, "INSERT INTO background_leg_phase VALUES (?, ?, ?, ?)");
                    p.bind(1, r.scheduledLegId);
                    p.bind(2, static_cast<std::int64_t>(k));
                    p.bind(3, t.phases[k].first);
                    p.bind(4, formatInstant(t.phases[k].second));
                    ok = exec(p, &why);
                }
                if (ok) ++step.legsDeparted;
                break;
            }
            case Kind::Dispatch: {
                const auto in = lastIn(s);
                const bool fresh = !s.dayAfterActive;  // assigned or resumed: planned at once
                std::optional<std::size_t> first;
                if (s.lastDeparted && in && *in >= s.activeSince) {
                    const auto i = legIndex(f, s.lastDeparted->journeyLegId);
                    if (i && f.legs[*i].destinationIcao == s.icao) first = (*i + 1) % f.legs.size();
                }
                if (!first) {
                    for (std::size_t i = 0; i < f.legs.size(); ++i) {
                        if (!f.legs[i].connecting && f.legs[i].originIcao == s.icao) {
                            first = i;
                            break;
                        }
                    }
                }
                std::vector<ScheduledLegPlan> day;
                if (first) {
                    const RotationLeg& leg = f.legs[*first];
                    DayRequest req;
                    req.airplaneId = s.airplaneId;
                    req.dispatchAt = next.at;
                    req.firstLeg = *first;
                    const bool justLanded = in && *in >= s.activeSince;
                    if (fresh && !justLanded) {
                        req.readyAt = next.at + seconds(leg.prepBeforeS);
                    } else if (justLanded) {
                        req.readyAt = std::max(next.at, *in + seconds(leg.groundBeforeS));
                    } else {
                        req.readyAt = next.at;
                    }
                    for (const Ship& o : ships) {  // the rotation's other ships' latest days (spacing, D-338)
                        if (o.airplaneId == s.airplaneId || o.journeyId != s.journeyId) continue;
                        std::vector<ScheduledLegPlan> theirs;
                        std::int64_t latest = 0;
                        for (const LegRow& r : o.legs) latest = std::max(latest, r.shipDayId);
                        for (const LegRow& r : o.legs) {
                            const auto i = legIndex(f, r.journeyLegId);
                            if (r.shipDayId == latest && i) theirs.push_back({*i, r.out, r.in, {}});
                        }
                        const auto intervals = groundIntervals(f, config, theirs);
                        req.others.insert(req.others.end(), intervals.begin(), intervals.end());
                    }
                    day = planDay(f, config, req);
                }
                db::Statement d(db_, "INSERT INTO ship_day (airplane_id, journey_id, dispatched_at) VALUES (?, ?, ?)");
                d.bind(1, s.airplaneId);
                d.bind(2, s.journeyId);
                d.bind(3, formatInstant(next.at));
                if (!(ok = exec(d, &why))) break;
                const std::int64_t dayId = db_.lastInsertRowId();
                for (std::size_t k = 0; k < day.size() && ok; ++k) {
                    const ScheduledLegPlan& p = day[k];
                    db::Statement l(db_, "INSERT INTO scheduled_leg (ship_day_id, journey_leg_id, day_seq,"
                                         " scheduled_out_at, scheduled_in_at, cargo_lb) VALUES (?, ?, ?, ?, ?, ?)");
                    l.bind(1, dayId);
                    l.bind(2, f.legs[p.leg].journeyLegId);
                    l.bind(3, static_cast<std::int64_t>(k + 1));
                    l.bind(4, formatInstant(p.out));
                    l.bind(5, formatInstant(p.in));
                    l.bind(6, static_cast<std::int64_t>(p.load.cargoLb));
                    if (!(ok = exec(l, &why))) break;
                    const std::int64_t legId = db_.lastInsertRowId();
                    for (const CabinLoad& cabin : p.load.cabins) {
                        db::Statement c(db_, "INSERT INTO scheduled_leg_cabin VALUES (?, ?, ?)");
                        c.bind(1, legId);
                        c.bind(2, cabin.cabinClass);
                        c.bind(3, static_cast<std::int64_t>(cabin.passengers));
                        if (!(ok = exec(c, &why))) break;
                    }
                }
                if (ok) ++step.daysMade;
                break;
            }
            case Kind::None:
                break;
        }
        if (!ok) {
            return fail(error, std::format("Ship {}'s rotation couldn't move on: {}", s.airplaneId, why)),
                   std::nullopt;
        }
        if (!tx.commit(&why)) return fail(error, "Couldn't save the rotation: " + why), std::nullopt;
    }
    return fail(error, "The rotation engine stopped after too many events."), std::nullopt;
}

}  // namespace blocktime
