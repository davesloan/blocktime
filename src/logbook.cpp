// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "logbook.h"

#include <format>

namespace blocktime {

Logbook emptyLogbook() {
    Logbook book;
    book.families = {LogbookRow{"737"}, LogbookRow{"777"}};
    return book;
}

std::optional<Logbook> readLogbook(db::Database& db) {
    Logbook book = emptyLogbook();

    // Block time is the same expression hoursFlown() sums, so the Total and the slot bar agree.
    db::Statement families(db, "SELECT t.family, COUNT(*), SUM(unixepoch(f.block_in_at) - unixepoch(f.block_out_at))"
                               " FROM flight f JOIN airplane p USING (airplane_id)"
                               " JOIN layout l ON l.layout_id = p.layout_id"
                               " JOIN aircraft_type t ON t.aircraft_type_id = l.aircraft_type_id"
                               " GROUP BY t.family");
    while (families.next()) {
        const std::string family = families.text(0);
        for (LogbookRow& row : book.families) {
            if (row.family != family) continue;
            row.flights = static_cast<int>(families.integer(1));
            row.blockSeconds = families.integer(2);
        }
    }
    if (!families.error().empty()) return std::nullopt;
    for (const LogbookRow& row : book.families) {
        book.total.flights += row.flights;
        book.total.blockSeconds += row.blockSeconds;
    }

    // The longest by block time, shown where it parked; a tie goes to the earlier flight (D-299).
    db::Statement longest(db, "SELECT o.icao_code, a.icao_code, t.code, p.airplane_id, l.name,"
                              " unixepoch(f.block_in_at) - unixepoch(f.block_out_at) AS seconds"
                              " FROM flight f JOIN airplane p USING (airplane_id)"
                              " JOIN layout l ON l.layout_id = p.layout_id"
                              " JOIN aircraft_type t ON t.aircraft_type_id = l.aircraft_type_id"
                              " JOIN airport o ON o.airport_id = f.origin_airport_id"
                              " JOIN airport a ON a.airport_id = f.arrival_airport_id"
                              " ORDER BY seconds DESC, unixepoch(f.block_out_at) ASC LIMIT 1");
    if (longest.next()) {
        book.longest = LongestFlight{longest.text(0), longest.text(1), longest.text(2), longest.integer(3),
                                     longest.text(4), longest.integer(5)};
    }
    if (!longest.error().empty()) return std::nullopt;
    return book;
}

std::string logbookHours(std::int64_t seconds) {
    return std::format("{:.1f}", static_cast<double>(seconds) / 3600.0);
}

std::string logbookBlockTime(std::int64_t seconds) {
    const std::int64_t minutes = (seconds + 30) / 60;
    return std::format("{}:{:02}", minutes / 60, minutes % 60);
}

std::string logbookAverage(const LogbookRow& row) {
    if (row.flights == 0) return "—";
    return logbookBlockTime(row.blockSeconds / row.flights);
}

}  // namespace blocktime
