// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// blocktime-rotations (milestone 21, D-338): runs a scratch copy of the airline's rotations forward a few days with
// the app's own engine and prints every ship's legs, so the dispatcher and the money can be checked without waiting
// for days. Dave's airline is copied, never written (D-226); the copies are deleted at exit.
//
//   blocktime-rotations [--days N] [--assign "<journey>" <ship>]... [--check-steps] [--lines] [--data-dir <folder>]
//
// --assign puts ships on a complete journey in the copy first (as Assign ship would, now). --check-steps runs the same
// span again on a second copy in 30-minute steps and says whether both wrote the same rows (D-330: catch-up and live
// running are one calculation). --data-dir reads another folder than %LOCALAPPDATA%\BlockTime.

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#include "airline_db.h"
#include "catalog.h"
#include "data_dir.h"
#include "dates.h"
#include "local_time.h"
#include "rates.h"
#include "rotation_config.h"
#include "rotation_engine.h"
#include "rotation_store.h"
#include "sqlite_db.h"

using namespace blocktime;
using namespace std::chrono;

namespace {

struct Options {
    int days = 3;
    std::vector<std::pair<std::string, std::int64_t>> assign;
    bool checkSteps = false;
    bool lines = false;
    std::filesystem::path from = realDataDir();
};

std::optional<db::Database> openCopy(const Options& o, const std::filesystem::path& dir, std::string* error) {
    std::filesystem::remove_all(dir);
    if (!seedDataDir(o.from, dir, false, error)) return std::nullopt;
    AirlineDbOpen opened = openAirlineDatabase(dir / "blocktime.db");  // the copy is migrated, never the airline
    if (!opened.db) *error = opened.error;
    return std::move(opened.db);
}

bool assignAll(db::Database& d, const Options& o, sys_seconds now, std::string* error) {
    for (const auto& [name, ship] : o.assign) {
        db::Statement q(d, "SELECT journey_id FROM journey WHERE name = ? COLLATE NOCASE");
        q.bind(1, name);
        if (!q.next()) return *error = "no journey named " + name, false;
        if (!assignShip(d, q.integer(0), ship, formatInstant(now), error)) return false;
    }
    return true;
}

std::string dump(db::Database& d) {
    std::string out;
    for (const char* table : {"rotation_ship", "ship_day", "scheduled_leg", "scheduled_leg_cabin", "background_leg",
                              "background_leg_phase", "background_leg_settlement", "background_leg_money_line",
                              "ledger_line"}) {
        db::Statement cols(d, std::string("SELECT group_concat(name, \" || '|' || \") FROM pragma_table_info('") +
                                  table + "')");
        if (!cols.next()) continue;
        db::Statement q(d, "SELECT " + cols.text(0) + " FROM " + table + " ORDER BY 1");
        out += std::string(table) + ":\n";
        while (q.next()) out += q.text(0) + "\n";
    }
    return out;
}

std::string money(std::int64_t cents) {
    const std::int64_t dollars = (cents < 0 ? -cents : cents) / 100;
    return std::format("{}${}", cents < 0 ? "-" : "+", dollars);
}

void report(db::Database& d, sys_seconds since, int onTimeMin) {
    db::Statement q(d,
                    "SELECT dy.airplane_id, s.scheduled_out_at, s.scheduled_in_at, b.block_out_at, b.block_in_at,"
                    " l.flight_number, o.icao_code, a.icao_code,"
                    " (SELECT COALESCE(SUM(x.amount_cents), 0) FROM background_leg_money_line m JOIN ledger_line x"
                    "  USING (ledger_line_id) WHERE m.scheduled_leg_id = s.scheduled_leg_id),"
                    " EXISTS (SELECT 1 FROM background_leg_settlement t WHERE t.scheduled_leg_id = s.scheduled_leg_id)"
                    " FROM scheduled_leg s JOIN ship_day dy USING (ship_day_id) JOIN journey_leg l USING (journey_leg_id)"
                    " JOIN journey j ON j.journey_id = l.journey_id"
                    " JOIN airport a ON a.airport_id = l.destination_airport_id"
                    " JOIN airport o ON o.airport_id = COALESCE((SELECT p.destination_airport_id FROM journey_leg p"
                    "  WHERE p.journey_id = l.journey_id AND p.seq = l.seq - 1), j.start_airport_id)"
                    " LEFT JOIN background_leg b USING (scheduled_leg_id)"
                    " WHERE s.scheduled_out_at >= ? ORDER BY dy.airplane_id, s.scheduled_out_at");
    q.bind(1, formatInstant(since));
    int legs = 0, onTime = 0;
    std::int64_t net = 0, ship = 0;
    while (q.next()) {
        if (q.integer(0) != ship) {
            ship = q.integer(0);
            std::cout << std::format("\nShip {}\n", ship);
        }
        const std::string sOut = q.text(1), sIn = q.text(2);
        std::string actual = "not flown", late;
        if (!q.isNull(3)) {
            actual = std::format("act {}-{}", localClock(q.text(3)), localClock(q.text(4)));
            const auto minutesLate = duration_cast<minutes>(*parseInstant(q.text(4)) - *parseInstant(sIn)).count();
            late = std::format("{:+}", minutesLate);
            if (q.integer(9) != 0) {
                ++legs;
                if (minutesLate <= onTimeMin) ++onTime;
                net += q.integer(8);
            }
        }
        std::cout << std::format("  {:<7} {:<5} {}-{}  sched {}-{}  {:<22} {:>4}  {}\n", localDayMonth(sOut),
                                 q.text(5), q.text(6), q.text(7), localClock(sOut), localClock(sIn), actual, late,
                                 q.integer(9) != 0 ? "net " + money(q.integer(8)) : std::string());
    }
    std::cout << std::format("\n{} legs settled, {} on time ({}%), net {}\n", legs, onTime,
                             legs ? onTime * 100 / legs : 0, money(net));
}

// --lines: what the settled legs earned and paid, by ledger category, and how full they flew.
void reportLines(db::Database& d) {
    db::Statement q(d,
                    "SELECT x.category, COUNT(*), SUM(x.amount_cents) FROM background_leg_money_line m"
                    " JOIN ledger_line x USING (ledger_line_id) GROUP BY x.category ORDER BY 3");
    std::cout << "\nMoney by category over the settled legs:\n";
    while (q.next())
        std::cout << std::format("  {:<22} {:>3} lines  {}\n", q.text(0), q.integer(1), money(q.integer(2)));
    db::Statement l(d,
                    "SELECT c.cabin_class, AVG(c.passengers) FROM scheduled_leg_cabin c"
                    " JOIN background_leg_settlement USING (scheduled_leg_id) GROUP BY c.cabin_class");
    std::cout << "Average passengers per settled leg:\n";
    while (l.next()) std::cout << std::format("  {:<22} {:.0f}\n", l.text(0), l.real(1));
}

}  // namespace

