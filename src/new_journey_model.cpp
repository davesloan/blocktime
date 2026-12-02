// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "new_journey_model.h"

#include <algorithm>

#include "journey_rules.h"
#include "journey_store.h"
#include "money.h"
#include "ship_name.h"

namespace {

QString qs(const std::string& s) { return QString::fromStdString(s); }

std::string code(const QString& typed) { return typed.trimmed().toUpper().toStdString(); }

QString nm(double distance) { return qs(blocktime::formatNumber(static_cast<std::int64_t>(distance + 0.5))); }

// A starting number to offer: the hundred above every journey leg's number, from 1000.
int suggestedFirstNumber(blocktime::db::Database& db) {
    blocktime::db::Statement q(db, "SELECT MAX(CAST(flight_number AS INTEGER)) FROM journey_leg");
    int highest = q.next() && !q.isNull(0) ? static_cast<int>(q.integer(0)) : 0;
    const int next = (highest / 100 + 1) * 100;
    return next < 1000 || next > 9900 ? 1000 : next;
}

}  // namespace

NewJourneyModel::NewJourneyModel(blocktime::db::Database& db, const blocktime::Catalog& catalog, CreateFn create,
                                 UpdateFn update, QObject* parent)
    : QObject(parent), db_(db), catalog_(catalog), create_(std::move(create)), update_(std::move(update)) {
    for (const blocktime::CatalogAirframe& a : catalog_.airframes) layouts_ << qs(a.name);
    clear();
}

QString NewJourneyModel::title() const {
    return editing() ? QStringLiteral("Edit legs · %1").arg(name()) : QStringLiteral("New Journey");
}

bool NewJourneyModel::anyLocked() const {
    return std::any_of(check_.legs.begin(), check_.legs.end(), [](const blocktime::DraftLeg& l) { return l.locked; });
}

bool NewJourneyModel::rowLocked(int row) const {
    return row >= 0 && row < static_cast<int>(check_.legs.size()) && check_.legs[static_cast<std::size_t>(row)].locked;
}

bool NewJourneyModel::layoutLocked() const { return anyLocked() || shipOnIt_; }

void NewJourneyModel::recheck() {
    draft_.layoutName = layoutIndex_ >= 0 && layoutIndex_ < layouts_.size() ? layouts_[layoutIndex_].toStdString() : "";
    bool ok = false;
    const int first = firstNumber_.trimmed().toInt(&ok);
    draft_.firstFlightNumber = ok ? first : 0;
    check_ = blocktime::checkDraft(db_, &catalog_, draft_);
    emit changed();
}

void NewJourneyModel::clear() {
    draft_ = {};
    editingId_.reset();
    shipOnIt_ = false;
    saveError_.clear();
    layoutIndex_ = 0;
    firstNumber_ = QString::number(suggestedFirstNumber(db_));
    recheck();
}

bool NewJourneyModel::edit(qint64 journeyId) {
    const auto j = blocktime::loadJourney(db_, journeyId);
    if (!j) return false;
    draft_ = {};
    draft_.journeyId = j->id;
    draft_.name = j->name;
    draft_.startIcao = j->startIcao;
    draft_.skip = j->skip;
    for (const blocktime::JourneyLegView& l : j->legs) draft_.legs.push_back({l.destinationIcao, l.connecting, l.id});
    editingId_ = j->id;
    shipOnIt_ = j->airplaneId.has_value();
    saveError_.clear();
    layoutIndex_ = static_cast<int>(layouts_.indexOf(qs(j->layoutName)));
    firstNumber_ = QString::number(j->firstFlightNumber);
    recheck();
    return true;
}

void NewJourneyModel::setName(const QString& name) {
    if (name.toStdString() == draft_.name) return;
    draft_.name = name.toStdString();
    saveError_.clear();
    recheck();
}

void NewJourneyModel::setLayoutIndex(int index) {
    if (index == layoutIndex_ || layoutLocked() || index < 0 || index >= layouts_.size()) return;
    layoutIndex_ = index;
    saveError_.clear();
    recheck();
}

void NewJourneyModel::setStartIcao(const QString& icao) {
    if (startLocked()) return;
    draft_.startIcao = code(icao);
    saveError_.clear();
    recheck();
}

