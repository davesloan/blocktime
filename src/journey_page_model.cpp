// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_page_model.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <QDateTime>
#include <QGeoCoordinate>
#include <QLocale>
#include <QStringList>

#include "geo.h"
#include "header_text.h"
#include "journey_list_model.h"
#include "local_time.h"
#include "money.h"
#include "ship_name.h"
#include "track_bands.h"

namespace {

using blocktime::JourneyState;

QString text(const std::string& s) { return QString::fromStdString(s); }

QString nm(double distance) { return text(blocktime::formatNumber(static_cast<std::int64_t>(distance + 0.5))); }

QString hours(long long seconds) { return text(blocktime::durationText(std::chrono::seconds(seconds), false)); }

QString estimate(double blockHours) { return QStringLiteral("~") + hours(std::llround(blockHours * 60) * 60); }

// "+$8.2k", "−$1.1k", "$0".
QString signedMoney(blocktime::Cents cents) {
    QString s = text(blocktime::formatMoneyShort(cents));
    if (cents > 0) return QStringLiteral("+") + s;
    if (s.startsWith('-')) s[0] = QChar(0x2212);
    return s;
}

// A group of legs as the list shows them: a chain (its first leg and the connecting legs after it) or one leg.
struct Group {
    std::size_t first = 0, last = 0;  // leg indexes, inclusive
};

std::vector<Group> groupsOf(const blocktime::JourneyView& j) {
    std::vector<Group> out;
    for (std::size_t i = 0; i < j.legs.size(); ++i) {
        if (j.legs[i].connecting && !out.empty()) {
            out.back().last = i;
        } else {
            out.push_back({i, i});
        }
    }
    return out;
}

}  // namespace

JourneyPageModel::JourneyPageModel(Load load, Actions actions, QString airlineIcao, QObject* parent)
    : QObject(parent), load_(std::move(load)), actions_(std::move(actions)), airlineIcao_(std::move(airlineIcao)) {}

bool JourneyPageModel::open(qint64 journeyId) {
    auto facts = load_ ? load_(journeyId) : std::nullopt;
    if (!facts) return false;
    facts_ = std::move(facts);
    unfolded_ = false;
    choosing_ = confirmingDelete_ = choosingRotation_ = false;  // the last journey's open question isn't this one's
    message_.clear();
    build();
    const auto& j = facts_->journey;
    const bool onNext = j.nextLeg && (j.state == JourneyState::Flying || j.state == JourneyState::Paused);
    selectedRow_ = onNext ? std::max(0, rowOfLeg(*j.nextLeg)) : 0;
    emit changed();
    return true;
}

void JourneyPageModel::reload() {
    if (!facts_) return;
    const auto leg = selectedLeg();
    const bool whole = selectedRow_ == 0;
    auto facts = load_ ? load_(facts_->journey.id) : std::nullopt;
    if (!facts) {
        facts_.reset();
        rows_.clear();
        selectedRow_ = 0;
        emit changed();
        return;
    }
    facts_ = std::move(facts);
    choosing_ = confirmingDelete_ = choosingRotation_ = false;
    build();
    selectedRow_ = 0;
    if (!whole && leg && *leg < facts_->journey.legs.size()) selectedRow_ = std::max(0, rowOfLeg(*leg));
    emit changed();
}

void JourneyPageModel::select(int row) {
    if (row < 0 || row >= rows_.size() || row == selectedRow_) return;
    const QString kind = rows_[row].toMap()["kind"].toString();
    if (kind == QStringLiteral("fold")) {
        unfold();
        return;
    }
    if (kind == QStringLiteral("chain")) return;
    selectedRow_ = row;
    emit changed();
}

void JourneyPageModel::unfold() {
    if (unfolded_ || !facts_) return;
    const auto leg = selectedLeg();
    unfolded_ = true;
    build();
    selectedRow_ = leg ? std::max(0, rowOfLeg(*leg)) : 0;
    emit changed();
}

qint64 JourneyPageModel::journeyId() const { return facts_ ? facts_->journey.id : 0; }
QString JourneyPageModel::name() const { return facts_ ? text(facts_->journey.name) : QString(); }
QString JourneyPageModel::startIcao() const { return facts_ ? text(facts_->journey.startIcao) : QString(); }
QString JourneyPageModel::startCity() const { return facts_ ? text(facts_->journey.startCity) : QString(); }

QString JourneyPageModel::journeyState() const {
    return facts_ ? JourneyListModel::stateName(facts_->journey.state) : QString();
}

QString JourneyPageModel::pillText() const {
    return facts_ ? JourneyListModel::pillText(facts_->journey) : QString();
}

QString JourneyPageModel::layoutText() const {
    if (!facts_) return {};
    const QString layout = text(facts_->journey.layoutName);
    if (facts_->role == "freighter") return layout + QStringLiteral(" · full cargo");
    if (facts_->role == "executive") return layout + QStringLiteral(" · %1 seats, VIP").arg(facts_->seatsInstalled);
    return layout + QStringLiteral(" · %1 seats, always full").arg(facts_->seatsInstalled);
}

QString JourneyPageModel::legsText() const {
    if (!facts_) return {};
    return QStringLiteral("%1 / %2").arg(facts_->journey.legsFlown()).arg(facts_->journey.legs.size());
}

QString JourneyPageModel::blockText() const {
    long long s = 0;
    if (facts_) {
        for (const auto& f : facts_->flown) s += f ? f->measured.blockS : 0;
    }
    return hours(s);
}

