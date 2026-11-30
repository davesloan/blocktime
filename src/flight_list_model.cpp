// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_list_model.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QDateTime>
#include <QGeoCoordinate>
#include <QList>
#include <QProcess>

#include "debrief_score.h"
#include "flight_milestones.h"
#include "flight_summary.h"
#include "money_card_qml.h"
#include "settled_money.h"
#include "track_bands.h"
#include "flight_replay.h"
#include "loads.h"
#include "local_time.h"
#include "money.h"
#include "money_lines_qml.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

// Times and dates on screen in the PC's zone (D-264).
QString clock(const std::string& iso) { return q(blocktime::localClock(iso)); }
QString date(const std::string& iso) { return q(blocktime::localDate(iso)); }

QString hMm(long long seconds) {
    const long long minutes = seconds / 60;
    return QStringLiteral("%1:%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

QString kindLabel(const std::string& code) {
    const auto kind = blocktime::parseKind(code);
    if (!kind) return q(code);
    const std::string_view label = blocktime::kindLabel(*kind);
    return QString::fromUtf8(label.data(), static_cast<qsizetype>(label.size()));
}

// "+$8,700", "−$6,040".
QString signedDollars(blocktime::Cents cents) {
    return (cents < 0 ? QString::fromUtf8("−") : QStringLiteral("+")) + "$" +
           q(blocktime::formatNumber(std::abs(cents) / 100));
}

QString decimal1(double v) { return QString::number(v, 'f', 1); }

QVariantMap tile(const QString& label, const QString& value, const QString& unit = {}, bool over = false) {
    return {{"label", label}, {"value", value}, {"unit", unit}, {"over", over}};
}

QString signedPoints(int points) { return QString::fromUtf8("−") + QString::number(-points); }  // "−6"

// "Average score 71 (last 10: 74 ▲)": the arrow when the last 10 differ from all of them, as shown.
QString averageText(const QString& label, std::optional<double> all, std::optional<double> last10, bool oneDecimal) {
    if (!all || !last10) return {};
    const auto shown = [&](double v) { return oneDecimal ? QString::number(v, 'f', 1) : QString::number(std::lround(v)); };
    const QString a = shown(*all), l = shown(*last10);
    QString arrow;
    if (l != a) arrow = *last10 > *all ? QString::fromUtf8(" ▲") : QString::fromUtf8(" ▼");
    return QStringLiteral("%1 %2 (last 10: %3%4)").arg(label, a, l, arrow);
}

}  // namespace

FlightListModel::FlightListModel(blocktime::db::Database& db, std::filesystem::path logDir, QString airlineIcao,
                                 ReviewWriter* reviews, QObject* parent)
    : QAbstractListModel(parent),
      db_(db),
      logDir_(std::move(logDir)),
      airlineIcao_(std::move(airlineIcao)),
      reviews_(reviews) {}

FlightListModel::~FlightListModel() {
    // ~jthread requests a stop and joins; loadFlightHistory returns as soon as it sees the stop. A result already
    // posted is dropped with this object.
    worker_ = {};
}

void FlightListModel::readFlights() {
    const int before = count();
    beginResetModel();
    flights_ = blocktime::listFlights(db_);
    readDebriefs();
    endResetModel();
    if (count() != before) emit countChanged();
    emit debriefChanged();
}

void FlightListModel::refreshDebrief() {
    readDebriefs();
    emit debriefChanged();
}

void FlightListModel::readDebriefs() {
    measurements_ = blocktime::loadMeasurements(db_);
    written_ = blocktime::loadReviews(db_);
    // The averages are computed now, from the measurements, so a changed rule re-scores them too (D-160).
    std::vector<blocktime::ScoredFlight> scored;
    for (const blocktime::FlightView& f : flights_) {
        if (const auto it = measurements_.find(f.logFlightId); it != measurements_.end()) {
            scored.push_back(blocktime::scoreFlight(it->second));
        }
    }
    const blocktime::Averages a = blocktime::averages(scored);
    averageScoreText_ = averageText("Average score", a.score, a.scoreLast10, false);
    lastTenText_.clear();
    if (scored.size() >= 2 && a.score && a.scoreLast10) {
        const long all = std::lround(*a.score), last = std::lround(*a.scoreLast10);
        lastTenText_ = QStringLiteral("Your last 10: %1 average").arg(last) +
                       (last > all ? QString::fromUtf8(" ▲") : last < all ? QString::fromUtf8(" ▼") : QString());
    }
    averageStarsText_ = a.stars ? averageText("Landings " + q(blocktime::starsText(static_cast<int>(std::lround(*a.stars)))),
                                              a.stars, a.starsLast10, true)
                                : QString();
}

void FlightListModel::reload() {
    if (loading_) {
        reloadAgain_ = true;
        return;
    }
    readFlights();
    setLoading(true);
    // The previous load posted its result as its last step, so this join doesn't wait.
    if (worker_.joinable()) worker_.join();
    worker_ = std::jthread([this, dir = logDir_](std::stop_token stop) {
        auto result = std::make_shared<std::vector<blocktime::FlightRecord>>(
            blocktime::loadFlightHistory(dir, stop));
        if (stop.stop_requested()) return;
        QMetaObject::invokeMethod(
            this,
            [this, result] {
                applyTracks(std::move(*result));
                setLoading(false);
                if (reloadAgain_) {
                    reloadAgain_ = false;
                    reload();
                }
            },
            Qt::QueuedConnection);
    });
}

void FlightListModel::reloadBlocking() {
    readFlights();
    applyTracks(blocktime::loadFlightHistory(logDir_));
}

void FlightListModel::applyTracks(std::vector<blocktime::FlightRecord> records) {
    tracks_.clear();
    for (blocktime::FlightRecord& r : records) {
        if (r.end == blocktime::FlightEnd::BlockIn) tracks_[r.flightId] = std::move(r);
    }
    if (count() > 0) emit dataChanged(index(0), index(count() - 1), {DistanceNmRole, MaxAltFtRole});
    emit tracksChanged();
}

void FlightListModel::setLoading(bool loading) {
    if (loading == loading_) return;
    loading_ = loading;
    emit loadingChanged();
}

const blocktime::FlightRecord* FlightListModel::recordOf(const blocktime::FlightView& f) const {
    const auto it = tracks_.find(f.logFlightId);
    return it == tracks_.end() ? nullptr : &it->second;
}

int FlightListModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }

