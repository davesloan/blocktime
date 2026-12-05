// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_history.h"

#include <map>

#include "dates.h"
#include "ship_name.h"

namespace blocktime {

std::vector<HistoryDay> rotationHistory(db::Database& db, std::int64_t journeyId, int onTimeMin,
                                        const std::chrono::time_zone* zone) {
    db::Statement q(db,
                    "SELECT l.flight_number, o.icao_code, a.icao_code, s.scheduled_in_at, b.block_out_at,"
                    " b.block_in_at, dy.airplane_id,"
                    " (SELECT COALESCE(SUM(x.amount_cents), 0) FROM background_leg_money_line m JOIN ledger_line x"
                    "  USING (ledger_line_id) WHERE m.scheduled_leg_id = s.scheduled_leg_id)"
                    " FROM background_leg_settlement t JOIN background_leg b USING (scheduled_leg_id)"
                    " JOIN scheduled_leg s USING (scheduled_leg_id) JOIN ship_day dy USING (ship_day_id)"
                    " JOIN journey_leg l USING (journey_leg_id) JOIN journey j ON j.journey_id = l.journey_id"
                    " JOIN airport a ON a.airport_id = l.destination_airport_id"
                    " JOIN airport o ON o.airport_id = COALESCE((SELECT p.destination_airport_id FROM journey_leg p"
                    "  WHERE p.journey_id = l.journey_id AND p.seq = l.seq - 1), j.start_airport_id)"
                    " WHERE l.journey_id = ? ORDER BY b.block_in_at, s.scheduled_leg_id");
    q.bind(1, journeyId);
    std::map<std::string, HistoryDay, std::greater<>> byDay;  // newest day first
    while (q.next()) {
        HistoryLeg leg;
        leg.flightNumber = q.text(0);
        leg.originIcao = q.text(1);
        leg.destinationIcao = q.text(2);
        leg.scheduledIn = q.text(3);
        leg.blockOut = q.text(4);
        leg.blockIn = q.text(5);
        leg.shipLabel = shipLabel(q.integer(6));
        leg.netCents = q.integer(7);
        const auto scheduled = parseInstant(leg.scheduledIn), parked = parseInstant(leg.blockIn);
        leg.onTime = scheduled && parked && *parked - *scheduled <= std::chrono::minutes(onTimeMin);
        // The local day as an ISO date: the instant moved into the zone.
        std::string day;
        if (parked && zone) {
            const auto local = std::chrono::zoned_time{zone, *parked}.get_local_time();
            const std::chrono::year_month_day ymd{std::chrono::floor<std::chrono::days>(local)};
            day = formatDate(ymd);
        }
        HistoryDay& d = byDay[day];
        d.date = day;
        d.onTime += leg.onTime ? 1 : 0;
        d.netCents += leg.netCents;
        d.legs.push_back(std::move(leg));
    }
    std::vector<HistoryDay> out;
    for (auto& [day, d] : byDay) out.push_back(std::move(d));
    return out;
}

}  // namespace blocktime
