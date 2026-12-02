// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dashboard_header.h"

#include <cmath>
#include <format>

#include <QTimeZone>

#include "header_text.h"
#include "status_lines.h"

using namespace blocktime;

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

// Dave's local time, "1:22 PM".
QString localText(const QDateTime& t) { return t.toLocalTime().toString("h:mm AP"); }

QString localText(TimePoint t) {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count();
    return localText(QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC));
}

QDateTime fromPoint(TimePoint t) {
    return QDateTime::fromMSecsSinceEpoch(
        std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count(), QTimeZone::UTC);
}

}  // namespace

DashboardHeader::DashboardHeader(RecorderBridge& bridge, FlightSource& planned, QString airlineIcao,
                                 QString airlineName, QObject* parent)
    : QObject(parent),
      bridge_(bridge),
      planned_(planned),
      airlineIcao_(std::move(airlineIcao)),
      airlineName_(std::move(airlineName)) {
    timer_.setInterval(1000);
    connect(&timer_, &QTimer::timeout, this, &DashboardHeader::changed);
    bridge_.setFlightSource(planned_);
    connect(&bridge_, &RecorderBridge::plannedFlightChanged, this, &DashboardHeader::refreshFlight);
    connect(&bridge_, &RecorderBridge::sampleChanged, this, &DashboardHeader::onSample);
    connect(&bridge_, &RecorderBridge::flightEvent, this, &DashboardHeader::onFlightEvent);
    connect(&bridge_, &RecorderBridge::blockEvent, this, [this](const QString& type) { onBlockEvent(type); });
    refreshFlight();
}

void DashboardHeader::refreshFlight() {
    if (live().generation() != generation_) {  // a different flight: its arc and marks start again
        generation_ = live().generation();
        resetFlight();
        if (live().settledBefore()) marks_.markAllReached();  // its summary: every tick was flown
    }
    updateTimer();
    emit changed();
}

void DashboardHeader::buildMarks() {
    const double total = live().progress().totalNm();
    const auto shareOf = [&](const std::string& fix) -> std::optional<double> {
        const auto nm = live().timeline().fixNm(fix);
        if (!nm || total <= 0) return std::nullopt;
        return *nm / total;
    };
    std::vector<double> steps;
    const auto& flight = live().flight();
    if (flight && flight->brief) {
        for (const PlannedStep& s : parseStepClimbs(flight->brief->stepClimbs)) {
            if (const auto share = shareOf(s.fix)) steps.push_back(*share);  // a fix not on the navlog is skipped
        }
    }
    marks_ = RouteMarks(shareOf("TOC"), std::move(steps), shareOf("TOD"));
}

void DashboardHeader::resetFlight() {
    buildMarks();
    arc_.reset();
}

void DashboardHeader::onSample() {
    if (!live().airborne()) return;
    const TelemetrySample& s = bridge_.lastSample();
    const RouteProgress& progress = live().progress();
    arc_.record(progress.share(), bridge_.altitudeFt());
    // Indicated altitude: standard pressure in cruise, where true altitude drifts hundreds of feet at one level
    // (review, 17b). Without a route there's no share, so nothing is marked.
    if (live().phase() == "cruise" && progress.totalNm() > 0) {
        marks_.onCruiseSample(progress.share(), s.indicatedAltitudeFt, s.verticalSpeedFpm);
    }
    emit changed();
}

void DashboardHeader::onFlightEvent(const QString& type, const QVariantMap& data) {
    if (type == "phase_changed") {
        const double altFt =
            data.contains("alt_ft") ? data.value("alt_ft").toDouble() : bridge_.lastSample().indicatedAltitudeFt;
        const RouteProgress& progress = live().progress();
        if (progress.totalNm() > 0) marks_.onPhase(live().phase(), progress.share(), altFt);  // no route: no share
        emit changed();
    } else if (type == "touchdown" || type == "liftoff") {
        emit changed();
    }
}

void DashboardHeader::onBlockEvent(const QString& type) {
    if (type == "block_out" || type == "flight_interrupted") resetFlight();
    updateTimer();
    emit changed();
}

void DashboardHeader::updateTimer() {
    const bool moving = visible() && (bridge_.flightOpen() || (clockIsPlan() && planBlockS() > 0));
    if (moving && !timer_.isActive()) timer_.start();
    if (!moving) timer_.stop();
}

int DashboardHeader::planBlockS() const {
    const auto& f = live().flight();
    return f && f->plan ? f->plan->estBlockS : 0;
}

// From Accept on (D-233): never beside the dispatch report.
bool DashboardHeader::visible() const {
    using S = blocktime::YourFlightStage;
    const S stage = planned_.stage();
    return live().flight().has_value() && (stage == S::Accepted || stage == S::Flying || stage == S::Arrived || stage == S::Summary);
}

QString DashboardHeader::flightNumber() const {
    const auto& f = live().flight();
    return f ? q(f->flightNumber) : QString();
}

QString DashboardHeader::flightText() const {
    const auto& f = live().flight();
    return f ? "Flight " + q(f->flightNumber) : QString();
}

QString DashboardHeader::citiesText() const {
    const auto& f = live().flight();
    return f ? q(f->originCity) + " to " + q(f->destinationCity) : QString();
}

QString DashboardHeader::journeyText() const {
    const auto& f = live().flight();
    if (!f || f->journeyName.empty() || f->legNumber <= 0) return {};
    return QStringLiteral("%1 \u00b7 leg %2 of %3").arg(q(f->journeyName)).arg(f->legNumber).arg(f->legCount);
}

bool DashboardHeader::clockIsPlan() const {
    return !bridge_.flightOpen() && !live().blockIn() && !live().settledBefore();
}