QVariant FlightListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) return {};
    const blocktime::FlightView& f = flights_[static_cast<std::size_t>(index.row())];
    const blocktime::FlightRecord* track = recordOf(f);
    switch (role) {
    case FlightIdRole: return q(f.logFlightId);
    case DateTextRole: return date(f.blockOutAt);
    case OutTextRole: return clock(f.blockOutAt);
    case InTextRole: return clock(f.blockInAt);
    case RouteTextRole:
        return q(f.origin) + QString::fromUtf8("–") + q(f.plannedDestination) +
               (f.arrival != f.plannedDestination ? ", diverted to " + q(f.arrival) : QString());
    case FlightNumberRole: return airlineIcao_ + q(f.flightNumber);
    case RegistrationRole: return q(f.registration);
    case TypeRole: return q(f.typeCode);
    case BlockTextRole: return hMm(f.blockS);
    case FuelUsedLbRole: return f.fuelOutLb - f.fuelInLb;
    case TotalTextRole: return q(blocktime::formatMoneyShort(f.totalCents));
    case TotalCentsRole: return static_cast<qlonglong>(f.totalCents);
    case DistanceNmRole: return track ? track->distanceNm : -1.0;
    case MaxAltFtRole: return track ? track->maxAltFt : -1.0;
    default: return {};
    }
}

