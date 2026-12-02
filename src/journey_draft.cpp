// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_draft.h"

#include <algorithm>
#include <format>
#include <map>

#include "journey_store.h"
#include "money.h"
#include "ship_name.h"

namespace blocktime {

namespace {

std::string trimmed(std::string_view s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) return "";
    return std::string(s.substr(first, s.find_last_not_of(" \t") - first + 1));
}

struct Airport {
    std::string icao, name;
    double lat = 0, lon = 0;
    int longestRunwayFt = 0;
};

std::optional<Airport> airport(db::Database& db, std::string_view icao) {
    db::Statement q(db, "SELECT icao_code, name, latitude, longitude, longest_runway_ft FROM airport"
                        " WHERE icao_code = ?");
    q.bind(1, icao);
    if (!q.next()) return std::nullopt;
    return Airport{q.text(0), q.text(1), q.real(2), q.real(3), static_cast<int>(q.integer(4))};
}

struct Layout {
    std::string typeCode;
    int minRunwayFt = 0;  // 0 with no SimBrief profile read
};

std::optional<Layout> layout(db::Database& db, std::string_view name) {
    db::Statement q(db, "SELECT t.code, p.min_runway_ft FROM layout l JOIN aircraft_type t USING (aircraft_type_id)"
                        " LEFT JOIN simbrief_profile p ON p.layout_id = l.layout_id WHERE l.name = ?");
    q.bind(1, name);
    if (!q.next()) return std::nullopt;
    return Layout{q.text(0), q.isNull(1) ? 0 : static_cast<int>(q.integer(1))};
}

std::string nm(double distance) { return formatNumber(static_cast<std::int64_t>(distance + 0.5)); }

// Why the number can't be given; "" when it can. This journey's own unlocked legs and its planned leg don't count.
std::string numberClash(db::Database& db, std::int64_t journeyId, int seq, const std::string& number) {
    db::Statement leg(db, "SELECT j.name, l.seq FROM journey_leg l JOIN journey j USING (journey_id)"
                          " WHERE l.flight_number = ? AND NOT (l.journey_id = ?"
                          " AND NOT EXISTS (SELECT 1 FROM journey_leg_flight f WHERE f.journey_leg_id = l.journey_leg_id)"
                          " AND NOT EXISTS (SELECT 1 FROM planned_flight_journey_leg p"
                          " WHERE p.journey_leg_id = l.journey_leg_id))");
    leg.bind(1, number);
    leg.bind(2, journeyId);
    if (leg.next()) {
        return std::format("Leg {}'s flight number {} is already {}'s leg {}.", seq, number, leg.text(0),
                           leg.integer(1));
    }
    db::Statement ship(db, "SELECT airplane_id FROM airplane WHERE free_flight_number = ? AND returned_on IS NULL");
    ship.bind(1, number);
    if (ship.next()) {
        return std::format("Leg {}'s flight number {} is {}'s flight number.", seq, number, shipLabel(ship.integer(0)));
    }
    db::Statement planned(db, "SELECT 1 FROM planned_flight pf WHERE pf.flight_number = ? AND NOT EXISTS"
                              " (SELECT 1 FROM planned_flight_journey_leg p JOIN journey_leg l USING (journey_leg_id)"
                              " WHERE p.planned_flight_id = pf.planned_flight_id AND l.journey_id = ?)");
    planned.bind(1, number);
    planned.bind(2, journeyId);
    if (planned.next()) return std::format("Leg {}'s flight number {} is the planned flight's number.", seq, number);
    return "";
}

}  // namespace

bool DraftCheck::ok() const {
    return rules.ok() && refusals.empty() &&
           std::all_of(legs.begin(), legs.end(), [](const DraftLeg& l) { return l.known; });
}