QString DashboardHeader::clockText() const {
    const QDateTime out = bridge_.blockOutTime();
    if (bridge_.flightOpen() && out.isValid()) {
        const qint64 s = (static_cast<qint64>(bridge_.nowMs()) - out.toMSecsSinceEpoch()) / 1000;
        return q(durationText(std::chrono::seconds(s), true));
    }
    if (live().blockIn() && out.isValid()) {
        return q(durationText(std::chrono::seconds(out.secsTo(fromPoint(*live().blockIn()))), false));
    }
    if (live().settledBefore()) return QStringLiteral("--:--");  // no block events this session
    return planBlockS() > 0 ? q(durationText(std::chrono::seconds(planBlockS()), false)) : QStringLiteral("--:--");
}

Predictions DashboardHeader::predictions() const { return live().predictions(bridge_.now()); }

std::optional<TimePoint> DashboardHeader::arrivalEstimate() const {
    if (live().blockIn()) return live().blockIn();
    if (!live().timeline().empty()) return predictions().arrival;
    return blockInEstimate(live().blockOut(), bridge_.now(), planBlockS());
}

std::optional<TimePoint> DashboardHeader::punctualityReference() const {
    if (!live().flight() || live().settledBefore()) return std::nullopt;
    if (!live().timeline().empty()) return predictions().reference;
    const auto out = live().blockOut();
    if (!out || planBlockS() <= 0) return std::nullopt;
    return *out + std::chrono::seconds(planBlockS());
}

QString DashboardHeader::originIcao() const {
    const auto& f = live().flight();
    return f ? q(f->origin) : QString();
}

QString DashboardHeader::originName() const {
    const auto& f = live().flight();
    return f ? q(f->originName) : QString();
}

QString DashboardHeader::originLine() const {
    if (!live().flight()) return {};
    if (live().settledBefore()) return QStringLiteral("Departed");  // no block events this session
    if (!live().liftoff() && !live().blockIn()) return QStringLiteral("Departing soon");
    const QDateTime out = bridge_.blockOutTime();
    return out.isValid() ? "Departed " + localText(out) : QStringLiteral("Departed");
}

QString DashboardHeader::destinationIcao() const {
    const auto& f = live().flight();
    return f ? q(f->destination) : QString();
}

QString DashboardHeader::destinationName() const {
    const auto& f = live().flight();
    return f ? q(f->destinationName) : QString();
}

QString DashboardHeader::destinationLine() const {
    if (!live().flight()) return {};
    if (live().settledBefore()) return QStringLiteral("Arrived");
    if (live().blockIn()) {
        QString line = "Arrived " + localText(*live().blockIn());
        if (!live().blockInParking().empty()) line += QString::fromUtf8(" · ") + q(live().blockInParking());
        return line;
    }
    const auto estimate = arrivalEstimate();
    return estimate ? "Arrival " + localText(*estimate) : QString();
}

QString DashboardHeader::punctualityText() const {
    const auto reference = punctualityReference(), arrival = arrivalEstimate();
    if (!reference || !arrival) return {};
    return q(blocktime::punctualityText(blocktime::punctuality(*arrival, *reference), live().blockIn().has_value()));
}

QString DashboardHeader::punctuality() const {
    const auto reference = punctualityReference(), arrival = arrivalEstimate();
    if (!reference || !arrival) return {};
    switch (blocktime::punctuality(*arrival, *reference).kind) {
        case Punctuality::OnTime: return QStringLiteral("on_time");
        case Punctuality::Early: return QStringLiteral("early");
        case Punctuality::Delayed: return QStringLiteral("delayed");
    }
    return {};
}

QVariantList DashboardHeader::routeMarks() const {
    QVariantList out;
    for (const RouteMark& m : marks_.marks()) {
        const char* kind = m.kind == MarkKind::Toc ? "toc" : m.kind == MarkKind::Step ? "step" : "tod";
        out << QVariantMap{{"kind", kind}, {"share", m.share}, {"reached", m.reached}};
    }
    return out;
}

QString DashboardHeader::distanceText() const {
    const RouteProgress& progress = live().progress();
    if (progress.totalNm() <= 0) return {};
    const QString line = QString::fromUtf8("%1 NM flown · %2 NM to go")
                             .arg(std::lround(progress.flownNm()))
                             .arg(std::lround(progress.toGoNm()));
    if (!live().airborne() || live().touchdown()) return line;
    // D-210: feet below the transition, a flight level above it; indicated airspeed, in Mach by D-140's rule.
    const int altFt = static_cast<int>(std::lround(bridge_.altitudeFt()));
    const auto& flight = live().flight();
    const SimbriefPlan* plan = flight && flight->plan ? &*flight->plan : nullptr;
    const bool level = isFlightLevel(bridge_.phaseCode(), altFt,
                                     effectiveTransitionFt(plan ? plan->originTransitionAltitudeFt : 0),
                                     effectiveTransitionFt(plan ? plan->destinationTransitionLevelFt : 0));
    const QString speed =
        bridge_.showMach() ? bridge_.machText() : QString("%1 KT").arg(std::lround(bridge_.iasKt()));
    return line + QString::fromUtf8(" · ") + q(altitudeText(altFt, level)).toUpper() + QString::fromUtf8(" · ") +
           speed;
}

QVariantList DashboardHeader::arcShares() const {
    const auto& flight = live().flight();
    const int cruise = flight && flight->plan ? flight->plan->cruiseAltitudeFt : 0;
    QVariantList out;
    for (const double peak : arc_.peaks()) out.append(peak < 0 ? -1.0 : altitudeShare(peak, cruise));
    return out;
}