QString NewJourneyModel::startText() const {
    if (draft_.startIcao.empty()) return {};
    blocktime::db::Statement airport(db_, "SELECT name FROM airport WHERE icao_code = ?");
    airport.bind(1, draft_.startIcao);
    if (!airport.next()) return QStringLiteral("Not in the airport data");
    QString text = qs(airport.text(0));
    // Ships of the picked layout parked there: delivered and in the fleet.
    blocktime::db::Statement ships(db_, "SELECT a.airplane_id FROM airplane a JOIN layout l USING (layout_id)"
                                        " JOIN airport p ON p.airport_id = a.location_airport_id"
                                        " WHERE l.name = ? AND p.icao_code = ? AND a.returned_on IS NULL"
                                        " AND a.awaiting_delivery = 0 ORDER BY a.airplane_id");
    ships.bind(1, draft_.layoutName);
    ships.bind(2, draft_.startIcao);
    QStringList ids;
    while (ships.next()) ids << QString::number(ships.integer(0));
    if (ids.isEmpty()) return text;
    if (ids.size() == 1) return text + QStringLiteral(" · Ship %1 parked here").arg(ids.front());
    const QString last = ids.takeLast();
    return text + QStringLiteral(" · Ships %1 and %2 parked here").arg(ids.join(QStringLiteral(", ")), last);
}

void NewJourneyModel::setFirstNumber(const QString& text) {
    if (numbersLocked() || text == firstNumber_) return;
    firstNumber_ = text;
    saveError_.clear();
    recheck();
}

QVariantList NewJourneyModel::skipDigits() const {
    QVariantList out;
    for (std::size_t d = 0; d < 10; ++d) out << draft_.skip.test(d);
    return out;
}

void NewJourneyModel::setSkipDigit(int digit, bool on) {
    if (numbersLocked() || digit < 0 || digit > 9) return;
    draft_.skip.set(static_cast<std::size_t>(digit), on);
    saveError_.clear();
    recheck();
}

QVariantList NewJourneyModel::rows() const {
    QVariantList out;
    for (std::size_t i = 0; i < check_.legs.size(); ++i) {
        const blocktime::DraftLeg& l = check_.legs[i];
        const bool destinationKnown = !l.destinationName.empty();
        // A ticked leg names where its chain's passengers boarded: the origin of the chain's first leg (D-319).
        QString connectingFrom;
        if (draft_.legs[i].connecting) {
            std::size_t first = i;
            while (first > 0 && draft_.legs[first].connecting) --first;
            connectingFrom = qs(check_.legs[first].originIcao);
        }
        out << QVariantMap{
            {"seq", static_cast<int>(i) + 1},
            {"from", qs(l.originIcao)},
            {"to", qs(l.destinationIcao)},
            {"airport", destinationKnown ? qs(l.destinationName) : QStringLiteral("Not in the airport data")},
            {"distance", l.known ? nm(l.distanceNm) + QStringLiteral(" nm") : QString()},
            {"number", qs(l.flightNumber)},
            {"connecting", draft_.legs[i].connecting},
            {"connectingFrom", connectingFrom},
            {"canConnect", i > 0 && !l.locked},
            {"locked", l.locked},
            {"warning", destinationKnown ? qs(l.warning) : QString()},
            {"trailing", false},
        };
    }
    if (loopClosed()) return out;  // no add row once the loop is closed (D-316)
    const std::string from = check_.legs.empty() ? draft_.startIcao : check_.legs.back().destinationIcao;
    out << QVariantMap{{"seq", static_cast<int>(check_.legs.size()) + 1},
                       {"from", qs(from)},
                       {"to", QString()},
                       {"airport", QString()},
                       {"distance", QString()},
                       {"number", QString()},
                       {"connecting", false},
                       {"connectingFrom", QString()},
                       {"canConnect", false},
                       {"locked", false},
                       {"warning", QString()},
                       {"trailing", true}};
    return out;
}

void NewJourneyModel::setLegDestination(int row, const QString& icao) {
    const std::string to = code(icao);
    const int n = static_cast<int>(draft_.legs.size());
    if (row < 0 || row > n || rowLocked(row)) return;
    if (row == n) {
        if (to.empty()) return;
        draft_.legs.push_back({to, false, std::nullopt});
    } else if (to.empty()) {
        draft_.legs.erase(draft_.legs.begin() + row);
    } else {
        if (draft_.legs[static_cast<std::size_t>(row)].destinationIcao == to) return;
        draft_.legs[static_cast<std::size_t>(row)].destinationIcao = to;
    }
    if (!draft_.legs.empty()) draft_.legs.front().connecting = false;  // a removed leg 1 can't leave a connecting one
    saveError_.clear();
    recheck();
}

void NewJourneyModel::setConnecting(int row, bool on) {
    if (row <= 0 || row >= static_cast<int>(draft_.legs.size()) || rowLocked(row)) return;
    draft_.legs[static_cast<std::size_t>(row)].connecting = on;
    saveError_.clear();
    recheck();
}

