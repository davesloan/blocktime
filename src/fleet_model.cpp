// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fleet_model.h"

#include <algorithm>
#include <format>

#include "leasing.h"
#include "ship_name.h"

using blocktime::AirplaneView;

namespace {

std::vector<AirplaneView> inLeaseOrder(const std::vector<AirplaneView>& airplanes) {
    std::vector<AirplaneView> out;
    std::copy_if(airplanes.begin(), airplanes.end(), std::back_inserter(out),
                 [](const AirplaneView& a) { return !a.returnedOn; });
    std::sort(out.begin(), out.end(), [](const AirplaneView& a, const AirplaneView& b) { return a.airplaneId < b.airplaneId; });
    return out;
}

}  // namespace

FleetModel::FleetModel(FleetState state, QObject* parent)
    : QAbstractListModel(parent), state_(std::move(state)), cards_(inLeaseOrder(state_.airplanes)) {}

void FleetModel::reset(FleetState state) {
    beginResetModel();
    state_ = std::move(state);
    cards_ = inLeaseOrder(state_.airplanes);
    endResetModel();
    emit changed();
}

int FleetModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(cards_.size());
}

QVariant FleetModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const AirplaneView& a = cards_[static_cast<std::size_t>(index.row())];
    const bool mine = a.airplaneId == state_.plannedAirplaneId;
    const bool anyPlanned = state_.plannedAirplaneId != 0;
    const auto journey = state_.journeyByAirplane.find(a.airplaneId);
    const bool onJourney = journey != state_.journeyByAirplane.end();
    const auto rotation = state_.rotationByAirplane.find(a.airplaneId);
    const bool onRotation = rotation != state_.rotationByAirplane.end();
    // Flying its rotation in the background: nothing to press until its live view comes (milestone 22).
    const bool flyingRotation = onRotation && !rotation->second.paused;
    switch (role) {
    case Ship: return QString::fromStdString(blocktime::shipLabel(a.airplaneId));
    case AirplaneId: return static_cast<int>(a.airplaneId);
    case Title: return QString::fromStdString(a.layoutName);
    case Place:
        return QString::fromStdString(std::format("At {} · {} lb", a.locationIcao,
                                                  blocktime::formatNumber(a.fuelOnBoardLb)));
    case Leg:
        if (mine) return state_.plannedLeg;
        if (onJourney) return journey->second;
        if (onRotation) return (rotation->second.paused ? QStringLiteral("Paused on ") : QStringLiteral("Flying ")) +
                               rotation->second.name;
        return QString();
    case Glyph: return mine ? QStringLiteral("current") : a.awaitingDelivery ? QStringLiteral("delivery") : QStringLiteral("ready");
    case Button:
        if (mine) return QStringLiteral("Continue Flight");
        if (onJourney) return QStringLiteral("Continue Journey");
        if (flyingRotation) return QStringLiteral("On Rotation");
        if (!a.hasProfile) return QStringLiteral("Needs SimBrief profile");  // New screenshot on its aircraft screen
        return a.awaitingDelivery ? QStringLiteral("Fly Delivery") : QStringLiteral("Fly");
    case ButtonEnabled: return mine || (!anyPlanned && a.hasProfile && !flyingRotation);
    case Group: return onJourney ? QStringLiteral("journey") : onRotation ? QStringLiteral("rotation") : QString();
    default: return {};
    }
}

QHash<int, QByteArray> FleetModel::roleNames() const {
    return {{Ship, "ship"}, {AirplaneId, "airplaneId"}, {Title, "title"},   {Place, "place"},   {Leg, "leg"},
            {Glyph, "glyph"},               {Button, "button"}, {ButtonEnabled, "buttonEnabled"}, {Group, "group"}};
}

int FleetModel::airplaneIdAt(int row) const {
    if (row < 0 || row >= rowCount()) return 0;
    return static_cast<int>(cards_[static_cast<std::size_t>(row)].airplaneId);
}

int FleetModel::slotsOpen() const { return blocktime::slotsEarned(state_.hoursFlown); }

int FleetModel::slotsMax() const { return blocktime::kMaxSlots; }

int FleetModel::emptySlots() const { return std::max(0, slotsOpen() - static_cast<int>(cards_.size())); }

double FleetModel::nextSlotHours() const {
    return slotsOpen() >= blocktime::kMaxSlots ? 0.0 : blocktime::hoursForSlot(slotsOpen() + 1);
}

double FleetModel::nextSlotProgress() const {
    if (slotsOpen() >= blocktime::kMaxSlots) return 1.0;
    const double from = blocktime::hoursForSlot(slotsOpen());
    const double to = nextSlotHours();
    return std::clamp((state_.hoursFlown - from) / (to - from), 0.0, 1.0);
}

QString FleetModel::nextSlotText() const {
    if (slotsOpen() >= blocktime::kMaxSlots) return QStringLiteral("All slots open");
    return QString::fromStdString(std::format("{:.1f} / {:.0f} h", state_.hoursFlown, nextSlotHours()));
}

QVariantList FleetModel::lockedSlotHours() const {
    QVariantList out;
    for (int n = slotsOpen() + 1; n <= blocktime::kMaxSlots; ++n) out.push_back(static_cast<int>(blocktime::hoursForSlot(n)));
    return out;
}

QString FleetModel::hoursText() const { return QString::fromStdString(std::format("{:.1f} h", state_.hoursFlown)); }

QString FleetModel::cashText() const { return QString::fromStdString(blocktime::formatMoneyFull(state_.cashCents)); }

QVariantList FleetModel::logbookRows() const {
    const std::int64_t totalSeconds = state_.logbook.total.blockSeconds;
    const auto row = [totalSeconds](const QString& label, const blocktime::LogbookRow& r) {
        const std::string hours = blocktime::logbookHours(r.blockSeconds);
        return QVariantMap{
            {"label", label},
            {"flights", QString::number(r.flights)},
            {"hours", QString::fromStdString(hours)},
            {"average", QString::fromStdString(blocktime::logbookAverage(r))},
            // Stat tiles' split bar (D-299): the row's share of all hours (0 with none), and its label.
            {"share", totalSeconds > 0 ? static_cast<double>(r.blockSeconds) / static_cast<double>(totalSeconds) : 0.0},
            {"splitText", QString::fromStdString(std::format("{} · {} h", label.toStdString(), hours))}};
    };
    QVariantList out;
    for (const blocktime::LogbookRow& r : state_.logbook.families) out.append(row(QString::fromStdString(r.family), r));
    out.append(row(QStringLiteral("Total"), state_.logbook.total));
    return out;
}

QString FleetModel::longestRoute() const {
    const auto& l = state_.logbook.longest;
    if (!l) return {};
    return QString::fromStdString(std::format("{}–{}  {}", l->originIcao, l->arrivalIcao,
                                              blocktime::logbookBlockTime(l->blockSeconds)));
}

QString FleetModel::longestAirplane() const {
    const auto& l = state_.logbook.longest;
    if (!l) return {};
    return QString::fromStdString(blocktime::shipName(l->airplaneId, l->layoutName));
}

