// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "money_reset.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "accepted_breakdown.h"
#include "flight_settlement.h"
#include "geo.h"
#include "pricing.h"

namespace blocktime {

namespace {

constexpr double kMetresPerNm = 1852.0;

// What the reset needs about one settled flight.
struct Settled {
    std::int64_t id = 0;
    PriceInput in;
    double blockHours = 0;
    int fuelAddedLb = 0;
    std::string blockInAt;
    bool accepted = false;
};

}  // namespace

Rates resetRates() {
    Rates r;
    r.fuelPer100Lb = 4100;
    r.landingPer1000LbMlw = 4.50;
    r.cargoHandlingPer1000Lb = 40;
    r.flightAttendantPerHour = 55;
    r.narrowbody = {300, 900, 1.00, 200, 300, 42, 0.042};
    r.widebody = {900, 7500, 2.00, 300, 2500, 29, 0.029};
    r.catering = {5, 15, 35};
    r.economyBase = 90;
    r.economyPerNm = 0.10;
    r.businessTimesEconomy = 3;
    r.firstTimesEconomy = 5;
    r.vipFareBase = 300;
    r.vipFarePerNm = 0.45;
    r.vipPilotPerHour = 250;
    r.vipFlightAttendantPerHour = 75;
    r.vipFlightAttendantsTimes = 3;
    r.vipCateringTimes = 2;
    r.charterPerHour = 12500;
    r.charterMinHours = 2;
    r.gaServices = 1500;
    r.cargoBasePer100Lb = 15;
    r.cargoPer100LbPerNm = 0.028;
    r.selfDeliveryBonus = 1000;
    return r;
}

bool resetFlightMoney(db::Database& db, std::string* error) {
    const auto fail = [&](const std::string& message) {
        if (error) *error = "pricing the flights again: " + message;
        return false;
    };
    std::vector<Settled> flights;
    {
        db::Statement q(db,
                        "SELECT f.flight_id, f.kind, t.family, t.role, t.cruise_speed_kt, f.cargo_lb, o.latitude,"
                        " o.longitude, d.latitude, d.longitude, l.mlw_lb, f.fuel_price_cents_per_100lb,"
                        " p.est_block_s, p.ramp_fuel_lb, f.fuel_on_record_lb, f.fuel_out_lb, a.hourly_lease_cents,"
                        " unixepoch(f.block_in_at) - unixepoch(f.block_out_at), f.block_in_at,"
                        " (SELECT COALESCE(SUM(c.seats), 0) FROM airplane_cabin c WHERE c.airplane_id = a.airplane_id),"
                        " EXISTS (SELECT 1 FROM flight_acceptance x WHERE x.flight_id = f.flight_id)"
                        " FROM flight f JOIN airplane a ON a.airplane_id = f.airplane_id"
                        " JOIN aircraft_type t ON t.aircraft_type_id = a.aircraft_type_id"
                        " JOIN airport o ON o.airport_id = f.origin_airport_id"
                        " JOIN airport d ON d.airport_id = f.planned_destination_airport_id"
                        " LEFT JOIN airplane_limits l ON l.airplane_id = a.airplane_id"
                        " LEFT JOIN flight_plan p ON p.flight_id = f.flight_id ORDER BY f.flight_id");
        while (q.next()) {
            Settled s;
            s.id = q.integer(0);
            PriceInput& in = s.in;
            in.kind = parseKind(q.text(1)).value_or(FlightKind::Passenger);
            in.family = q.text(2);
            in.role = q.text(3);
            in.cruiseSpeedKt = static_cast<int>(q.integer(4));
            in.cargoLb = static_cast<int>(q.integer(5));
            in.distanceNm = distanceMeters(q.real(6), q.real(7), q.real(8), q.real(9)) / kMetresPerNm;
            in.mlwLb = q.isNull(10) ? 0 : static_cast<int>(q.integer(10));
            in.fuelPriceCentsPer100Lb = q.integer(11);
            if (!q.isNull(12)) {
                in.planBlockS = static_cast<int>(q.integer(12));
                in.planRampFuelLb = static_cast<int>(q.integer(13));
            }
            in.fuelOnRecordLb = static_cast<int>(q.integer(14));
            s.fuelAddedLb = std::max(0, static_cast<int>(q.integer(15)) - in.fuelOnRecordLb);  // added, not burned
            in.leaseCentsPerHour = q.integer(16);
            s.blockHours = static_cast<double>(q.integer(17)) / 3600.0;
            s.blockInAt = q.text(18);
            in.seatsInstalled = static_cast<int>(q.integer(19));
            s.accepted = q.integer(20) != 0;
            flights.push_back(std::move(s));
        }
        if (!q.error().empty()) return fail(q.error());
    }
    const Rates rates = resetRates();
    for (Settled& s : flights) {
        db::Statement cabins(db, "SELECT cabin_class, passengers FROM flight_cabin WHERE flight_id = ?");
        cabins.bind(1, s.id);
        while (cabins.next()) s.in.cabins.push_back({cabins.text(0), static_cast<int>(cabins.integer(1))});
        Preview settled;
        if (s.accepted) {
            // As if accepted under the new rules from the flight's own plan, then settled as settling does (D-288).
            const Preview accepted = pricePreview(s.in, rates);
            std::string message;
            if (!replaceAcceptedLines(db, s.id, accepted, &message)) return fail(message);
            settled = settleAccepted(accepted, s.blockHours, s.fuelAddedLb, s.in.fuelPriceCentsPer100Lb);
        } else {
            s.in.actualBlockHours = s.blockHours;
            s.in.fuelAddedLb = s.fuelAddedLb;
            settled = pricePreview(s.in, rates);
        }
        std::string message;
        if (!postFlightLines(db, s.id, s.blockInAt, settled, &message)) return fail(message);
    }
    return true;
}

}  // namespace blocktime