int main(int argc, char* argv[]) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--days" && i + 1 < argc) {
            o.days = std::stoi(argv[++i]);
        } else if (a == "--assign" && i + 2 < argc) {
            const std::string name = argv[++i];
            o.assign.emplace_back(name, std::stoll(argv[++i]));
        } else if (a == "--check-steps") {
            o.checkSteps = true;
        } else if (a == "--lines") {
            o.lines = true;
        } else if (a == "--data-dir" && i + 1 < argc) {
            o.from = argv[++i];
        } else {
            std::cerr << "usage: blocktime-rotations [--days N] [--assign \"<journey>\" <ship>]... [--check-steps]"
                         " [--data-dir <folder>]\n";
            return 2;
        }
    }
    const auto scratch = std::filesystem::temp_directory_path() / "BlockTime-rotations";
    struct Cleanup {
        std::filesystem::path dir;
        ~Cleanup() {
            std::error_code ec;
            std::filesystem::remove_all(dir, ec);
        }
    } const cleanup{scratch};
    std::string error;
    auto a = openCopy(o, scratch / "a", &error);
    if (!a) return std::cerr << "Can't copy the airline: " << error << "\n", 1;
    const Catalog catalog = loadCatalogDir(defaultCatalogDir(), nullptr);
    const auto rates = loadRates(scratch / "a" / "rates.yaml", &error);
    if (!rates) return std::cerr << error << "\n", 1;
    auto config = readRotationConfig(scratch / "a" / "rotations.yaml", &error);
    if (!config) {
        std::cout << "No readable rotations.yaml (" << error << "): using the built-in numbers.\n";
        config = RotationConfig{};
    }
    const sys_seconds now = floor<seconds>(system_clock::now());
    const sys_seconds until = now + hours(24 * o.days);
    if (!assignAll(*a, o, now, &error)) return std::cerr << error << "\n", 1;
    RotationEngine engine(*a, catalog);
    if (!engine.advanceTo(until, *rates, *config, &error)) return std::cerr << error << "\n", 1;
    std::cout << std::format("Rotations from now to {} days ahead (times in this PC's zone):\n", o.days);
    report(*a, now, config->onTimeMin);
    if (o.lines) reportLines(*a);

    if (o.checkSteps) {
        auto b = openCopy(o, scratch / "b", &error);
        if (!b || !assignAll(*b, o, now, &error)) return std::cerr << error << "\n", 1;
        for (sys_seconds t = now; t < until + minutes(30); t += minutes(30)) {
            RotationEngine stepper(*b, catalog);
            if (!stepper.advanceTo(std::min(t, until), *rates, *config, &error)) return std::cerr << error << "\n", 1;
        }
        const std::string x = dump(*a), y = dump(*b);
        if (x == y) {
            std::cout << "steps match\n";
        } else {
            std::size_t at = 0;
            while (at < x.size() && at < y.size() && x[at] == y[at]) ++at;
            const std::size_t from = x.rfind('\n', at) == std::string::npos ? 0 : x.rfind('\n', at) + 1;
            std::cout << "steps differ at:\n  jump:  " << x.substr(from, x.find('\n', at) - from)
                      << "\n  steps: " << y.substr(from, y.find('\n', at) - from) << "\n";
            return 1;
        }
    }
    return 0;
}