DraftCheck checkDraft(db::Database& db, const Catalog* catalog, const JourneyDraft& draft) {
    DraftCheck check;
    std::optional<JourneyView> existing;
    if (draft.journeyId) existing = loadJourney(db, *draft.journeyId);
    std::map<std::int64_t, const JourneyLegView*> lockedById;
    if (existing) {
        for (const JourneyLegView& l : existing->legs) {
            if (l.flightId || l.planned) lockedById[l.id] = &l;
        }
    }

    const auto lay = layout(db, draft.layoutName);
    int rangeNm = 0;
    if (lay && catalog) {
        if (const CatalogType* t = catalog->type(lay->typeCode)) rangeNm = t->maxRangeNm;
    }

    // The legs as typed: origin, destination, distance, warnings.
    std::vector<PlannedLeg> planned;
    std::optional<Airport> at = airport(db, draft.startIcao);
    std::string atIcao = at ? at->icao : draft.startIcao;
    double knownNm = 0;
    for (const JourneyDraft::Leg& leg : draft.legs) {
        DraftLeg dl;
        dl.originIcao = atIcao;
        dl.destinationIcao = leg.destinationIcao;
        const auto to = airport(db, leg.destinationIcao);
        PlannedLeg pl{atIcao, leg.destinationIcao, 0, 0, 0, 0, leg.connecting};
        if (to) {
            dl.destinationName = to->name;
            dl.known = at.has_value();
        } else {
            dl.warning = "Not in the airport data";
        }
        if (dl.known) {
            pl = {at->icao, to->icao, at->lat, at->lon, to->lat, to->lon, leg.connecting};
            dl.distanceNm = legDistanceNm(pl);
            dl.courseDeg = legCourseDeg(pl);
            knownNm += dl.distanceNm;
            std::vector<std::string> warnings;
            if (rangeNm > 0 && dl.distanceNm > rangeNm) {
                warnings.push_back(std::format("{} nm, past the layout's range", nm(dl.distanceNm)));
            }
            if (lay && lay->minRunwayFt > 0 && to->longestRunwayFt < lay->minRunwayFt) {
                warnings.push_back(std::format("Longest runway {} ft, under the layout's {}",
                                               formatNumber(to->longestRunwayFt), formatNumber(lay->minRunwayFt)));
            }
            for (std::size_t w = 0; w < warnings.size(); ++w) dl.warning += (w ? "; " : "") + warnings[w];
        }
        if (leg.legId && lockedById.contains(*leg.legId)) {
            dl.locked = true;
            dl.flightNumber = lockedById.at(*leg.legId)->flightNumber;
        }
        planned.push_back(pl);
        check.legs.push_back(std::move(dl));
        at = to;
        atIcao = to ? to->icao : leg.destinationIcao;
    }
    check.rules = checkJourney(draft.startIcao, planned);
    check.rules.totalNm = knownNm;
    check.rules.farEnough = knownNm >= kJourneyMinNm;

    // Name and layout.
    const std::string name = trimmed(draft.name);
    if (name.empty()) {
        check.refusals.push_back("Give the journey a name.");
    } else {
        db::Statement taken(db, "SELECT name FROM journey WHERE name = ? COLLATE NOCASE AND journey_id <> ?");
        taken.bind(1, name);
        taken.bind(2, draft.journeyId.value_or(-1));
        if (taken.next()) check.refusals.push_back(std::format("There's already a journey called {}.", taken.text(0)));
    }
    if (!lay) check.refusals.push_back(std::format("There's no layout called {}.", draft.layoutName));

    // Numbers, in flying order: from leg 1 with nothing locked, else from the leg after the locked run.
    const std::size_t n = check.legs.size();
    std::vector<std::size_t> order;
    std::optional<std::size_t> runEnd;
    int runs = 0;  // locked legs must be one run in loop order (D-309)
    int highestLocked = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (check.legs[i].locked && !check.legs[(i + 1) % n].locked) {
            runEnd = i;
            ++runs;
        }
        if (check.legs[i].locked) highestLocked = std::max(highestLocked, std::stoi(check.legs[i].flightNumber));
    }
    const bool anyLocked = std::any_of(check.legs.begin(), check.legs.end(), [](const DraftLeg& l) { return l.locked; });
    if (!anyLocked) {
        for (std::size_t i = 0; i < n; ++i) order.push_back(i);
    } else if (runEnd) {
        for (std::size_t k = 1; k < n; ++k) {
            const std::size_t i = (*runEnd + k) % n;
            if (!check.legs[i].locked) order.push_back(i);
        }
    }
    const int first = existing && anyLocked ? existing->firstFlightNumber : draft.firstFlightNumber;
    // Above every locked number, not just the run's last: a start that wrapped past leg 1 leaves leg 1's low number
    // at the run's end, and numbering from it could reach a flown leg's.
    int previous = runEnd ? highestLocked : first - 1;
    std::string numberError;
    const std::int64_t journeyId = draft.journeyId.value_or(-1);
    for (const std::size_t i : order) {
        DraftLeg& leg = check.legs[i];
        if (!leg.known) break;
        // One leg at a time, so a message names the leg by its own number.
        std::vector<double> courses(i + 1, 0);
        courses[i] = leg.courseDeg;
        // From leg 1, assignFlightNumbers starts at `first`; after a locked run that wraps, leg 1 goes on from it.
        if (i == 0 && runEnd && previous >= kJourneyNumberMax) {
            check.refusals.push_back("Leg 1's flight number would pass 9999.");
            break;
        }
        const int from = i == 0 && runEnd ? previous + 1 : first;
        const auto numbers = assignFlightNumbers(from, draft.skip, courses, i, previous, &numberError);
        if (!numbers) {
            check.refusals.push_back(numberError);
            break;
        }
        previous = numbers->front();
        leg.flightNumber = std::to_string(previous);
    }
    for (std::size_t i = 0; i < n; ++i) {
        const DraftLeg& leg = check.legs[i];
        if (leg.locked || leg.flightNumber.empty()) continue;
        const std::string clash = numberClash(db, journeyId, static_cast<int>(i) + 1, leg.flightNumber);
        if (!clash.empty()) {
            check.refusals.push_back(clash);
            break;
        }
    }

    if (runs > 1) check.refusals.push_back("New legs can't go between flown legs: keep them one after another.");

    // Locked legs: each starts where it was flown (or planned) from.
    for (std::size_t i = 0; i < n; ++i) {
        if (!check.legs[i].locked) continue;
        const JourneyLegView& was = *lockedById.at(*draft.legs[i].legId);
        if (check.legs[i].originIcao == was.originIcao) continue;
        const std::string how = was.flightId ? "was flown" : "is planned";
        check.refusals.push_back(
            i == 0 ? std::format("Leg 1 {} from {}, so the journey must start there.", how, was.originIcao)
                   : std::format("Leg {} {} from {}, so leg {} must end there.", i + 1, how, was.originIcao, i));
    }
    return check;
}

std::string draftRefusal(const DraftCheck& check, const JourneyDraft& draft) {
    for (const DraftLeg& l : check.legs) {
        if (!l.known) {
            return std::format("{} isn't in the airport data.",
                               l.destinationName.empty() ? l.destinationIcao : l.originIcao);
        }
    }
    if (!check.rules.enoughLegs) return "A journey needs at least 4 legs.";
    if (!check.rules.closesLoop) return std::format("The last leg must end at {}.", draft.startIcao);
    if (!check.rules.firstNotConnecting) return "Leg 1 can't be connecting.";
    if (!check.rules.farEnough) {
        return std::format("A journey needs at least 2,000 nm; this one is {} nm.", nm(check.rules.totalNm));
    }
    return check.refusals.empty() ? "" : check.refusals.front();
}

}  // namespace blocktime
