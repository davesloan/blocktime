// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "leasing.h"
#include "rotation_store.h"

#include <algorithm>
#include <format>

#include "airline_queries.h"
#include "journey_store.h"
#include "layouts.h"
#include "money.h"
#include "ship_name.h"

namespace blocktime {

namespace {

// Airplanes in the fleet: leased and not returned. Slots cap them (design.md §6). nullopt if the read failed.
std::optional<std::int64_t> fleetSize(db::Database& db) {
    db::Statement q(db, "SELECT COUNT(*) FROM airplane WHERE returned_on IS NULL");
    if (!q.next()) return std::nullopt;
    return q.integer(0);
}

struct Airport {
    std::int64_t id = 0;
    int longestRunwayFt = 0;
};

std::optional<Airport> airport(db::Database& db, const std::string& icao) {
    db::Statement q(db, "SELECT airport_id, longest_runway_ft FROM airport WHERE icao_code = ?");
    q.bind(1, icao);
    if (!q.next()) return std::nullopt;
    return Airport{q.integer(0), static_cast<int>(q.integer(1))};
}

bool run(db::Statement& q, std::string& error) {
    if (q.run()) return true;
    error = q.error();
    return false;
}

std::string joined(const std::vector<std::string>& items) {
    std::string out;
    for (const std::string& item : items) out += (out.empty() ? "" : ", ") + item;
    return out;
}

bool digitsOnly(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

int seatsOf(const std::vector<Cabin>& cabins) {
    int seats = 0;
    for (const Cabin& c : cabins) seats += c.seats;
    return seats;
}

// What's wrong with a profile screenshot for this type and layout, as the form says it; "" when it can be saved.
std::string readingRefusal(const SimbriefReading& r, const CatalogType& type, const std::string& layoutName,
                           int seats) {
    if (const auto missing = missingFields(r); !missing.empty()) return "Not read yet: " + joined(missing) + ".";
    if (const auto zero = zeroFields(r); !zero.empty()) return "Must be more than 0: " + joined(zero) + ".";
    const auto& bases = type.simbriefBaseTypes;
    if (std::find(bases.begin(), bases.end(), r.baseType) == bases.end()) {
        return std::format("SimBrief's base type {} isn't a {}.", r.baseType, type.code);
    }
    if (seats != *r.maxPassengers) {
        return std::format("SimBrief's Max Passengers is {}, but the {} has {} seats.", *r.maxPassengers, layoutName,
                           seats);
    }
    if (*r.mzfwLb <= *r.emptyWeightLb) return "Max Zero Fuel Weight must be more than Empty Weight.";
    return "";
}

// What a lease would write, worked out by the checks.
struct LeasePlan {
    std::int64_t layoutId = 0;
    std::int64_t locationId = 0;
    bool awaitingDelivery = true;
    std::int64_t factoryId = 0;
    std::optional<std::int64_t> deliveryAirportId;  // instant delivery somewhere other than the factory
};

// Every check a lease must pass, in the form's order; fills `plan` when it passes. "" means it would be leased.
std::string check(db::Database& db, const LeaseRequest& req, std::optional<int> slots, LeasePlan& plan) {
    if (!req.type || !req.layout) return "Pick a layout.";
    const std::string& name = req.layout->name;
    const auto layout = layoutId(db, name);
    if (!layout) return std::format("The {} isn't in the database yet.", name);
    plan.layoutId = *layout;
    const auto profile = layoutProfile(db, *layout);
    if (profile && req.reading) return std::format("The {} already has its SimBrief profile.", name);
    if (!profile && !req.reading) return std::format("Drop the {}'s SimBrief profile screenshot first.", name);
    int minRunwayFt = 0;
    if (req.reading) {
        const SimbriefReading& r = *req.reading;
        if (std::string why = readingRefusal(r, *req.type, name, seatsOf(req.layout->cabins)); !why.empty()) {
            return why;
        }
        if (const auto owner = profileOwner(db, r.internalId)) {
            return std::format("SimBrief airframe {} is already the {}'s profile.", r.internalId, *owner);
        }
        minRunwayFt = *r.minRunwayFt;
    } else {
        minRunwayFt = profile->limits.minRunwayFt;
    }
    if (!req.flightNumber.empty()) {
        if (req.flightNumber.size() > 4 || !digitsOnly(req.flightNumber)) return "The flight number must be 1 to 4 digits.";
        db::Statement owner(db, "SELECT airplane_id FROM airplane WHERE free_flight_number = ? AND returned_on IS NULL");
        owner.bind(1, req.flightNumber);
        if (owner.next()) return std::format("Flight number {} belongs to {}.", req.flightNumber, shipLabel(owner.integer(0)));
        if (std::string clash = journeyNumberClash(db, req.flightNumber); !clash.empty()) return clash;  // D-307
    }
    const auto hours = hoursFlown(db);
    const auto inFleet = fleetSize(db);
    if (!hours || !inFleet) return "Couldn't read the fleet.";
    const int slotCount = slots.value_or(slotsEarned(*hours));
    if (*inFleet >= slotCount) {
        return std::format("All {} slots are in use. Slot {} comes at {:.0f} hours flown (you have {:.1f}).", slotCount,
                           slotCount + 1, hoursForSlot(slotCount + 1), *hours);
    }
    const auto factory = airport(db, req.type->factoryIcao);
    if (!factory) {
        return std::format("{} (the factory) isn't in the airport data. Run blocktime-import (README).",
                           req.type->factoryIcao);
    }
    plan.locationId = factory->id;
    plan.factoryId = factory->id;
    plan.awaitingDelivery = true;
    if (req.instantDeliveryIcao) {
        const std::string& to = *req.instantDeliveryIcao;
        const auto destination = airport(db, to);
        if (!destination) return std::format("{} isn't in the airport data.", to);
        if (destination->longestRunwayFt < minRunwayFt) {
            return std::format("{}'s longest runway is {} ft; the {} needs {} ft.", to,
                               formatNumber(destination->longestRunwayFt), name, formatNumber(minRunwayFt));
        }
        plan.locationId = destination->id;
        plan.awaitingDelivery = false;
        if (to != req.type->factoryIcao) plan.deliveryAirportId = destination->id;  // free (D-287)
    }
    // Nothing is charged at lease (D-284), so only a balance already below zero stops one (design.md §5).
    if (const Cents cash = cashCents(db); cash < 0) {
        return std::format("Cash is below zero (−{}). Fly a leg to bring it back first.", formatMoneyFull(-cash));
    }
    return "";
}

// Writes the planned lease. Call inside a transaction.
std::optional<std::int64_t> write(db::Database& db, const LeaseRequest& req, const LeasePlan& plan, std::string& error) {
    db::Statement insert(db,
                         "INSERT INTO airplane (layout_id, leased_on, hourly_lease_cents, location_airport_id,"
                         " fuel_on_board_lb, awaiting_delivery, free_flight_number) VALUES (?, ?, ?, ?, 0, ?, ?)"
                         " RETURNING airplane_id");
    insert.bind(1, plan.layoutId);
    insert.bind(2, formatDate(req.today));
    insert.bind(3, req.type->hourlyLeaseCents);
    insert.bind(4, plan.locationId);
    insert.bind(5, static_cast<std::int64_t>(plan.awaitingDelivery ? 1 : 0));
    if (req.flightNumber.empty()) {
        insert.bindNull(6);
    } else {
        insert.bind(6, req.flightNumber);
    }
    if (!insert.next()) {
        error = insert.error();
        return std::nullopt;
    }
    const std::int64_t id = insert.integer(0);
    insert.reset();

    // The layout's first lease reads its profile (D-304).
    if (req.reading &&
        !writeProfile(db, plan.layoutId, req.reading->internalId, *req.reading, formatInstant(req.today), error)) {
        return std::nullopt;
    }
    if (plan.deliveryAirportId) {
        db::Statement delivery(db, "INSERT INTO instant_delivery (airplane_id, from_airport_id, to_airport_id)"
                                   " VALUES (?, ?, ?)");
        delivery.bind(1, id);
        delivery.bind(2, plan.factoryId);
        delivery.bind(3, *plan.deliveryAirportId);
        if (!run(delivery, error)) return std::nullopt;
    }
    return id;
}

}  // namespace

bool syncCatalogTypes(db::Database& db, const Catalog& catalog, std::string* error) {
    db::Transaction tx(db);
    if (!tx.active()) {
        if (error) *error = "couldn't start a transaction: " + tx.error();
        return false;
    }
    db::Statement upsert(db,
                         "INSERT INTO aircraft_type (code, family, role, turnaround_min, cruise_speed_kt, sim_folder)"
                         " VALUES (?, ?, ?, ?, ?, ?)"
                         " ON CONFLICT (code) DO UPDATE SET family = excluded.family, role = excluded.role,"
                         " turnaround_min = excluded.turnaround_min, cruise_speed_kt = excluded.cruise_speed_kt,"
                         " sim_folder = excluded.sim_folder");
    for (const CatalogType& t : catalog.types) {
        upsert.reset();
        upsert.bind(1, t.code);
        upsert.bind(2, t.family);
        upsert.bind(3, t.role);
        upsert.bind(4, static_cast<std::int64_t>(t.turnaroundMin));
        upsert.bind(5, static_cast<std::int64_t>(t.cruiseSpeedKt));
        upsert.bind(6, t.simFolder);
        if (!upsert.run()) {
            if (error) *error = t.code + ": " + upsert.error();
            return false;
        }
    }
    return tx.commit(error);
}

int slotsEarned(double hoursFlown) {
    int n = kStartingSlots;
    while (n < kMaxSlots && hoursForSlot(n + 1) <= hoursFlown) ++n;
    return n;
}

double hoursForSlot(int n) { return n <= kStartingSlots ? 0.0 : 10.0 * (n - kStartingSlots); }

std::string leaseRefusal(db::Database& db, const LeaseRequest& request, const Rates& /*rates*/,
                         std::optional<int> slots) {
    LeasePlan plan;
    return check(db, request, slots, plan);
}

LeaseResult leaseAirplane(db::Database& db, const LeaseRequest& request, const Rates& /*rates*/,
                          std::optional<int> slots) {
    db::Transaction tx(db);
    if (!tx.active()) return {std::nullopt, "Couldn't start a transaction: " + tx.error()};
    LeasePlan plan;
    if (std::string refusal = check(db, request, slots, plan); !refusal.empty()) {
        return {std::nullopt, std::move(refusal)};
    }
    std::string error;
    const auto id = write(db, request, plan, error);
    if (!id || !tx.commit(&error)) return {std::nullopt, "Couldn't lease it: " + error};
    return {id, ""};
}

namespace {

// A ship as a re-read or a return needs it.
struct Current {
    std::int64_t layoutId = 0;
    std::string typeCode, layoutName;
    bool returned = false, planned = false;
    std::optional<std::int64_t> plannedOnLayout;  // another ship of the layout with the planned flight
    std::optional<SimbriefProfile> profile;
    int seats = 0;
    std::vector<Hold> shares, holds;
};

std::optional<Current> current(db::Database& db, std::int64_t id) {
    Current c;
    {
        db::Statement q(db,
                        "SELECT a.layout_id, t.code, l.name, a.returned_on IS NOT NULL,"
                        " EXISTS (SELECT 1 FROM planned_flight p WHERE p.airplane_id = a.airplane_id),"
                        " (SELECT p.airplane_id FROM planned_flight p JOIN airplane o USING (airplane_id)"
                        "  WHERE o.layout_id = a.layout_id AND o.airplane_id <> a.airplane_id)"
                        " FROM airplane a JOIN layout l USING (layout_id) JOIN aircraft_type t USING (aircraft_type_id)"
                        " WHERE a.airplane_id = ?");
        q.bind(1, id);
        if (!q.next()) return std::nullopt;
        c.layoutId = q.integer(0);
        c.typeCode = q.text(1);
        c.layoutName = q.text(2);
        c.returned = q.integer(3) != 0;
        c.planned = q.integer(4) != 0;
        if (!q.isNull(5)) c.plannedOnLayout = q.integer(5);
    }
    c.profile = layoutProfile(db, c.layoutId);
    c.seats = seatsOf(layoutCabins(db, c.layoutId));
    c.shares = layoutShares(db, c.layoutId);
    c.holds = layoutHolds(db, c.layoutId);
    return c;
}

std::string pounds(std::optional<int> lb) { return lb ? formatNumber(*lb) + " lb" : "—"; }

std::string holdLabel(const std::string& hold) {
    if (hold == "main_deck") return "Main deck";
    std::string label = hold + " hold";
    label[0] = static_cast<char>(label[0] - 'a' + 'A');
    return label;
}

// The refusal and the changes, from the ship's layout as it is.
RereadPlan plan(db::Database& db, const Catalog& catalog, std::int64_t airplaneId, const Current& c,
                const SimbriefReading& r) {
    RereadPlan out;
    const auto refuse = [&](std::string why) {
        out.refusal = std::move(why);
        return out;
    };
    if (c.returned) return refuse(shipLabel(airplaneId) + " has been returned.");
    if (c.planned) return refuse(shipLabel(airplaneId) + " has a flight planned. Settle or cancel it first.");
    if (c.plannedOnLayout) {
        return refuse(shipLabel(*c.plannedOnLayout) +
                      " has a flight planned on this layout. Settle or cancel it first.");
    }
    const CatalogType* type = catalog.type(c.typeCode);
    if (!type) return refuse(c.typeCode + " isn't in the aircraft files.");
    if (std::string why = readingRefusal(r, *type, c.layoutName, c.seats); !why.empty()) return refuse(why);
    if (const auto owner = profileOwner(db, r.internalId); owner && *owner != c.layoutName) {
        return refuse(std::format("SimBrief airframe {} is already the {}'s profile.", r.internalId, *owner));
    }

    const auto change = [&](const std::string& label, const std::string& before, const std::string& after) {
        if (before != after) out.changes.push_back({label, before, after});
    };
    const SimbriefReading* s = c.profile ? &c.profile->values : nullptr;
    const auto was = [&](std::optional<int> SimbriefReading::*field) { return s ? s->*field : std::nullopt; };
    change("Internal ID", c.profile ? c.profile->internalId : "—", r.internalId);
    change("Passenger weight", pounds(was(&SimbriefReading::passengerWeightLb)), pounds(r.passengerWeightLb));
    change("Bag weight", pounds(was(&SimbriefReading::bagWeightLb)), pounds(r.bagWeightLb));
    change("Empty weight", pounds(was(&SimbriefReading::emptyWeightLb)), pounds(r.emptyWeightLb));
    change("MZFW", pounds(was(&SimbriefReading::mzfwLb)), pounds(r.mzfwLb));
    change("MTOW", pounds(was(&SimbriefReading::mtowLb)), pounds(r.mtowLb));
    change("MLW", pounds(was(&SimbriefReading::mlwLb)), pounds(r.mlwLb));
    change("Max fuel", pounds(was(&SimbriefReading::maxFuelLb)), pounds(r.maxFuelLb));
    change("Max cargo", pounds(was(&SimbriefReading::maxCargoLb)), pounds(r.maxCargoLb));
    const auto minRunway = was(&SimbriefReading::minRunwayFt);
    change("Min runway", minRunway ? formatNumber(*minRunway) + " ft" : "—", formatNumber(*r.minRunwayFt) + " ft");
    for (const Hold& h : holdsForMaxCargo(c.shares, *r.maxCargoLb)) {
        const auto old = std::find_if(c.holds.begin(), c.holds.end(), [&](const Hold& o) { return o.hold == h.hold; });
        change(holdLabel(h.hold), !c.profile || old == c.holds.end() ? "—" : pounds(old->maxLb), pounds(h.maxLb));
    }
    return out;
}

}  // namespace

RereadPlan planReread(db::Database& db, const Catalog& catalog, std::int64_t airplaneId, const SimbriefReading& reading) {
    const auto c = current(db, airplaneId);
    if (!c) return {{}, "That airplane isn't in the database."};
    return plan(db, catalog, airplaneId, *c, reading);
}

std::string applyReread(db::Database& db, const Catalog& catalog, std::int64_t airplaneId, const SimbriefReading& r,
                        std::string_view readAt) {
    db::Transaction tx(db);
    if (!tx.active()) return "Couldn't start a transaction: " + tx.error();
    const auto c = current(db, airplaneId);
    if (!c) return "That airplane isn't in the database.";
    if (const RereadPlan p = plan(db, catalog, airplaneId, *c, r); !p.refusal.empty()) return p.refusal;
    std::string error;
    if (!writeProfile(db, c->layoutId, r.internalId, r, readAt, error)) return "Couldn't save it: " + error;
    if (!tx.commit(&error)) return "Couldn't save it: " + error;
    return "";
}

std::string returnAirplane(db::Database& db, std::int64_t airplaneId, Date today) {
    db::Transaction tx(db);
    if (!tx.active()) return "Couldn't start a transaction: " + tx.error();
    const auto c = current(db, airplaneId);
    if (!c) return "That airplane isn't in the database.";
    if (c->returned) return shipLabel(airplaneId) + " has been returned.";
    if (c->planned) return shipLabel(airplaneId) + " has a flight planned. Settle or cancel it first.";
    if (std::string why = onRotationRefusal(db, airplaneId); !why.empty()) {  // D-338
        return why.substr(0, why.size() - 1) + ": remove it first.";
    }
    if (const auto journey = journeyOfAirplane(db, airplaneId)) {  // D-309
        return std::format("{} is on the journey {}: pause it first.", shipLabel(airplaneId), journey->name);
    }

    std::string error;
    db::Statement ret(db, "UPDATE airplane SET returned_on = ?, return_reason = 'returned' WHERE airplane_id = ?");
    ret.bind(1, formatDate(today));
    ret.bind(2, airplaneId);
    if (!run(ret, error)) return "Couldn't return it: " + error;
    if (!tx.commit(&error)) return "Couldn't return it: " + error;
    return "";
}

}  // namespace blocktime
