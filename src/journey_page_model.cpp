// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_page_model.h"

#include <chrono>
#include <cmath>

#include "header_text.h"
#include "journey_list_model.h"
#include "money.h"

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
        if (chain) {
            QStringList via;
            for (std::size_t i = group.first; i < group.last; ++i) via << text(j.legs[i].destinationIcao);
            rows_ << QVariantMap{{QStringLiteral("kind"), QStringLiteral("chain")},
                                 {QStringLiteral("text"), QStringLiteral("CONNECTING · %1 → %2 via %3")
                                                              .arg(text(j.legs[group.first].originIcao),
                                                                   text(j.legs[group.last].destinationIcao),
                                                                   via.join(QStringLiteral(", ")))}};
        }
        for (std::size_t i = group.first; i <= group.last; ++i) {
            const blocktime::JourneyLegView& leg = j.legs[i];
            QVariantMap r{{QStringLiteral("kind"), QStringLiteral("leg")},
                          {QStringLiteral("leg"), static_cast<int>(i)},
                          {QStringLiteral("seq"), leg.seq},
                          {QStringLiteral("route"), QStringLiteral("%1 → %2").arg(text(leg.originIcao),
                                                                                    text(leg.destinationIcao))},
                          {QStringLiteral("connecting"), leg.connecting},
                          {QStringLiteral("inChain"), chain}};
            const QString distance = nm(leg.distanceNm) + QStringLiteral(" nm");
            if (leg.flightId) {
                const auto& f = facts_->flown[i];
                r[QStringLiteral("state")] = QStringLiteral("flown");
                r[QStringLiteral("sub")] = QStringLiteral("Flown · %1 · %2").arg(hours(f ? f->measured.blockS : 0),
                                                                                  distance);
                const blocktime::Cents total = f ? f->flight.totalCents : 0;
                r[QStringLiteral("money")] = signedMoney(total);
                r[QStringLiteral("moneyNegative")] = total < 0;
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

std::optional<std::size_t> JourneyPageModel::selectedLeg() const {
    if (selectedRow_ <= 0 || selectedRow_ >= rows_.size()) return std::nullopt;
    const QVariantMap m = rows_[selectedRow_].toMap();
    if (m[QStringLiteral("kind")].toString() != QStringLiteral("leg")) return std::nullopt;
    return static_cast<std::size_t>(m[QStringLiteral("leg")].toInt());
}