void NewJourneyModel::removeLeg(int row) {
    if (row < 0 || row >= static_cast<int>(draft_.legs.size()) || rowLocked(row)) return;
    setLegDestination(row, QString());
}

bool NewJourneyModel::loopClosed() const {
    return !draft_.startIcao.empty() && !draft_.legs.empty() && draft_.legs.back().destinationIcao == draft_.startIcao;
}

void NewJourneyModel::reverseLegs() {
    if (!canReverse()) return;
    // Stops s0 (the start) to sn (the start again). Reversed leg k (1-based) runs s(n-k+1) to s(n-k), and is
    // connecting when old leg n-k+2 was: the chain is entered from its other end. Leg 1 never connects (D-317).
    const std::size_t n = draft_.legs.size();
    std::vector<blocktime::JourneyDraft::Leg> reversed;
    reversed.reserve(n);
    for (std::size_t k = 1; k <= n; ++k) {
        const std::string to = k == n ? draft_.startIcao : draft_.legs[n - k - 1].destinationIcao;
        const bool connecting = k >= 2 && draft_.legs[n - k + 1].connecting;  // old leg n-k+2 is index n-k+1
        reversed.push_back({to, connecting, std::nullopt});
    }
    draft_.legs = std::move(reversed);
    saveError_.clear();
    recheck();
}

bool NewJourneyModel::cloneFrom(qint64 journeyId) {
    const auto j = blocktime::loadJourney(db_, journeyId);
    if (!j) return false;
    clear();  // not editing, a blank name, the offered starting number
    draft_.startIcao = j->startIcao;
    draft_.skip = j->skip;
    for (const blocktime::JourneyLegView& l : j->legs) {
        draft_.legs.push_back({l.destinationIcao, l.connecting, std::nullopt});
    }
    if (const auto layout = static_cast<int>(layouts_.indexOf(qs(j->layoutName))); layout >= 0) layoutIndex_ = layout;
    recheck();
    return true;
}

QString NewJourneyModel::closeLoopText() const {
    if (draft_.startIcao.empty() || draft_.legs.empty() || draft_.legs.back().destinationIcao == draft_.startIcao) {
        return {};
    }
    return QStringLiteral("Close the loop → %1").arg(qs(draft_.startIcao));
}

void NewJourneyModel::closeLoop() {
    if (closeLoopText().isEmpty()) return;
    setLegDestination(static_cast<int>(draft_.legs.size()), qs(draft_.startIcao));
}

QString NewJourneyModel::totalText() const {
    const auto n = static_cast<int>(check_.legs.size());
    return QStringLiteral("%1 %2 · %3 nm")
        .arg(n)
        .arg(n == 1 ? QStringLiteral("leg") : QStringLiteral("legs"))
        .arg(nm(check_.rules.totalNm));
}

QVariantList NewJourneyModel::checks() const {
    const auto line = [](bool ok, const QString& text) { return QVariantMap{{"ok", ok}, {"text", text}}; };
    QVariantList out{
        line(check_.rules.enoughLegs, QStringLiteral("4 legs or more")),
        line(check_.rules.farEnough, QStringLiteral("2,000 nm or more")),
        line(check_.rules.closesLoop, draft_.startIcao.empty() ? QStringLiteral("Ends back at the start")
                                                               : QStringLiteral("Ends back at %1").arg(qs(draft_.startIcao))),
    };
    if (!check_.rules.firstNotConnecting) out << line(false, QStringLiteral("Leg 1 isn't connecting"));
    for (const blocktime::DraftLeg& l : check_.legs) {
        if (!l.known && l.destinationName.empty()) {
            out << line(false, QStringLiteral("%1 isn't in the airport data").arg(qs(l.destinationIcao)));
            break;
        }
    }
    for (const std::string& r : check_.refusals) out << line(false, qs(r));
    if (!saveError_.empty()) out << line(false, qs(saveError_));
    return out;
}

QString NewJourneyModel::refusal() const {
    if (!saveError_.empty()) return qs(saveError_);
    return check_.refusals.empty() ? QString() : qs(check_.refusals.front());
}

QString NewJourneyModel::saveText() const {
    return editing() ? QStringLiteral("Save legs") : QStringLiteral("Create Journey");
}

bool NewJourneyModel::save() {
    if (!canSave()) return false;
    std::string error;
    std::optional<std::int64_t> id;
    if (editingId_) {
        if (update_(*editingId_, draft_, &error)) id = editingId_;
    } else {
        id = create_(draft_, &error);
    }
    if (!id) {
        saveError_ = error.empty() ? "Couldn't save it." : error;
        emit changed();
        return false;
    }
    emit saved(*id);
    return true;
}