QHash<int, QByteArray> FlightListModel::roleNames() const {
    return {{FlightIdRole, "flightId"},         {DateTextRole, "dateText"},         {OutTextRole, "outText"},
            {InTextRole, "inText"},             {RouteTextRole, "routeText"},       {FlightNumberRole, "flightNumber"},
            {RegistrationRole, "registration"}, {TypeRole, "typeCode"},             {BlockTextRole, "blockText"},
            {FuelUsedLbRole, "fuelUsedLb"},     {TotalTextRole, "totalText"},       {TotalCentsRole, "totalCents"},
            {DistanceNmRole, "distanceNm"},     {MaxAltFtRole, "maxAltFt"}};
}

QGeoPath FlightListModel::track(int row) const {
    if (row < 0 || row >= count()) return {};
    const blocktime::FlightView& f = flights_[static_cast<std::size_t>(row)];
    QList<QGeoCoordinate> points;
    if (const blocktime::FlightRecord* r = recordOf(f); r && !r->track.empty()) {
        points.reserve(static_cast<qsizetype>(r->track.size()));
        for (const auto& p : r->track) points.append(QGeoCoordinate(p.lat, p.lon));
    } else {
        points = {QGeoCoordinate(f.originLat, f.originLon), QGeoCoordinate(f.arrivalLat, f.arrivalLon)};
    }
    return QGeoPath(points);
}

QVariantList FlightListModel::trackRuns(int row) const {
    if (row < 0 || row >= count()) return {};
    const blocktime::FlightView& f = flights_[static_cast<std::size_t>(row)];
    QVariantList out;
    const blocktime::FlightRecord* r = recordOf(f);
    if (!r || r->track.empty()) {
        out << QVariantMap{{"band", QStringLiteral("ground")},
                           {"path", QVariantList{QVariant::fromValue(QGeoCoordinate(f.originLat, f.originLon)),
                                                 QVariant::fromValue(QGeoCoordinate(f.arrivalLat, f.arrivalLon))}}};
        return out;
    }
    for (const blocktime::TrackRun& run : blocktime::altitudeRuns(r->track)) {
        QVariantList path;
        path.reserve(static_cast<qsizetype>(run.points.size()));
        for (const auto& p : run.points) path << QVariant::fromValue(QGeoCoordinate(p.lat, p.lon));
        const std::string_view band = blocktime::bandName(run.band);
        out << QVariantMap{{"band", QString::fromUtf8(band.data(), static_cast<qsizetype>(band.size()))}, {"path", path}};
    }
    return out;
}