namespace {

blocktime::Cents flownTotal(const std::optional<blocktime::JourneyPageFacts>& facts) {
    blocktime::Cents total = 0;
    if (facts) {
        for (const auto& f : facts->flown) total += f ? f->flight.totalCents : 0;
    }
    return total;
}

}  // namespace

QString JourneyPageModel::profitText() const { return text(blocktime::formatMoneyShort(flownTotal(facts_))); }

bool JourneyPageModel::profitNegative() const { return flownTotal(facts_) < 0; }

void JourneyPageModel::build() {
    rows_.clear();
    if (!facts_) return;
    const blocktime::JourneyView& j = facts_->journey;
    const std::vector<Group> groups = groupsOf(j);
    const auto flown = [&](const Group& g) {
        for (std::size_t i = g.first; i <= g.last; ++i) {
            if (!j.legs[i].flightId) return false;
        }
        return true;
    };

    // The fold (D-314): the run of all-flown groups right before the next leg's group, in leg order, folds all but its
    // last 2 groups into one row when it has more than 3. Planned and complete journeys don't fold.
    std::size_t foldEnd = 0;  // groups [0, foldEnd) are folded away, with the fold row in their place
    std::size_t foldStart = 0;
    const bool active = j.state == JourneyState::Flying || j.state == JourneyState::Paused;
    if (!unfolded_ && active && j.nextLeg) {
        std::size_t next = 0;
        while (next < groups.size() && groups[next].last < *j.nextLeg) ++next;
        std::size_t start = next;
        while (start > 0 && flown(groups[start - 1])) --start;
        if (next - start > 3) {
            foldStart = start;
            foldEnd = next - 2;
        }
    }

    rows_ << QVariantMap{{QStringLiteral("kind"), QStringLiteral("whole")}};
    for (std::size_t g = 0; g < groups.size(); ++g) {
        if (foldEnd > 0 && g >= foldStart && g < foldEnd) {
            if (g == foldStart) {
                rows_ << QVariantMap{{QStringLiteral("kind"), QStringLiteral("fold")},
                                     {QStringLiteral("text"),
                                      QStringLiteral("▸ Legs %1–%2 flown · show")
                                          .arg(j.legs[groups[foldStart].first].seq)
                                          .arg(j.legs[groups[foldEnd - 1].last].seq)}};
            }
            continue;
        }
        const Group& group = groups[g];
        const bool chain = group.last > group.first;
        // The legs a hover over this group's rows lights up on the whole journey's map (D-320).
        QVariantList groupLegs;
        for (std::size_t i = group.first; i <= group.last; ++i) groupLegs << static_cast<int>(i);
        if (chain) {
            QStringList via;
            for (std::size_t i = group.first; i < group.last; ++i) via << text(j.legs[i].destinationIcao);
            rows_ << QVariantMap{{QStringLiteral("kind"), QStringLiteral("chain")},
                                 {QStringLiteral("text"), QStringLiteral("CONNECTING · %1 → %2 via %3")
                                                              .arg(text(j.legs[group.first].originIcao),
                                                                   text(j.legs[group.last].destinationIcao),
                                                                   via.join(QStringLiteral(", ")))},
                                 {QStringLiteral("group"), groupLegs}};
        }
        for (std::size_t i = group.first; i <= group.last; ++i) {
            const blocktime::JourneyLegView& leg = j.legs[i];
            QVariantMap r{{QStringLiteral("kind"), QStringLiteral("leg")},
                          {QStringLiteral("leg"), static_cast<int>(i)},
                          {QStringLiteral("seq"), leg.seq},
                          {QStringLiteral("route"), QStringLiteral("%1 → %2").arg(text(leg.originIcao),
                                                                                    text(leg.destinationIcao))},
                          {QStringLiteral("connecting"), leg.connecting},
                          {QStringLiteral("inChain"), chain},
                          {QStringLiteral("group"), groupLegs}};
            const QString distance = nm(leg.distanceNm) + QStringLiteral(" nm");
            if (leg.flightId) {
                const auto& f = facts_->flown[i];
                r[QStringLiteral("state")] = QStringLiteral("flown");
                r[QStringLiteral("sub")] = QStringLiteral("Flown · %1 · %2").arg(hours(f ? f->measured.blockS : 0),
                                                                                  distance);
                const blocktime::Cents total = f ? f->flight.totalCents : 0;
                r[QStringLiteral("money")] = signedMoney(total);
                r[QStringLiteral("moneyNegative")] = total < 0;
                r[QStringLiteral("ships")] = QVariantList();
            } else {
                const auto& t = facts_->toFly[i];
                const QString block = estimate(t ? t->estimatedBlockHours : 0);
                const bool next = j.nextLeg == i;
                r[QStringLiteral("state")] = next ? QStringLiteral("next") : QStringLiteral("todo");
                if (leg.planned) {
                    r[QStringLiteral("sub")] = QStringLiteral("Planned · %1 · %2").arg(block, distance);
                } else if (next && active) {
                    r[QStringLiteral("sub")] = QStringLiteral("Next · %1 · %2").arg(block, distance);
                } else {
                    r[QStringLiteral("sub")] = QStringLiteral("%1 · %2").arg(block, distance);
                }
                r[QStringLiteral("money")] = QString();
                r[QStringLiteral("moneyNegative")] = false;
                r[QStringLiteral("ships")] = legShips(i);
            }
            rows_ << r;
        }
    }
}

