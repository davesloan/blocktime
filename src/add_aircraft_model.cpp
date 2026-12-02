// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "add_aircraft_model.h"

#include <algorithm>
#include <format>

#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QVariantMap>

#include "airframe_read.h"
#include "airline_queries.h"
#include "dates.h"
#include "money.h"

using namespace blocktime;

namespace {

struct TextField {
    const char* key;
    const char* label;
    std::string SimbriefReading::*member;
    bool required;
};
struct NumberField {
    const char* key;
    const char* label;
    std::optional<int> SimbriefReading::*member;
    const char* unit;
};

constexpr TextField kTextFields[] = {
    {"internalId", "Internal ID", &SimbriefReading::internalId, true},
    {"baseType", "Base type", &SimbriefReading::baseType, true},
};
constexpr NumberField kNumberFields[] = {
    {"maxPassengers", "Max passengers", &SimbriefReading::maxPassengers, ""},
    {"passengerWeightLb", "Passenger weight", &SimbriefReading::passengerWeightLb, "lb"},
    {"bagWeightLb", "Bag weight", &SimbriefReading::bagWeightLb, "lb"},
    {"emptyWeightLb", "Empty weight", &SimbriefReading::emptyWeightLb, "lb"},
    {"mzfwLb", "MZFW", &SimbriefReading::mzfwLb, "lb"},
    {"mtowLb", "MTOW", &SimbriefReading::mtowLb, "lb"},
    {"mlwLb", "MLW", &SimbriefReading::mlwLb, "lb"},
    {"maxFuelLb", "Max fuel", &SimbriefReading::maxFuelLb, "lb"},
    {"maxCargoLb", "Max cargo", &SimbriefReading::maxCargoLb, "lb"},
    {"minRunwayFt", "Min runway", &SimbriefReading::minRunwayFt, "ft"},
};

QString q(const std::string& s) { return QString::fromStdString(s); }

QString holdName(const std::string& hold) {
    if (hold == "main_deck") return QStringLiteral("Main deck");
    QString name = q(hold);
    name[0] = name[0].toUpper();
    return name;
}

int seatsOf(const CatalogAirframe& layout) {
    int total = 0;
    for (const Cabin& c : layout.cabins) total += c.seats;
    return total;
}

QString seatsText(const CatalogAirframe& layout) {
    return layout.cabins.empty() ? QStringLiteral("Freighter") : QStringLiteral("%1 seats").arg(seatsOf(layout));
}

}  // namespace

AddAircraftModel::AddAircraftModel(db::Database& db, const Catalog& catalog, std::filesystem::path ratesFile,
                                   ReviewClient& claude, std::function<Date()> today, QObject* parent)
    : QObject(parent),
      db_(db),
      catalog_(catalog),
      rates_(loadRates(ratesFile, nullptr).value_or(Rates{})),
      claude_(claude),
      today_(std::move(today)) {}

void AddAircraftModel::clear() {
    ++attempt_;  // an answer still on its way is dropped
    state_ = QStringLiteral("pick");
    readError_.clear();
    image_.clear();
    reading_ = {};
    layoutIndex_ = -1;
    flightNumber_.clear();
    delivery_ = QStringLiteral("factory");
    deliveryIcao_.clear();
    leaseError_.clear();
    emit changed();
}

void AddAircraftModel::newScreenshot() {
    if (state_ == "pick" || state_ == "ready") return;
    ++attempt_;
    state_ = QStringLiteral("empty");
    readError_.clear();
    image_.clear();
    reading_ = {};
    leaseError_.clear();
    emit changed();
}

void AddAircraftModel::readImage(const QByteArray& bytes, const QString& mediaType) {
    image_ = bytes;
    mediaType_ = mediaType;
    send();
}

void AddAircraftModel::readImageFile(const QUrl& file) {
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) {
        readError_ = QStringLiteral("Couldn't open %1.").arg(file.toLocalFile());
        emit changed();
        return;
    }
    const QString suffix = QFileInfo(f).suffix().toLower();
    readImage(f.readAll(), suffix == "png" ? QStringLiteral("image/png") : QStringLiteral("image/jpeg"));
}

