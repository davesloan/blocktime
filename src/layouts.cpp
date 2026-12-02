// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "layouts.h"

namespace blocktime {

namespace {

bool run(db::Statement& q, std::string& error) {
    if (q.run()) return true;
    error = q.error();
    return false;
}

}  // namespace

bool syncCatalogLayouts(db::Database& db, const Catalog& catalog, std::string* error) {
    db::Transaction tx(db);
    if (!tx.active()) {
        if (error) *error = "couldn't start a transaction: " + tx.error();
        return false;
    }
    std::string message;
    const auto fail = [&](const std::string& layout) {
        if (error) *error = layout + ": " + message;
        return false;
    };
    for (const CatalogAirframe& a : catalog.airframes) {
        db::Statement upsert(db, "INSERT INTO layout (aircraft_type_id, name)"
                                 " SELECT aircraft_type_id, ? FROM aircraft_type WHERE code = ?"
                                 " ON CONFLICT (name) DO UPDATE SET aircraft_type_id = excluded.aircraft_type_id"
                                 " RETURNING layout_id");
        upsert.bind(1, a.name);
        upsert.bind(2, a.typeCode);
        if (!upsert.next()) {
            message = upsert.error().empty() ? "its type " + a.typeCode + " isn't in the database" : upsert.error();
            return fail(a.name);
        }
        const std::int64_t id = upsert.integer(0);
        upsert.reset();
        for (const char* table : {"layout_cabin", "layout_hold"}) {
            db::Statement clear(db, std::string("DELETE FROM ") + table + " WHERE layout_id = ?");
            clear.bind(1, id);
            if (!run(clear, message)) return fail(a.name);
        }
        for (const Cabin& c : a.cabins) {
            db::Statement cabin(db, "INSERT INTO layout_cabin (layout_id, cabin_class, seats) VALUES (?, ?, ?)");
            cabin.bind(1, id);
            cabin.bind(2, c.cabinClass);
            cabin.bind(3, static_cast<std::int64_t>(c.seats));
            if (!run(cabin, message)) return fail(a.name);
        }
        for (const Hold& h : a.holds) {
            db::Statement hold(db, "INSERT INTO layout_hold (layout_id, hold, share_lb, ratio) VALUES (?, ?, ?, ?)");
            hold.bind(1, id);
            hold.bind(2, h.hold);
            hold.bind(3, static_cast<std::int64_t>(h.maxLb));
            hold.bind(4, static_cast<std::int64_t>(h.ratio));
            if (!run(hold, message)) return fail(a.name);
        }
    }
    return tx.commit(error);
}

std::optional<std::int64_t> layoutId(db::Database& db, std::string_view name) {
    db::Statement q(db, "SELECT layout_id FROM layout WHERE name = ?");
    q.bind(1, name);
    if (!q.next()) return std::nullopt;
    return q.integer(0);
}

std::optional<std::int64_t> airplaneLayoutId(db::Database& db, std::int64_t airplaneId) {
    db::Statement q(db, "SELECT layout_id FROM airplane WHERE airplane_id = ?");
    q.bind(1, airplaneId);
    if (!q.next()) return std::nullopt;
    return q.integer(0);
}

bool layoutHasProfile(db::Database& db, std::int64_t layoutId) {
    db::Statement q(db, "SELECT 1 FROM simbrief_profile WHERE layout_id = ?");
    q.bind(1, layoutId);
    return q.next();
}

std::optional<SimbriefProfile> layoutProfile(db::Database& db, std::int64_t layoutId) {
    db::Statement q(db, "SELECT simbrief_airframe_id, read_at, base_type, max_passengers, empty_weight_lb, mzfw_lb,"
                        " mtow_lb, max_fuel_lb, max_cargo_lb, min_runway_ft, mlw_lb, passenger_weight_lb, bag_weight_lb"
                        " FROM simbrief_profile WHERE layout_id = ?");
    q.bind(1, layoutId);
    if (!q.next()) return std::nullopt;
    SimbriefProfile p;
    p.internalId = q.text(0);
    p.readAt = q.text(1);
    SimbriefReading& r = p.values;
    r.internalId = p.internalId;
    r.baseType = q.text(2);
    r.weightUnits = "LBS";
    const auto number = [&](int column) { return static_cast<int>(q.integer(column)); };
    r.maxPassengers = number(3);
    r.emptyWeightLb = number(4);
    r.mzfwLb = number(5);
    r.mtowLb = number(6);
    r.maxFuelLb = number(7);
    r.maxCargoLb = number(8);
    r.minRunwayFt = number(9);
    r.mlwLb = number(10);
    r.passengerWeightLb = number(11);
    r.bagWeightLb = number(12);
    p.limits = {*r.minRunwayFt, *r.mlwLb, *r.passengerWeightLb, *r.bagWeightLb, *r.mzfwLb - *r.emptyWeightLb};
    return p;
}

bool writeProfile(db::Database& db, std::int64_t layoutId, const std::string& internalId, const SimbriefReading& r,
                  std::string_view readAt, std::string& error) {
    db::Statement q(db,
                    "INSERT OR REPLACE INTO simbrief_profile (layout_id, simbrief_airframe_id, read_at, base_type,"
                    " max_passengers, empty_weight_lb, mzfw_lb, mtow_lb, max_fuel_lb, max_cargo_lb, min_runway_ft,"
                    " mlw_lb, passenger_weight_lb, bag_weight_lb) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.bind(1, layoutId);
    q.bind(2, internalId);
    q.bind(3, readAt);
    q.bind(4, r.baseType);
    int column = 5;
    for (const auto& value : {r.maxPassengers, r.emptyWeightLb, r.mzfwLb, r.mtowLb, r.maxFuelLb, r.maxCargoLb,
                              r.minRunwayFt, r.mlwLb, r.passengerWeightLb, r.bagWeightLb}) {
        q.bind(column++, static_cast<std::int64_t>(value.value_or(0)));
    }
    return run(q, error);
}

std::optional<std::string> profileOwner(db::Database& db, std::string_view internalId) {
    db::Statement q(db, "SELECT l.name FROM simbrief_profile p JOIN layout l USING (layout_id)"
                        " WHERE p.simbrief_airframe_id = ?");
    q.bind(1, internalId);
    if (!q.next()) return std::nullopt;
    return q.text(0);
}

std::vector<Cabin> layoutCabins(db::Database& db, std::int64_t layoutId) {
    std::vector<Cabin> out;
    db::Statement q(db, "SELECT cabin_class, seats FROM layout_cabin WHERE layout_id = ?"
                        " ORDER BY CASE cabin_class WHEN 'first' THEN 0 WHEN 'business' THEN 1 ELSE 2 END");
    q.bind(1, layoutId);
    while (q.next()) out.push_back({q.text(0), static_cast<int>(q.integer(1))});
    return out;
}

std::vector<Hold> layoutShares(db::Database& db, std::int64_t layoutId) {
    std::vector<Hold> out;
    db::Statement q(db, "SELECT hold, share_lb, ratio FROM layout_hold WHERE layout_id = ?"
                        " ORDER BY CASE hold WHEN 'main_deck' THEN 0 WHEN 'forward' THEN 1 WHEN 'aft' THEN 2 ELSE 3 END");
    q.bind(1, layoutId);
    while (q.next()) out.push_back({q.text(0), static_cast<int>(q.integer(1)), static_cast<int>(q.integer(2))});
    return out;
}

std::vector<Hold> layoutHolds(db::Database& db, std::int64_t layoutId) {
    std::vector<Hold> shares = layoutShares(db, layoutId);
    const auto profile = layoutProfile(db, layoutId);
    if (!profile || shares.empty()) return shares;
    return holdsForMaxCargo(shares, *profile->values.maxCargoLb);
}

}  // namespace blocktime