QVariantMap FlightListModel::debrief(const blocktime::FlightView& f) const {
    const auto it = measurements_.find(f.logFlightId);
    if (it == measurements_.end()) return {{"measured", false}};
    const blocktime::FlightMeasurements& m = it->second;
    const blocktime::ScoredFlight s = blocktime::scoreFlight(m);
    QVariantList checks;
    for (const blocktime::CheckOutcome& c : s.checks) {
        const char* state = c.state == blocktime::CheckState::Passed   ? "passed"
                            : c.state == blocktime::CheckState::Missed ? "missed"
                                                                       : "not_checked";
        checks.append(QVariantMap{{"label", q(c.label)},
                                  {"detail", q(c.detail)},
                                  {"state", QString::fromLatin1(state)},
                                  {"pointsText", c.points < 0 ? signedPoints(c.points) : QString()}});
    }
    QStringList landing;
    if (const auto& l = m.landing) {
        QStringList parts{QStringLiteral("%1 fpm").arg(l->vsFpm),
                          QStringLiteral("%1.%2 G").arg(l->gHundredths / 100).arg(l->gHundredths % 100, 2, 10, QChar('0')),
                          l->bounces == 0   ? QStringLiteral("no bounce")
                          : l->bounces == 1 ? QStringLiteral("1 bounce")
                                            : QStringLiteral("%1 bounces").arg(l->bounces)};
        if (const auto pitch = blocktime::pitchUpTenths(*l)) {
            parts << QString::fromUtf8("pitch %1°").arg(*pitch / 10.0, 0, 'f', 1);
        }
        if (l->bankTenths) parts << QString::fromUtf8("bank %1°").arg(std::abs(*l->bankTenths) / 10.0, 0, 'f', 1);
        if (l->vrefKt) {
            const int off = l->iasKt - *l->vrefKt;
            parts << QStringLiteral("VREF %1%2").arg(off >= 0 ? "+" : "").arg(off);
        }
        parts << QStringLiteral("wind %1/%2 (%3 kt cross)")
                     .arg(l->windDirDeg, 3, 10, QChar('0'))
                     .arg(l->windKt)
                     .arg(s.crosswindKt.value_or(0));
        landing << parts.join(QString::fromUtf8(" · "));
        if (l->offCentrelineDm && l->offHeadingTenths) {
            landing << QString::fromUtf8("%1 m off the centerline, %2° off the heading (information)")
                           .arg(*l->offCentrelineDm / 10.0, 0, 'f', 1)
                           .arg(*l->offHeadingTenths / 10.0, 0, 'f', 1);
        }
    }
    const QString id = q(f.logFlightId);
    const auto w = written_.find(f.logFlightId);
    QString state = reviews_ ? reviews_->state(id) : (w != written_.end() ? "written" : "missing");
    QVariantMap review;
    if (w != written_.end()) {
        QStringList workOn;
        for (const std::string& item : w->second.workOn) workOn << q(item);
        review = {{"summary", q(w->second.summary)},
                  {"workOn", workOn},
                  {"landing", q(w->second.landing)},
                  {"atc", q(w->second.atc)}};
        state = "written";
    }
    // The checks under the six stages (D-235), in the stages' order.
    QVariantList stages;
    int passed = 0, missed = 0, notChecked = 0;
    for (int i = 0; i < 6; ++i) {
        const auto stage = static_cast<blocktime::Stage>(i);
        QVariantList stageChecks;
        for (const blocktime::CheckOutcome& c : s.checks) {
            if (c.stage != stage) continue;
            QString result;
            switch (c.state) {
                case blocktime::CheckState::Passed: result = QStringLiteral("Passed"); break;
                case blocktime::CheckState::Missed:
                    result = QStringLiteral("Missed") + (c.points < 0 ? QString::fromUtf8(" · ") + signedPoints(c.points) : QString());
                    break;
                case blocktime::CheckState::NotChecked: result = QStringLiteral("Not checked"); break;
            }
            stageChecks << QVariantMap{{"id", q(c.id)},
                                       {"shortLabel", q(c.shortLabel)},
                                       {"label", q(c.label)},
                                       {"state", c.state == blocktime::CheckState::Passed   ? QStringLiteral("passed")
                                                 : c.state == blocktime::CheckState::Missed ? QStringLiteral("missed")
                                                                                            : QStringLiteral("not_checked")},
                                       {"resultText", result},
                                       {"detail", q(c.detail)},
                                       {"rule", q(c.rule)}};
        }
        const std::string_view name = blocktime::stageName(stage);
        const QString stageText = QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size()));
        stages << QVariantMap{{"name", stageText},
                              {"checks", stageChecks},
                              {"emptyText", stageChecks.isEmpty() ? "Nothing scored in " + stageText.toLower() : QString()}};
    }
    for (const blocktime::CheckOutcome& c : s.checks) {
        passed += c.state == blocktime::CheckState::Passed;
        missed += c.state == blocktime::CheckState::Missed;
        notChecked += c.state == blocktime::CheckState::NotChecked;
    }
    QStringList counts{QStringLiteral("%1 passed").arg(passed)};
    if (missed > 0) counts << QStringLiteral("%1 missed").arg(missed);
    if (notChecked > 0) counts << QStringLiteral("%1 not checked").arg(notChecked);

    // The landing card (D-235, D-262).
    QVariantMap landingCard{{"logged", false}};
    if (const auto& l = m.landing) {
        const int stars = s.stars.value_or(0);
        QVariantList tiles;
        tiles << tile("SINK", q(blocktime::formatNumber(l->vsFpm)), "fpm", l->vsFpm > 240)
              << tile("G", QStringLiteral("%1.%2").arg(l->gHundredths / 100).arg(l->gHundredths % 100, 2, 10, QChar('0')))
              << tile("BOUNCE", l->bounces == 0 ? QStringLiteral("none") : QString::number(l->bounces), {}, l->bounces > 0);
        if (l->vrefKt) {
            const int off = l->iasKt - *l->vrefKt;
            tiles << tile("SPEED", QStringLiteral("VREF %1%2").arg(off >= 0 ? "+" : QString::fromUtf8("−")).arg(std::abs(off)));
        } else {
            tiles << tile("SPEED", QString::fromUtf8("—"));
        }
        const auto pitch = blocktime::pitchUpTenths(*l);
        tiles << tile("PITCH", pitch ? decimal1(*pitch / 10.0) + QString::fromUtf8("°") : QString::fromUtf8("—"))
              << tile("BANK", l->bankTenths ? decimal1(std::abs(*l->bankTenths) / 10.0) + QString::fromUtf8("°")
                                            : QString::fromUtf8("—"))
              << tile("WIND", QStringLiteral("%1/%2").arg(l->windDirDeg, 3, 10, QChar('0')).arg(l->windKt),
                      QStringLiteral("%1 kt cross").arg(s.crosswindKt.value_or(0)));
        const bool hasSpot = l->pastThresholdM.has_value();
        const int pastFt = hasSpot ? static_cast<int>(std::lround(*l->pastThresholdM * 3.28084)) : 0;
        QString caption = QStringLiteral("distance not measured on this flight");
        if (hasSpot) {
            caption = QString::fromUtf8("touchdown · ") + q(blocktime::thresholdDistanceText(*l->pastThresholdM));
            if (l->touchdownOffCentrelineDm && std::abs(*l->touchdownOffCentrelineDm) >= 10) {
                caption += QString::fromUtf8(" · ") + decimal1(std::abs(*l->touchdownOffCentrelineDm) / 10.0) +
                           (*l->touchdownOffCentrelineDm < 0 ? " m left" : " m right");
            }
        }
        const QVariantMap drawing{
            {"hasSpot", hasSpot},
            {"pastThresholdFt", pastFt},
            {"offCentrelineM", l->touchdownOffCentrelineDm ? *l->touchdownOffCentrelineDm / 10.0 : 0.0},
            {"offCentrelineAvgM", l->offCentrelineDm ? std::abs(*l->offCentrelineDm) / 10.0 : 0.0},
            {"aimFromFt", blocktime::kAimZoneFromFt},
            {"aimToFt", blocktime::kAimZoneToFt},
            {"lengthFt", pastFt > 2500 ? pastFt + 500 : 3000},
            {"caption", caption}};
        landingCard = {{"logged", true},
                       {"runwayText", l->runway.empty() ? QString() : "RUNWAY " + q(l->runway)},
                       {"stars", stars},
                       {"pointsText", s.landingPoints < 0 ? signedPoints(s.landingPoints) + " points" : QString()},
                       {"nextStarText", q(blocktime::nextStarText(*l, m.family))},
                       {"tiles", tiles},
                       {"drawing", drawing}};
    }
    QString reviewMore;
    if (w != written_.end()) {
        QStringList more;
        if (!w->second.landing.empty()) more << "Landing: " + q(w->second.landing);
        if (!w->second.atc.empty()) more << "ATC (information): " + q(w->second.atc);
        reviewMore = more.join("\n\n");
    }

    return {{"measured", true},
            {"breakdownText", q(blocktime::scoreBreakdown(s))},
            {"averageText", lastTenText_},
            {"countsText", counts.join(QString::fromUtf8(" · "))},
            {"stages", stages},
            {"landing", landingCard},
            {"reviewMore", reviewMore},
            {"scoreText", QString::number(s.score)},
            {"starsText", s.stars ? q(blocktime::starsText(*s.stars)) : QString()},
            {"landingPointsText", s.stars && s.landingPoints < 0 ? signedPoints(s.landingPoints) : QString()},
            {"checks", checks},
            {"landingLines", landing},
            {"reviewState", state},
            {"reviewError", reviews_ ? reviews_->error(id) : QString()},
            {"review", review}};
}