void AddAircraftModel::readClipboard() {
    auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    const QImage image = app ? QGuiApplication::clipboard()->image() : QImage();
    if (image.isNull()) {
        readError_ = QStringLiteral("The clipboard has no picture. Copy the screenshot first (Win+Shift+S).");
        emit changed();
        return;
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    readImage(bytes, QStringLiteral("image/png"));
}

void AddAircraftModel::retry() {
    if (!image_.isEmpty()) send();
}

void AddAircraftModel::send() {
    if (state_ == "pick" || state_ == "ready") return;  // only a layout without its profile takes a screenshot
    leaseError_.clear();
    if (!claude_.hasKey()) {
        state_ = QStringLiteral("failed");
        readError_ = QStringLiteral("No claude_api_key in settings.json (README). Type the values in instead.");
        emit changed();
        return;
    }
    state_ = QStringLiteral("reading");
    readError_.clear();
    const int attempt = ++attempt_;
    emit changed();
    claude_.write(buildAirframeReadRequest(std::string_view(image_.constData(), static_cast<std::size_t>(image_.size())),
                                           mediaType_.toStdString()),
                  [this, attempt](int status, QByteArray body, QString networkError) {
                      if (attempt != attempt_) return;
                      if (status == 0) {
                          state_ = QStringLiteral("failed");
                          readError_ = QStringLiteral("Couldn't reach Claude: %1").arg(networkError);
                      } else if (const AirframeReadAnswer a = parseAirframeReadResponse(status, body.toStdString());
                                 a.reading) {
                          reading_ = *a.reading;
                          state_ = QStringLiteral("read");
                      } else {
                          state_ = QStringLiteral("failed");
                          readError_ = q(a.error);
                      }
                      emit changed();
                  });
}

void AddAircraftModel::setField(const QString& key, const QString& value) {
    leaseError_.clear();
    const std::string k = key.toStdString();
    for (const TextField& f : kTextFields) {
        if (k == f.key) {
            std::string text = value.trimmed().toStdString();
            if (k == "baseType") text = value.trimmed().toUpper().toStdString();
            reading_.*f.member = text;
        }
    }
    for (const NumberField& f : kNumberFields) {
        if (k != f.key) continue;
        QString digits = value;
        digits.remove(',').remove(' ');
        bool ok = false;
        const int n = digits.toInt(&ok);
        reading_.*f.member = ok && n >= 0 ? std::optional<int>(n) : std::nullopt;
    }
    emit changed();
}

std::optional<SimbriefProfile> AddAircraftModel::profileOf(const CatalogAirframe& layout) const {
    const auto id = layoutId(db_, layout.name);
    return id ? layoutProfile(db_, *id) : std::nullopt;
}

const CatalogType* AddAircraftModel::type() const { return layout() ? catalog_.type(layout()->typeCode) : nullptr; }

const CatalogAirframe* AddAircraftModel::layout() const {
    if (layoutIndex_ < 0 || layoutIndex_ >= static_cast<int>(catalog_.airframes.size())) return nullptr;
    return &catalog_.airframes[static_cast<std::size_t>(layoutIndex_)];
}

// Picking a layout starts its form again: a layout with its SimBrief profile is ready to lease, one without asks for
// the screenshot (D-304).
void AddAircraftModel::setLayoutIndex(int index) {
    if (index < 0 || index >= static_cast<int>(catalog_.airframes.size())) return;
    ++attempt_;
    layoutIndex_ = index;
    image_.clear();
    reading_ = {};
    readError_.clear();
    leaseError_.clear();
    state_ = profileOf(*layout()) ? QStringLiteral("ready") : QStringLiteral("empty");
    emit changed();
}

void AddAircraftModel::setFlightNumber(const QString& number) {
    flightNumber_ = number.trimmed();
    leaseError_.clear();
    emit changed();
}

void AddAircraftModel::setDelivery(const QString& delivery) {
    delivery_ = delivery == "instant" ? QStringLiteral("instant") : QStringLiteral("factory");
    leaseError_.clear();
    emit changed();
}

void AddAircraftModel::setDeliveryIcao(const QString& icao) {
    deliveryIcao_ = icao.trimmed().toUpper();
    leaseError_.clear();
    emit changed();
}

QVariantList AddAircraftModel::fields() const {
    QVariantList out;
    for (const TextField& f : kTextFields) {
        const std::string& value = reading_.*f.member;
        out.push_back(QVariantMap{{"key", f.key}, {"label", f.label}, {"value", q(value)},
                                  {"missing", f.required && value.empty()}, {"unit", ""}});
    }
    for (const NumberField& f : kNumberFields) {
        const std::optional<int>& value = reading_.*f.member;
        out.push_back(QVariantMap{{"key", f.key}, {"label", f.label},
                                  {"value", value ? q(formatNumber(*value)) : QString()}, {"missing", !value},
                                  {"unit", f.unit}});
    }
    return out;
}

// What the screenshot says against the picked layout: its type's base type and its seats.
QVariantList AddAircraftModel::checks() const {
    if ((state_ != "read" && state_ != "failed") || !layout() || !type()) return {};
    QVariantList out;
    const QString base = q(reading_.baseType);
    const auto& bases = type()->simbriefBaseTypes;
    if (base.isEmpty()) {
        out.push_back(QVariantMap{{"ok", false}, {"text", "Base type not read yet"}});
    } else if (std::find(bases.begin(), bases.end(), reading_.baseType) == bases.end()) {
        out.push_back(QVariantMap{{"ok", false},
                                  {"text", QStringLiteral("SimBrief's base type %1 isn't a %2").arg(base, q(type()->code))}});
    } else {
        out.push_back(QVariantMap{{"ok", true}, {"text", QStringLiteral("%1 is a %2").arg(base, q(type()->code))}});
    }
    const int seats = seatsOf(*layout());
    if (!reading_.maxPassengers) {
        out.push_back(QVariantMap{{"ok", false}, {"text", "Max Passengers not read yet"}});
    } else if (*reading_.maxPassengers != seats) {
        out.push_back(QVariantMap{{"ok", false}, {"text", QStringLiteral("SimBrief says %1 seats; the %2 has %3")
                                                              .arg(*reading_.maxPassengers)
                                                              .arg(q(layout()->name))
                                                              .arg(seats)}});
    } else {
        out.push_back(QVariantMap{{"ok", true}, {"text", QStringLiteral("SimBrief's %1 seats match the layout").arg(seats)}});
    }
    return out;
}

// Every layout in the aircraft files, with whether it has its SimBrief profile yet.
QVariantList AddAircraftModel::layouts() const {
    QVariantList out;
    for (const CatalogAirframe& l : catalog_.airframes) {
        const auto profile = profileOf(l);
        const QString state = profile ? QStringLiteral("profile read %1").arg(q(profile->readAt.substr(0, 10)))
                                      : QStringLiteral("needs a SimBrief screenshot");
        out.push_back(QVariantMap{{"name", q(l.name)},
                                  {"detail", seatsText(l) + QStringLiteral(" · ") + state},
                                  {"hasProfile", profile.has_value()}});
    }
    return out;
}

QString AddAircraftModel::profileText() const {
    if (state_ != "ready" || !layout()) return {};
    const auto profile = profileOf(*layout());
    if (!profile) return {};
    const auto read = parseDate(profile->readAt.substr(0, 10));
    return QStringLiteral("SimBrief profile %1, read %2. Every ship of the %3 flies it; no screenshot needed.")
        .arg(q(profile->internalId), read ? q(formatDayMonthYear(*read)) : q(profile->readAt), q(layout()->name));
}

// The holds: the profile's in "ready", else the layout's shares split from the screenshot's Max Cargo.
QVariantList AddAircraftModel::holds() const {
    QVariantList out;
    if (!layout()) return out;
    std::vector<Hold> holds;
    if (state_ == "ready") {
        if (const auto id = layoutId(db_, layout()->name)) holds = layoutHolds(db_, *id);
    } else if (reading_.maxCargoLb) {
        holds = holdsForMaxCargo(layout()->holds, *reading_.maxCargoLb);
    }
    for (const Hold& h : holds) {
        out.push_back(QVariantMap{{"name", holdName(h.hold)}, {"lb", q(formatNumber(h.maxLb))}, {"share", h.maxLb}});
    }
    return out;
}

QString AddAircraftModel::holdsText() const {
    if (state_ == "ready" || !layout() || !reading_.maxCargoLb) return {};
    QStringList shares;
    for (const Hold& h : layout()->holds) shares.push_back(q(formatNumber(h.maxLb)));
    return QStringLiteral("SimBrief's %1 lb Max Cargo, shared %2 like the layout")
        .arg(q(formatNumber(*reading_.maxCargoLb)), shares.join(QStringLiteral(" : ")));
}

QString AddAircraftModel::factoryText() const {
    const CatalogType* t = type();
    if (!t) return QStringLiteral("Fly it from the factory");
    db::Statement s(db_, "SELECT name FROM airport WHERE icao_code = ?");
    s.bind(1, t->factoryIcao);
    const QString name = s.next() ? q(s.text(0)) : QString();
    return name.isEmpty() ? QStringLiteral("Fly it from %1").arg(q(t->factoryIcao))
                          : QStringLiteral("Fly it from %1 (%2)").arg(name, q(t->factoryIcao));
}

QString AddAircraftModel::deliveryCheck() const {
    if (delivery_ != "instant" || deliveryIcao_.size() != 4) return {};
    const CatalogType* t = type();
    if (t && deliveryIcao_.toStdString() == t->factoryIcao) return QStringLiteral("That's the factory: delivered there free.");
    db::Statement s(db_, "SELECT name, longest_runway_ft FROM airport WHERE icao_code = ?");
    s.bind(1, deliveryIcao_.toStdString());
    if (!s.next()) return QStringLiteral("%1 isn't in the airport data.").arg(deliveryIcao_);
    QString text = QStringLiteral("%1 · longest runway %2 ft").arg(q(s.text(0)), q(formatNumber(s.integer(1))));
    if (t) {
        if (const auto nm = airportDistanceNm(db_, t->factoryIcao, deliveryIcao_.toStdString())) {
            text += QStringLiteral(" · %1 nm from %2").arg(q(formatNumber(std::llround(*nm))), q(t->factoryIcao));
        }
    }
    return text;
}

QVariantList AddAircraftModel::leaseLines() const {
    QVariantList out;
    const CatalogType* t = type();
    if (!t) return out;
    // Nothing is charged at lease: the lease is a line on each flight (D-284), and instant delivery is free (D-287).
    out.push_back(QVariantMap{{"label", "Lease"},
                              {"amount", q(formatMoneyFull(t->hourlyLeaseCents) + " per block hour")}});
    if (delivery_ == "instant") out.push_back(QVariantMap{{"label", "Instant delivery"}, {"amount", "Free"}});
    return out;
}

LeaseRequest AddAircraftModel::request() const {
    // Only a layout without its SimBrief profile sends the screenshot's values (D-304).
    std::optional<SimbriefReading> reading;
    if (state_ != "ready") reading = reading_;
    LeaseRequest r{std::move(reading), type(), layout(), flightNumber_.toStdString(), std::nullopt, today_()};
    if (delivery_ == "instant") r.instantDeliveryIcao = deliveryIcao_.toStdString();
    return r;
}

QString AddAircraftModel::refusal() const {
    if (state_ == "pick" || !layout()) return QStringLiteral("Pick a layout.");
    if (state_ == "empty") return QStringLiteral("Drop the %1's SimBrief profile screenshot first.").arg(q(layout()->name));
    if (state_ == "reading") return QStringLiteral("Reading the screenshot…");
    if (!leaseError_.isEmpty()) return leaseError_;
    if (delivery_ == "instant" && deliveryIcao_.isEmpty()) return QStringLiteral("Type the airport to deliver it to.");
    return q(leaseRefusal(db_, request(), rates_));
}

bool AddAircraftModel::canRetry() const { return state_ == "failed" && claude_.hasKey() && !image_.isEmpty(); }

QString AddAircraftModel::leaseButtonText() const {
    return layout() ? QStringLiteral("Lease a %1").arg(q(layout()->name)) : QStringLiteral("Lease");
}

bool AddAircraftModel::lease() {
    const LeaseResult result = leaseAirplane(db_, request(), rates_);
    if (!result.airplaneId) {
        leaseError_ = q(result.refusal);
        emit changed();
        return false;
    }
    const auto airplaneId = static_cast<int>(*result.airplaneId);
    clear();
    emit leased(airplaneId);
    return true;
}