int JourneyPageModel::rowOfLeg(std::size_t leg) const {
    for (qsizetype r = 0; r < rows_.size(); ++r) {
        const QVariantMap m = rows_[r].toMap();
        if (m[QStringLiteral("kind")].toString() == QStringLiteral("leg") && m[QStringLiteral("leg")].toInt() == static_cast<int>(leg)) {
            return static_cast<int>(r);
        }
    }
    return -1;
}

// The ships parked at a leg to fly's origin (D-317): delivered ships of the layout in the fleet, either idle (on no
// journey, no planned flight) or the journey's own; a connecting leg lists only its own ship, except a paused
// journey's next leg, where any idle ship can resume. Clickable: planned, a leg starting a chain, idle ships; paused,
// the next leg, idle ships; flying, the next leg (or a chain start it can still start on), its own ship, while that
// leg isn't planned.
QVariantList JourneyPageModel::legShips(std::size_t i) const {
    QVariantList out;
    if (!facts_ || i >= facts_->journey.legs.size()) return out;
    const blocktime::JourneyView& j = facts_->journey;
    const blocktime::JourneyLegView& leg = j.legs[i];
    if (leg.flightId || j.state == JourneyState::Complete) return out;
    const bool next = j.nextLeg == i;
    for (const blocktime::LayoutShip& s : facts_->layoutShips) {
        if (s.awaitingDelivery || s.airportIcao != leg.originIcao) continue;
        const bool own = j.airplaneId == s.airplaneId;
        const bool idle = s.journeyName.empty() && !s.plannedFlight;
        if (!own && !idle) continue;
        if (leg.connecting && !own && !(j.state == JourneyState::Paused && next)) continue;
        bool clickable = false;
        switch (j.state) {
            case JourneyState::Planned: clickable = idle && !leg.connecting; break;
            case JourneyState::Paused: clickable = idle && next; break;
            // Or a chain start where it is while nothing is flown or planned: started on a clicked leg, the form
            // closed without dispatching (D-317).
            case JourneyState::Flying:
                clickable = own && ((next && !leg.planned) || blocktime::canStartAtLeg(j, i, s.airportIcao));
                break;
            case JourneyState::Complete: break;
        }
        out << QVariantMap{{QStringLiteral("airplaneId"), static_cast<qint64>(s.airplaneId)},
                           {QStringLiteral("text"), text(s.label)},
                           {QStringLiteral("clickable"), clickable}};
    }
    return out;
}

namespace {

QVariantList coordinates(const std::vector<blocktime::LatLon>& points) {
    QVariantList out;
    for (const blocktime::LatLon& p : points) out << QVariant::fromValue(QGeoCoordinate(p.lat, p.lon));
    return out;
}

// A flown leg's stored track in altitude bands, as Flights' map draws it (D-263, D-327): [{band, path}].
QVariantList altitudeRunsOf(const std::vector<blocktime::TrackPoint>& track) {
    QVariantList out;
    for (const blocktime::TrackRun& run : blocktime::altitudeRuns(track)) {
        QVariantList path;
        path.reserve(static_cast<qsizetype>(run.points.size()));
        for (const auto& p : run.points) path << QVariant::fromValue(QGeoCoordinate(p.lat, p.lon));
        const std::string_view band = blocktime::bandName(run.band);
        out << QVariantMap{{QStringLiteral("band"), QString::fromUtf8(band.data(), static_cast<qsizetype>(band.size()))},
                           {QStringLiteral("path"), path}};
    }
    return out;
}

}  // namespace

// Every leg (the whole journey) or one leg to fly, as RouteMap draws them on the tiles (D-317).
QVariantList JourneyPageModel::routeLegs(std::optional<std::size_t> onlyLeg) const {
    QVariantList out;
    if (!facts_) return out;
    const blocktime::JourneyView& j = facts_->journey;
    const double dotSpacing = onlyLeg ? j.legs[*onlyLeg].distanceNm / 40 : j.totalNm() / 300;
    for (std::size_t i = 0; i < j.legs.size(); ++i) {
        if (onlyLeg && i != *onlyLeg) continue;
        const blocktime::JourneyLegView& l = j.legs[i];
        QVariantList line, dots, runs;
        if (l.flightId) {
            const int segments = std::max(1, static_cast<int>(std::ceil(l.distanceNm / 50)));
            line = coordinates(blocktime::greatCirclePoints(l.originLat, l.originLon, l.destLat, l.destLon, segments));
            if (i < facts_->flown.size() && facts_->flown[i] && facts_->flown[i]->track.size() >= 2)
                runs = altitudeRunsOf(facts_->flown[i]->track);
        } else {
            const int segments = dotSpacing > 0 ? std::max(1, static_cast<int>(std::lround(l.distanceNm / dotSpacing))) : 1;
            dots = coordinates(blocktime::greatCirclePoints(l.originLat, l.originLon, l.destLat, l.destLon, segments));
        }
        out << QVariantMap{{QStringLiteral("leg"), static_cast<int>(i)},
                           {QStringLiteral("line"), line},
                           {QStringLiteral("dots"), dots},
                           {QStringLiteral("runs"), runs}};
    }
    return out;
}

std::optional<std::size_t> JourneyPageModel::selectedLeg() const {
    if (selectedRow_ <= 0 || selectedRow_ >= rows_.size()) return std::nullopt;
    const QVariantMap m = rows_[selectedRow_].toMap();
    if (m[QStringLiteral("kind")].toString() != QStringLiteral("leg")) return std::nullopt;
    return static_cast<std::size_t>(m[QStringLiteral("leg")].toInt());
}