QVariantMap FlightListModel::summary(int row) const {
    if (row < 0 || row >= count()) return {};
    const blocktime::FlightView& f = flights_[static_cast<std::size_t>(row)];
    const QString arrow = QString::fromUtf8(" → ");
    QString title = airlineIcao_ + q(f.flightNumber) + QString::fromUtf8(" · ") + q(f.origin) + arrow + q(f.arrival);
    if (f.arrival != f.plannedDestination) title += " (planned " + q(f.plannedDestination) + ")";
    // The readouts over the map (D-263).
    const blocktime::FlightRecord* record = recordOf(f);
    const auto plan = blocktime::flightPlanFacts(db_, f.logFlightId);
    QVariantList readouts;
    for (const blocktime::Readout& r :
         blocktime::summaryReadouts(f, plan, record ? std::optional(record->distanceNm) : std::nullopt)) {
        readouts << QVariantMap{{"label", q(r.label)}, {"value", q(r.value)}, {"unit", q(r.unit)},
                                {"sub", q(r.sub)}, {"over", r.over}};
    }

    // The progress card: hours toward the next slot and the cash, as of this flight (D-263).
    const double after = blocktime::hoursFlownAsOf(db_, f.logFlightId).value_or(0.0);
    const blocktime::Progress progress = blocktime::progressFor(after - static_cast<double>(f.blockS) / 3600.0, after);
    const double span = progress.nextSlotHours - progress.slotFromHours;
    const double from = progress.allOpen || span <= 0 ? 1.0
                                                      : std::clamp((progress.hoursBefore - progress.slotFromHours) / span, 0.0, 1.0);
    const double share = progress.allOpen || span <= 0 ? 0.0
                                                       : std::clamp((progress.hoursAfter - progress.slotFromHours) / span, 0.0, 1.0) - from;
    const QVariantMap progressCard{{"hoursText", q(blocktime::progressHoursText(progress))},
                                   {"shareText", q(blocktime::progressShareText(progress))},
                                   {"slotText", q(blocktime::progressSlotText(progress))},
                                   {"fromFraction", from},
                                   {"shareFraction", share},
                                   {"cashText", q(blocktime::formatMoneyShort(blocktime::cashAfterFlight(db_, f.logFlightId)))},
                                   {"resultText", signedDollars(f.totalCents)},
                                   {"resultTone", f.totalCents < 0 ? QStringLiteral("loss") : QStringLiteral("income")}};
    QStringList milestones;
    for (const std::string& text : blocktime::flightMilestones(db_, f.logFlightId)) milestones << q(text);

    // The score card (D-235).
    QVariantMap scoreCard{{"measured", false}};
    if (const auto it = measurements_.find(f.logFlightId); it != measurements_.end()) {
        const blocktime::ScoredFlight scored = blocktime::scoreFlight(it->second);
        scoreCard = {{"measured", true},
                     {"scoreText", QString::number(scored.score)},
                     {"scoreFraction", scored.score / 100.0},
                     {"stars", scored.stars.value_or(0)},
                     {"hasLanding", it->second.landing.has_value()}};
        if (const auto& l = it->second.landing) {
            scoreCard["sinkText"] = QString::fromUtf8("−") + q(blocktime::formatNumber(l->vsFpm)) +
                                    QString::fromUtf8(" fpm · ") +
                                    QStringLiteral("%1.%2 G").arg(l->gHundredths / 100).arg(l->gHundredths % 100, 2, 10, QChar('0'));
            scoreCard["touchdownText"] = q(blocktime::touchdownLine(*l));
        }
    }

    // The money card: the settled lines, their workings and what moved since the dispatch report (D-235).
    const blocktime::SettledMoney settled = blocktime::settledMoney(db_, f);
    std::map<std::string, std::string> tags, notes;
    for (const blocktime::SettledChange& c : settled.changes) {
        tags[c.id] = c.tag;
        notes[c.id] = c.why;
    }
    const std::vector<blocktime::BoardRow> rows = blocktime::boardRows(settled.money);
    QVariantMap details, centers;
    centers[""] = moneyCenter(settled.money, "");
    for (const blocktime::BoardRow& r : rows) {
        const auto lines = settled.lines.find(r.id);
        QStringList working;
        if (lines != settled.lines.end()) {
            for (const std::string& l : lines->second) working << q(l);
        }
        const auto note = notes.find(r.id);
        const blocktime::MoneyLine* line = findMoneyLine(settled.money, r.id);  // the ledger's name, as dispatch shows it
        details[q(r.id)] = QVariantMap{{"label", r.id == "profit" ? (settled.money.totalCents < 0 ? QStringLiteral("Loss") : QStringLiteral("Profit"))
                                                                  : q(line ? line->label : r.label)},
                                       {"amountText", q(r.value)},
                                       {"tone", toneName(r.tone)},
                                       {"lines", working},
                                       {"note", note == notes.end() ? QString() : q(note->second)}};
        if (r.id != "profit") centers[q(r.id)] = moneyCenter(settled.money, r.id);
    }
    const QString settledSentence = QStringLiteral("What you were paid and charged, as settled at block in.");
    const QVariantMap money{
        {"rows", boardRowsToQml(rows, tags, true)},
        {"ring", ringToQml(settled.money)},
        {"details", details},
        {"centers", centers},
        {"hint", settled.changes.empty()
                     ? settledSentence + " Click a line to see how it was worked out."
                     : settledSentence + " Lines marked in amber moved from the dispatch report. Click one to see why."}};

    return {{"flightId", q(f.logFlightId)},
            {"title", title},
            {"readouts", readouts},
            {"progress", progressCard},
            {"milestones", milestones},
            {"scoreCard", scoreCard},
            {"money", money},
            {"dateText", date(f.blockOutAt)},
            {"outText", clock(f.blockOutAt)},
            {"inText", clock(f.blockInAt)},
            {"blockText", hMm(f.blockS)},
            {"fuelText", q(blocktime::formatNumber(f.fuelOutLb - f.fuelInLb)) + " lb used"},
            {"routeText", q(f.registration) + QString::fromUtf8(" · ") + q(f.typeCode) + QString::fromUtf8(" · ") +
                              kindLabel(f.kind)},
            {"income", moneyLinesToQml(f.income)},
            {"costs", moneyLinesToQml(f.costs)},
            {"totalText", q(blocktime::formatMoneyFull(f.totalCents))},
            {"parkedText", f.arrivalParking.empty() ? QString() : "Parked at " + q(f.arrivalParking)},
            {"debrief", debrief(f)},
            // Why the Replay button is greyed: the flight's log file isn't on this PC (D-175, D-224).
            {"replayNote", blocktime::replayLogAvailable(logDir_, f.logFlightId)
                               ? QString()
                               : "The log for " + q(blocktime::localDayMonth(f.blockOutAt)) +
                                     " is no longer on this PC"}};
}

void FlightListModel::replay(const QString& flightId) const {
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--replay"), flightId});
}

int FlightListModel::rowOf(const QString& flightId) const {
    for (int i = 0; i < count(); ++i) {
        if (q(flights_[static_cast<std::size_t>(i)].logFlightId) == flightId) return i;
    }
    return -1;
}
