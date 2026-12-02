// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_draft.h"

#include <utility>

namespace blocktime {

FlightDraft::FlightDraft(FlightAirplane airplane, Rates rates, bool daytime, Roll roll)
    : airplane_(std::move(airplane)),
      rates_(rates),
      daytime_(daytime),
      roll_(std::move(roll)),
      kinds_(allowedKinds(airplane_)),
      kind_(kinds_.front()),
      flightNumber_(airplane_.freeFlightNumber) {
    setKind(kind_);
}

FlightDraft FlightDraft::forJourneyLeg(FlightAirplane airplane, Rates rates, const JourneyLegPlan& leg,
                                       const DestinationCheck& destination) {
    FlightDraft d(std::move(airplane), rates, true, [] { return 0.5; });
    d.kind_ = leg.kind;
    d.rolled_[leg.kind] = leg.loads;
    d.destination_ = destination;
    d.flightNumber_ = leg.flightNumber;
    d.journeyLeg_ = leg;
    return d;
}

void FlightDraft::setKind(FlightKind kind) {
    if (journeyLeg_) return;
    kind_ = kind;
    if (!rolled_.contains(kind)) {
        rolled_[kind] = rollLoads(airplane_.cabins, airplane_.holds, airplane_.limits, kind, airplane_.family, daytime_, roll_);
    }
}

FlightDraft::FlightDraft(FlightAirplane airplane, Rates rates, bool daytime, Roll roll, const PlannedFlightView& f)
    : airplane_(std::move(airplane)),
      rates_(rates),
      daytime_(daytime),
      roll_(std::move(roll)),
      kinds_(allowedKinds(airplane_)),
      kind_(f.kind),
      additionalFuelLb_(f.additionalFuelLb),
      flightNumber_(f.flightNumber) {
    rates_.fuelPer100Lb = f.fuelPriceCentsPer100Lb;  // the price locked when it was planned (D-107)
    rolled_[kind_] = LoadRoll{f.cabins, f.cargoLb};
    destination_.ok = true;
    destination_.icao = f.destination;
    destination_.name = f.destinationName;
    destination_.distanceNm = f.distanceNm;
}

FlightDraft FlightDraft::fromPlanned(FlightAirplane airplane, Rates rates, const PlannedFlightView& flight,
                                     bool daytime, Roll roll) {
    return FlightDraft(std::move(airplane), rates, daytime, std::move(roll), flight);
}

bool FlightDraft::fullyLoadedAvailable() const {
    if (journeyLeg_) return false;  // its load is fixed (D-307)
    return kind_ == FlightKind::Passenger || kind_ == FlightKind::Cargo;
}

bool FlightDraft::bellyCargoAvailable() const {
    return kind_ == FlightKind::Passenger && !fullyLoaded() && !journeyLeg_;
}

LoadRoll FlightDraft::loads() const {
    if (journeyLeg_) return journeyLeg_->loads;
    if (fullyLoaded()) return fullLoads(airplane_.cabins, airplane_.holds, airplane_.limits, kind_);
    LoadRoll l = rolled_.at(kind_);
    if (bellyCargoAvailable() && !bellyCargo_) l.cargoLb = 0;
    return l;
}

std::vector<HoldLoad> FlightDraft::holds() const {
    const LoadRoll l = loads();
    return splitHolds(airplane_.holds, bagsLb(l.cabins, airplane_.limits) + l.cargoLb);
}

std::optional<Preview> FlightDraft::preview() const {
    if (!destination_.ok) return std::nullopt;
    const LoadRoll l = loads();
    PriceInput in;
    in.kind = kind_;
    in.family = airplane_.family;
    in.role = airplane_.role;
    for (const Cabin& c : airplane_.cabins) in.seatsInstalled += c.seats;
    in.cabins = l.cabins;
    in.cargoLb = l.cargoLb;
    in.distanceNm = destination_.distanceNm;
    in.cruiseSpeedKt = airplane_.cruiseSpeedKt;  // no plan yet: the estimate, no fuel
    in.leaseCentsPerHour = airplane_.hourlyLeaseCents;
    in.mlwLb = airplane_.limits.mlwLb;
    in.fuelPriceCentsPer100Lb = rates_.fuelPer100Lb;
    return pricePreview(in, rates_);
}

bool FlightDraft::canPlan() const { return destination_.ok && validFlightNumber(flightNumber_); }

NewPlannedFlight FlightDraft::toNew(std::string plannedAt, const AtisRunways& runways) const {
    const LoadRoll l = loads();
    NewPlannedFlight n;
    n.airplaneId = airplane_.airplaneId;
    n.originIcao = airplane_.originIcao;
    n.destinationIcao = destination_.icao;
    n.flightNumber = flightNumber_;
    n.kind = kind_;
    n.cabins = l.cabins;
    n.cargoLb = l.cargoLb;
    n.fuelPriceCentsPer100Lb = rates_.fuelPer100Lb;
    n.plannedAt = std::move(plannedAt);
    n.originRunway = runways.origin;
    n.destinationRunway = runways.destination;
    n.additionalFuelLb = additionalFuelLb_;
    if (journeyLeg_) n.journeyLegId = journeyLeg_->journeyLegId;
    return n;
}

}  // namespace blocktime