namespace {

QVariantMap kv(const QString& k, const QString& v) { return {{QStringLiteral("k"), k}, {QStringLiteral("v"), v}}; }

QString minutesText(double minutes) { return QStringLiteral("%1 min").arg(std::llround(minutes)); }

QString pounds(int lb) { return text(blocktime::formatNumber(lb)) + QStringLiteral(" lb"); }

// "$32,780", "−$8,705".
QString money(blocktime::Cents cents) {
    QString s = text(blocktime::formatMoneyFull(cents));
    if (s.startsWith('-')) s[0] = QChar(0x2212);
    return s;
}

QString cabinName(const std::string& cabinClass) {
    if (cabinClass == "first") return QStringLiteral("First");
    if (cabinClass == "business") return QStringLiteral("Business");
    if (cabinClass == "economy") return QStringLiteral("Economy");
    return text(cabinClass);
}

bool endsWith(const std::string& s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// The money lines grouped as the page shows them (D-314): fares, cargo, any other income by its label, fuel, then
// "Crew, fees, lease" for every other cost, and the total last in bold.
QVariantList moneyGroups(const std::vector<blocktime::MoneyLine>& income, const std::vector<blocktime::MoneyLine>& costs,
                         int passengers, int cargoLb, blocktime::Cents total, const QString& totalLabel) {
    QVariantList out;
    const auto add = [&](const QString& k, blocktime::Cents cents, bool bold = false) {
        out << QVariantMap{{QStringLiteral("k"), k},
                           {QStringLiteral("v"), money(cents)},
                           {QStringLiteral("negative"), cents < 0},
                           {QStringLiteral("bold"), bold}};
    };
    blocktime::Cents fares = 0, cargo = 0, fuel = 0, other = 0;
    bool hasFares = false, hasCargo = false, hasFuel = false, hasOther = false;
    std::vector<std::pair<QString, blocktime::Cents>> otherIncome;
    for (const blocktime::MoneyLine& l : income) {
        if (endsWith(l.category, "_fares")) {
            fares += l.cents;
            hasFares = true;
        } else if (l.category == "cargo") {
            cargo += l.cents;
            hasCargo = true;
        } else {
            otherIncome.emplace_back(text(l.label), l.cents);
        }
    }
    for (const blocktime::MoneyLine& l : costs) {
        if (l.category == "fuel") {
            fuel += l.cents;
            hasFuel = true;
        } else {
            other += l.cents;
            hasOther = true;
        }
    }
    if (hasFares) add(QStringLiteral("Fares (%1 passengers)").arg(passengers), fares);
    if (hasCargo) add(QStringLiteral("Cargo ") + pounds(cargoLb), cargo);
    for (const auto& [label, cents] : otherIncome) add(label, cents);
    if (hasFuel) add(QStringLiteral("Fuel"), fuel);
    if (hasOther) add(QStringLiteral("Crew, fees, lease"), other);
    add(totalLabel, total, true);
    return out;
}

}  // namespace

QVariantMap JourneyPageModel::detail() const {
    if (!facts_) return {};
    const blocktime::JourneyView& j = facts_->journey;
    const auto legIndex = selectedLeg();
    if (!legIndex) {
        double flownNm = 0;
        for (const blocktime::JourneyLegView& l : j.legs) flownNm += l.flightId ? l.distanceNm : 0;
        const QString progress =
            j.state == JourneyState::Planned
                ? QStringLiteral("%1 legs · %2 nm").arg(j.legs.size()).arg(nm(j.totalNm()))
                : QStringLiteral("%1 of %2 legs · %3 of %4 nm")
                      .arg(j.legsFlown())
                      .arg(j.legs.size())
                      .arg(nm(flownNm), nm(j.totalNm()));
        return {{QStringLiteral("kind"), QStringLiteral("whole")},
                {QStringLiteral("mapLegs"), JourneyListModel::mapLegs(j)},
                {QStringLiteral("progress"), progress},
                {QStringLiteral("where"), JourneyListModel::whereText(j)},
                {QStringLiteral("routeLegs"), routeLegs(std::nullopt)}};
    }
    const std::size_t i = *legIndex;
    const std::size_t n = j.legs.size();
    const blocktime::JourneyLegView& leg = j.legs[i];
    const QString title = QStringLiteral("%1 → %2").arg(text(leg.originCity), text(leg.destinationCity));
    const QString number =
        airlineIcao_.isEmpty() ? text(leg.flightNumber) : airlineIcao_ + QStringLiteral(" ") + text(leg.flightNumber);
    QString sub = QStringLiteral("%1 · %2 → %3 · %4 nm")
                      .arg(number, text(leg.originIcao), text(leg.destinationIcao), nm(leg.distanceNm));
    const QString of = QStringLiteral("LEG %1 OF %2").arg(leg.seq).arg(n);

    if (leg.flightId && facts_->flown[i]) {
        const blocktime::FlownLeg& f = *facts_->flown[i];
        const blocktime::LegMeasurement& m = f.measured;
        if (f.plan && f.plan->cruiseAltitudeFt > 0) sub += QStringLiteral(" · FL%1").arg(f.plan->cruiseAltitudeFt / 100);
        const QString from = text(f.flight.originParking), to = text(f.flight.arrivalParking);
        if (!from.isEmpty() && !to.isEmpty()) {
            sub += QStringLiteral(" · %1 → %2").arg(from, to);
        } else if (!from.isEmpty()) {
            sub += QStringLiteral(" · from ") + from;
        } else if (!to.isEmpty()) {
            sub += QStringLiteral(" · to ") + to;
        }
        QString eyebrow = of + QStringLiteral(" · FLOWN");
        const QDateTime in = QDateTime::fromString(text(f.flight.blockInAt), Qt::ISODate);
        if (in.isValid()) eyebrow += QStringLiteral(" ") + QLocale::c().toString(in.toLocalTime().date(), "d MMM").toUpper();
        eyebrow += QStringLiteral(" · ") + text(f.shipLabel).toUpper();

        QVariantList times{kv(QStringLiteral("Block"), hours(m.blockS)),
                           kv(QStringLiteral("Taxi out / in"),
                              QStringLiteral("%1 / %2 min").arg(std::llround(m.taxiOutS / 60.0)).arg(std::llround(m.taxiInS / 60.0))),
                           kv(QStringLiteral("Airborne"), hours(m.airborneS)),
                           kv(QStringLiteral("Fuel used"), pounds(m.fuelUsedLb))};
        QVariantList ground;
        const auto service = [&](const QString& k, const blocktime::ServiceMinutes& s) {
            QVariantMap e = kv(k, minutesText(s.minutes));
            e[QStringLiteral("estimated")] = s.estimated;
            ground << e;
        };
        if (!leg.connecting) {
            service(QStringLiteral("Deboarding (leg %1)").arg(j.legs[(i + n - 1) % n].seq), m.deboardingBefore);
        }
        service(QStringLiteral("Catering"), m.catering);
        service(QStringLiteral("Refuelling"), m.refuelling);
        if (!leg.connecting) service(QStringLiteral("Boarding"), m.boarding);
        return {{QStringLiteral("kind"), QStringLiteral("flown")},
                {QStringLiteral("eyebrow"), eyebrow},
                {QStringLiteral("title"), title},
                {QStringLiteral("sub"), sub},
                {QStringLiteral("logFlightId"), text(f.flight.logFlightId)},
                {QStringLiteral("times"), times},
                {QStringLiteral("ground"), ground},
                {QStringLiteral("money"), moneyGroups(f.flight.income, f.flight.costs, m.passengers, m.cargoLb,
                                                      f.flight.totalCents, QStringLiteral("Profit"))}};
    }

    const bool active = j.state == JourneyState::Flying || j.state == JourneyState::Paused;
    const QString eyebrow = of + (leg.planned                     ? QStringLiteral(" · PLANNED")
                                  : active && j.nextLeg == i      ? QStringLiteral(" · NEXT")
                                                                  : QStringLiteral(" · TO FLY"));
    QVariantMap d{{QStringLiteral("kind"), QStringLiteral("toFly")},
                  {QStringLiteral("eyebrow"), eyebrow},
                  {QStringLiteral("title"), title},
                  {QStringLiteral("sub"), sub},
                  {QStringLiteral("ground"),
                   leg.connecting ? QStringLiteral("Connecting stop: catering and refuelling only")
                                  : QStringLiteral("Full turnaround before it: deboarding, catering, refuelling, boarding")}};
    QVariantList load, moneyList;
    QString loadNote, block, moneyNote;
    bool carried = false;
    if (const auto& t = facts_->toFly[i]) {
        int passengers = 0;
        for (const blocktime::CabinLoad& c : t->loads.cabins) {
            if (c.passengers <= 0) continue;
            passengers += c.passengers;
            load << kv(cabinName(c.cabinClass), QStringLiteral("%1 passengers").arg(c.passengers));
        }
        if (t->loads.cargoLb > 0) load << kv(QStringLiteral("Cargo"), pounds(t->loads.cargoLb));
        if (t->carriedFromLeg && *t->carriedFromLeg < n) {
            const blocktime::JourneyLegView& from = j.legs[*t->carriedFromLeg];
            carried = t->carriedAsFlown;
            loadNote = QStringLiteral("Carried from %1: leg %2's %3")
                           .arg(text(from.originIcao))
                           .arg(from.seq)
                           .arg(t->carriedAsFlown ? QStringLiteral("load as flown") : QStringLiteral("full load"));
        }
        block = estimate(t->estimatedBlockHours);
        if (t->money) {
            moneyList = moneyGroups(t->money->income, t->money->costs, passengers, t->loads.cargoLb,
                                    t->money->totalCents,
                                    t->money->fuelIncluded ? QStringLiteral("Profit") : QStringLiteral("Profit before fuel"));
            if (!t->money->fuelIncluded) moneyNote = QStringLiteral("Fuel: once SimBrief plans it");
        } else {
            moneyNote = QStringLiteral("Add the layout's SimBrief profile to see the money.");
        }
    }
    d[QStringLiteral("loadHeading")] = carried ? QStringLiteral("Load, carried") : QStringLiteral("Load, always full");
    d[QStringLiteral("moneyHeading")] = carried ? QStringLiteral("Money at this load") : QStringLiteral("Money at full load");
    d[QStringLiteral("load")] = load;
    d[QStringLiteral("loadNote")] = loadNote;
    d[QStringLiteral("block")] = block;
    d[QStringLiteral("money")] = moneyList;
    d[QStringLiteral("moneyNote")] = moneyNote;
    const QVariantList ships = legShips(i);
    d[QStringLiteral("leg")] = static_cast<int>(i);
    d[QStringLiteral("ships")] = ships;
    d[QStringLiteral("shipsText")] =
        ships.isEmpty() ? QString() : QStringLiteral("Parked at %1:").arg(text(leg.originIcao));
    d[QStringLiteral("routeLegs")] = routeLegs(i);
    return d;
}

qint64 JourneyPageModel::airplaneId() const { return facts_ ? facts_->journey.airplaneId.value_or(0) : 0; }

namespace {

bool nextLegPlanned(const blocktime::JourneyView& j) { return j.nextLeg && j.legs[*j.nextLeg].planned; }

}  // namespace

bool JourneyPageModel::canEdit() const { return facts_ && facts_->journey.state != JourneyState::Complete; }

// A rotation's ships must leave first, and its background legs' history needs the journey (deleteJourney refuses).
bool JourneyPageModel::canDelete() const {
    return facts_ && !nextLegPlanned(facts_->journey) && facts_->history.empty() &&
           !(facts_->rotation && !facts_->rotation->ships.empty());
}

bool JourneyPageModel::canPause() const {
    return facts_ && facts_->journey.state == JourneyState::Flying && !nextLegPlanned(facts_->journey);
}

QString JourneyPageModel::mainAction() const {
    if (!facts_) return {};
    switch (facts_->journey.state) {
        case JourneyState::Planned: return QStringLiteral("start");
        case JourneyState::Flying:
            return nextLegPlanned(facts_->journey) ? QStringLiteral("yourFlight") : QStringLiteral("continue");
        case JourneyState::Paused: return QStringLiteral("resume");
        case JourneyState::Complete: return {};
    }
    return {};
}

QString JourneyPageModel::mainText() const {
    const QString a = mainAction();
    if (a == QStringLiteral("start")) return QStringLiteral("Start");
    if (a == QStringLiteral("continue")) return QStringLiteral("Continue Journey");
    if (a == QStringLiteral("yourFlight")) return QStringLiteral("Your flight");
    if (a == QStringLiteral("resume")) return QStringLiteral("Resume");
    return {};
}

QVariantList JourneyPageModel::shipChoices() const {
    QVariantList out;
    if (!facts_) return out;
    for (const blocktime::LayoutShip& s : facts_->canFly) {
        out << QVariantMap{{QStringLiteral("airplaneId"), static_cast<qint64>(s.airplaneId)},
                           {QStringLiteral("text"), QStringLiteral("%1 at %2").arg(text(s.label), text(s.airportIcao))}};
    }
    return out;
}

QString JourneyPageModel::noShipText() const {
    if (!facts_ || !facts_->canFly.empty()) return {};
    const blocktime::JourneyView& j = facts_->journey;
    const QString layout = text(j.layoutName);
    if (facts_->layoutShips.empty()) return QStringLiteral("No %1 in the fleet: lease one on Fleet.").arg(layout);
    QStringList why;
    for (const blocktime::LayoutShip& s : facts_->layoutShips) {
        const QString label = text(s.label);
        if (s.awaitingDelivery) {
            why << label + QStringLiteral(" is awaiting delivery");
        } else if (!s.journeyName.empty()) {
            why << label + QStringLiteral(" is on ") + text(s.journeyName);
        } else if (s.plannedFlight) {
            why << label + QStringLiteral(" has a planned flight");
        } else {
            why << label + QStringLiteral(" is at ") + text(s.airportIcao);
        }
    }
    const QString can = j.state == JourneyState::Paused && j.nextLeg
                            ? QStringLiteral("can resume it at %1").arg(text(j.legs[*j.nextLeg].originIcao))
                            : QStringLiteral("can start it here");
    return QStringLiteral("No %1 %2: %3.").arg(layout, can, why.join(QStringLiteral(", ")));
}

QString JourneyPageModel::choiceText() const {
    if (!facts_) return {};
    if (facts_->canFly.empty()) return noShipText();
    return facts_->journey.state == JourneyState::Paused ? QStringLiteral("Resume with:") : QStringLiteral("Start with:");
}

QString JourneyPageModel::deleteQuestion() const { return facts_ ? QStringLiteral("Delete %1?").arg(name()) : QString(); }

QString JourneyPageModel::deleteText() const {
    if (!facts_) return {};
    const blocktime::JourneyView& j = facts_->journey;
    const int flown = j.legsFlown();
    QString out = flown == 0   ? QStringLiteral("Nothing has been flown.")
                  : flown == 1 ? QStringLiteral("Its 1 flown leg stays in Flights and Money.")
                               : QStringLiteral("Its %1 flown legs stay in Flights and Money.").arg(flown);
    if (j.airplaneId) {
        for (const blocktime::LayoutShip& s : facts_->layoutShips) {
            if (s.airplaneId == *j.airplaneId) {
                out += QStringLiteral(" %1 stays parked at %2.").arg(text(s.label), text(s.airportIcao));
            }
        }
    }
    return out;
}

void JourneyPageModel::selectLeg(int legIndex) {
    if (!facts_ || legIndex < 0 || static_cast<std::size_t>(legIndex) >= facts_->journey.legs.size()) return;
    int row = rowOfLeg(static_cast<std::size_t>(legIndex));
    if (row < 0) {
        unfolded_ = true;
        build();
        row = rowOfLeg(static_cast<std::size_t>(legIndex));
    }
    selectedRow_ = std::max(0, row);
    emit changed();
}

void JourneyPageModel::chooseShip() {
    message_.clear();
    confirmingDelete_ = false;
    choosing_ = true;
    emit changed();
}

void JourneyPageModel::cancelChoice() {
    choosing_ = false;
    emit changed();
}

bool JourneyPageModel::pickShip(qint64 airplaneId) {
    if (!facts_) return false;
    message_.clear();
    const bool paused = facts_->journey.state == JourneyState::Paused;
    const auto& act = paused ? actions_.resume : actions_.start;
    std::string error;
    if (!act || !act(facts_->journey.id, airplaneId, &error)) {
        message_ = text(error);
        emit changed();
        return false;
    }
    choosing_ = false;
    reload();
    emit journeyChanged();
    return true;
}

bool JourneyPageModel::pause() {
    if (!facts_) return false;
    message_.clear();
    std::string error;
    if (!actions_.pause || !actions_.pause(facts_->journey.id, &error)) {
        message_ = text(error);
        emit changed();
        return false;
    }
    reload();
    emit journeyChanged();
    return true;
}

bool JourneyPageModel::flyLeg(int legIndex, qint64 airplaneId) {
    if (!facts_ || legIndex < 0 || static_cast<std::size_t>(legIndex) >= facts_->journey.legs.size()) return false;
    message_.clear();
    const blocktime::JourneyView& j = facts_->journey;
    const blocktime::JourneyLegView& leg = j.legs[static_cast<std::size_t>(legIndex)];
    bool clickable = false;
    for (const QVariant& v : legShips(static_cast<std::size_t>(legIndex))) {
        const QVariantMap s = v.toMap();
        if (s[QStringLiteral("airplaneId")].toLongLong() == airplaneId) clickable = s[QStringLiteral("clickable")].toBool();
    }
    if (!clickable) {
        message_ = leg.planned ? QStringLiteral("Leg %1 is planned: open Your flight.").arg(leg.seq)
                               : QStringLiteral("%1 can't fly leg %2 now.").arg(text(blocktime::shipLabel(airplaneId))).arg(leg.seq);
        emit changed();
        return false;
    }
    // The form can't open while another flight is planned: refuse before starting or resuming anything.
    if (const std::string planned = actions_.plannedFlight ? actions_.plannedFlight() : std::string(); !planned.empty()) {
        message_ = QStringLiteral("Flight %1 is already planned: cancel it before flying a leg.").arg(text(planned));
        emit changed();
        return false;
    }
    const std::int64_t journeyId = j.id;
    const JourneyState state = j.state;
    if (state == JourneyState::Planned || state == JourneyState::Paused) {
        const auto& act = state == JourneyState::Paused ? actions_.resume : actions_.start;
        std::string error;
        if (!act || !act(journeyId, airplaneId, &error)) {
            message_ = text(error);
            emit changed();
            return false;
        }
        choosing_ = false;
        reload();
        emit journeyChanged();
    }
    emit flyRequested(airplaneId, legIndex);
    return true;
}

void JourneyPageModel::askDelete() {
    message_.clear();
    choosing_ = false;
    confirmingDelete_ = true;
    emit changed();
}

void JourneyPageModel::cancelDelete() {
    confirmingDelete_ = false;
    emit changed();
}

bool JourneyPageModel::confirmDelete() {
    if (!facts_) return false;
    message_.clear();
    std::string error;
    if (!actions_.remove || !actions_.remove(facts_->journey.id, &error)) {
        message_ = text(error);
        confirmingDelete_ = false;
        emit changed();
        return false;
    }
    confirmingDelete_ = false;
    emit changed();
    emit journeyChanged();
    emit deleted();
    return true;
}

// --- The rotation (milestone 21, D-328, D-338) -----------------------------------------------------------------------

namespace {

// "+$2,940", "−$500", "$0".
QString signedMoneyFull(blocktime::Cents cents) {
    QString s = text(blocktime::formatMoneyFull(cents));
    if (cents > 0) return QStringLiteral("+") + s;
    if (s.startsWith('-')) s[0] = QChar(0x2212);
    return s;
}

// "2026-12-04" → "Fri 4 Dec".
QString dayText(const std::string& isoDate) {
    const auto d = blocktime::parseDate(isoDate);
    if (!d) return text(isoDate);
    static const char* const kDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                          "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::chrono::weekday w{std::chrono::sys_days{*d}};
    return QStringLiteral("%1 %2 %3")
        .arg(QLatin1String(kDays[w.c_encoding()]))
        .arg(static_cast<unsigned>(d->day()))
        .arg(QLatin1String(kMonths[static_cast<unsigned>(d->month()) - 1]));
}

QString plural(std::size_t n, const char* one, const char* many) {
    return QStringLiteral("%1 %2").arg(n).arg(QLatin1String(n == 1 ? one : many));
}

}  // namespace

QVariantMap JourneyPageModel::rotation() const {
    if (!facts_ || !facts_->rotation) return {{QStringLiteral("shown"), false}};
    const blocktime::RotationView& r = *facts_->rotation;
    QVariantList ships;
    for (const blocktime::RotationShip& s : r.ships) {
        using S = blocktime::RotationShipState;
        const QString state = s.state == S::Active ? QStringLiteral("active")
                              : s.state == S::Paused ? QStringLiteral("paused")
                                                     : QStringLiteral("removing");
        const QString doing = s.state == S::Active ? QStringLiteral("Flying")
                              : s.state == S::Paused ? QStringLiteral("Paused")
                                                     : QStringLiteral("Leaving after this leg");
        ships << QVariantMap{{QStringLiteral("airplaneId"), static_cast<qint64>(s.airplaneId)},
                             {QStringLiteral("text"),
                              QStringLiteral("%1 \u00b7 %2 \u00b7 at %3").arg(text(s.label), doing, text(s.airportIcao))},
                             {QStringLiteral("state"), state},
                             {QStringLiteral("canPause"), s.state == S::Active},
                             {QStringLiteral("canResume"), s.state == S::Paused},
                             {QStringLiteral("canRemove"), s.state != S::Removing}};
    }
    QVariantList choices;
    for (const blocktime::LayoutShip& s : facts_->canJoin) {
        choices << QVariantMap{{QStringLiteral("airplaneId"), static_cast<qint64>(s.airplaneId)},
                               {QStringLiteral("text"), QStringLiteral("%1 at %2").arg(text(s.label), text(s.airportIcao))}};
    }
    QVariantList days;
    constexpr std::size_t kDaysShown = 14;  // two weeks: months of legs would make the page heavy (Money keeps all)
    for (std::size_t i = 0; i < std::min(facts_->history.size(), kDaysShown); ++i) {
        const blocktime::HistoryDay& d = facts_->history[i];
        QVariantList legs;
        for (const blocktime::HistoryLeg& l : d.legs) {
            QString sub = QStringLiteral("%1 \u00b7 %2\u2013%3")
                              .arg(text(l.shipLabel), text(blocktime::localClock(l.blockOut)),
                                   text(blocktime::localClock(l.blockIn)));
            const auto scheduled = blocktime::parseInstant(l.scheduledIn), parked = blocktime::parseInstant(l.blockIn);
            if (!l.onTime && scheduled && parked) {
                sub += QStringLiteral(" \u00b7 %1 min late")
                           .arg(std::chrono::duration_cast<std::chrono::minutes>(*parked - *scheduled).count());
            }
            legs << QVariantMap{{QStringLiteral("text"), QStringLiteral("%1 %2 %3\u2013%4")
                                                              .arg(airlineIcao_, text(l.flightNumber),
                                                                   text(l.originIcao), text(l.destinationIcao))},
                                {QStringLiteral("sub"), sub},
                                {QStringLiteral("money"), signedMoneyFull(l.netCents)},
                                {QStringLiteral("negative"), l.netCents < 0},
                                {QStringLiteral("late"), !l.onTime}};
        }
        days << QVariantMap{{QStringLiteral("text"), dayText(d.date)},
                            {QStringLiteral("sub"), QStringLiteral("%1 \u00b7 %2 on time")
                                                        .arg(plural(d.legs.size(), "leg", "legs"))
                                                        .arg(d.onTime)},
                            {QStringLiteral("money"), signedMoneyFull(d.netCents)},
                            {QStringLiteral("negative"), d.netCents < 0},
                            {QStringLiteral("legs"), legs}};
    }
    const int count = static_cast<int>(r.ships.size());
    return {{QStringLiteral("shown"), true},
            {QStringLiteral("problem"), rotationProblem_},
            {QStringLiteral("canAssign"), count < r.maxShips},
            {QStringLiteral("assignText"), QStringLiteral("Assign ship")},
            {QStringLiteral("choosing"), choosingRotation_},
            {QStringLiteral("choices"), choices},
            {QStringLiteral("noChoiceText"),
             choices.isEmpty() ? QStringLiteral("No free %1 is parked where one of its legs starts.")
                                     .arg(text(facts_->journey.layoutName))
                               : QString()},
            {QStringLiteral("offersBellyCargo"), r.offersBellyCargo},
            {QStringLiteral("bellyCargo"), r.bellyCargo},
            {QStringLiteral("shipsText"), QStringLiteral("%1 of %2 ships").arg(count).arg(r.maxShips)},
            {QStringLiteral("ships"), ships},
            {QStringLiteral("days"), days}};
}

void JourneyPageModel::setRotationProblem(const QString& problem) {
    if (problem == rotationProblem_) return;
    rotationProblem_ = problem;
    emit changed();
}

void JourneyPageModel::chooseRotationShip() {
    message_.clear();
    choosing_ = confirmingDelete_ = false;
    choosingRotation_ = true;
    emit changed();
}

void JourneyPageModel::cancelRotationChoice() {
    choosingRotation_ = false;
    emit changed();
}

bool JourneyPageModel::rotationAction(const std::function<bool(std::string*)>& act) {
    if (!facts_) return false;
    message_.clear();
    std::string error;
    if (!act(&error)) {
        message_ = text(error);
        emit changed();
        return false;
    }
    choosingRotation_ = false;
    reload();
    emit journeyChanged();
    return true;
}

bool JourneyPageModel::assignShip(qint64 airplaneId) {
    return rotationAction([&](std::string* e) {
        return actions_.assign && actions_.assign(facts_->journey.id, airplaneId, e);
    });
}

bool JourneyPageModel::pauseShip(qint64 airplaneId) {
    return rotationAction([&](std::string* e) { return actions_.pauseShip && actions_.pauseShip(airplaneId, e); });
}

bool JourneyPageModel::resumeShip(qint64 airplaneId) {
    return rotationAction([&](std::string* e) { return actions_.resumeShip && actions_.resumeShip(airplaneId, e); });
}

bool JourneyPageModel::removeShip(qint64 airplaneId) {
    return rotationAction([&](std::string* e) { return actions_.removeShip && actions_.removeShip(airplaneId, e); });
}

bool JourneyPageModel::setBellyCargo(bool on) {
    return rotationAction([&](std::string* e) {
        return actions_.bellyCargo && actions_.bellyCargo(facts_->journey.id, on, e);
    });
}
