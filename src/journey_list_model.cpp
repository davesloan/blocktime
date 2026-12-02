// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_list_model.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <QStringList>

#include "money.h"
#include "ship_name.h"

namespace {

QString nm(double distance) {
    return QString::fromStdString(blocktime::formatNumber(static_cast<std::int64_t>(distance + 0.5)));
}

QString text(const std::string& s) { return QString::fromStdString(s); }

}  // namespace

JourneyListModel::JourneyListModel(std::vector<blocktime::JourneyView> journeys, std::map<std::int64_t, int> blockMinutes,
                                   QObject* parent)
    : QAbstractListModel(parent), journeys_(std::move(journeys)), blockMinutes_(std::move(blockMinutes)) {}

void JourneyListModel::reset(std::vector<blocktime::JourneyView> journeys, std::map<std::int64_t, int> blockMinutes) {
    beginResetModel();
    journeys_ = std::move(journeys);
    blockMinutes_ = std::move(blockMinutes);
    endResetModel();
    emit changed();
}

int JourneyListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(journeys_.size());
}

QVariant JourneyListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= count()) return {};
    const blocktime::JourneyView& j = journeys_[static_cast<std::size_t>(index.row())];
    switch (role) {
        case JourneyIdRole: return QVariant::fromValue<qint64>(j.id);
        case NameRole: return text(j.name);
        case StartIcaoRole: return text(j.startIcao);
        case StartCityRole: return text(j.startCity);
        case LayoutNameRole: return text(j.layoutName);
        case StateRole: return stateName(j.state);
        case PillTextRole: return pillText(j);
        case ProgressTextRole: return progressText(j);
        case DistanceTextRole: return distanceText(j);
        case WhereTextRole: return whereText(j);
        case LegBarRole: return legBar(j);
        case MapLegsRole: return mapLegs(j);
        default: return {};
    }
}

QHash<int, QByteArray> JourneyListModel::roleNames() const {
    return {{JourneyIdRole, "journeyId"},       {NameRole, "name"},
            {StartIcaoRole, "startIcao"},       {StartCityRole, "startCity"},
            {LayoutNameRole, "layoutName"},     {StateRole, "journeyState"},
            {PillTextRole, "pillText"},         {ProgressTextRole, "progressText"},
            {DistanceTextRole, "distanceText"}, {WhereTextRole, "whereText"},
            {LegBarRole, "legBar"},             {MapLegsRole, "mapLegs"}};
}

QString JourneyListModel::emptyText() const {
    return journeys_.empty() ? QStringLiteral("No journeys yet.") : QString();
}

QString JourneyListModel::stateName(blocktime::JourneyState state) {
    switch (state) {
        case blocktime::JourneyState::Flying: return QStringLiteral("flying");
        case blocktime::JourneyState::Paused: return QStringLiteral("paused");
        case blocktime::JourneyState::Planned: return QStringLiteral("planned");
        case blocktime::JourneyState::Complete: return QStringLiteral("complete");
    }
    return {};
}

QString JourneyListModel::pillText(const blocktime::JourneyView& j) {
    switch (j.state) {
        case blocktime::JourneyState::Flying:
            return QStringLiteral("Flying · %1").arg(text(blocktime::shipLabel(j.airplaneId.value_or(0))));
        case blocktime::JourneyState::Paused:
            if (!j.nextLeg) return QStringLiteral("Paused");
            return QStringLiteral("Paused at %1").arg(text(j.legs[*j.nextLeg].originIcao));
        case blocktime::JourneyState::Planned: return QStringLiteral("Planned");
        case blocktime::JourneyState::Complete: return QStringLiteral("Complete · ready for rotation");
    }
    return {};
}

QString JourneyListModel::progressText(const blocktime::JourneyView& j) {
    const auto n = static_cast<int>(j.legs.size());
    if (j.state == blocktime::JourneyState::Planned) return QStringLiteral("%1 legs").arg(n);
    return QStringLiteral("%1 of %2 legs").arg(j.legsFlown()).arg(n);
}

QString JourneyListModel::distanceText(const blocktime::JourneyView& j) const {
    switch (j.state) {
        case blocktime::JourneyState::Planned: return QStringLiteral(" · %1 nm").arg(nm(j.totalNm()));
        case blocktime::JourneyState::Complete: {
            QString out = QStringLiteral(" · %1 nm").arg(nm(j.totalNm()));
            if (const auto it = blockMinutes_.find(j.id); it != blockMinutes_.end()) {
                out += QStringLiteral(" · %1:%2 block").arg(it->second / 60).arg(it->second % 60, 2, 10, QChar('0'));
            }
            return out;
        }
        case blocktime::JourneyState::Flying:
        case blocktime::JourneyState::Paused: {
            double flown = 0;
            for (const blocktime::JourneyLegView& l : j.legs) flown += l.flightId ? l.distanceNm : 0;
            return QStringLiteral(" · %1 of %2 nm").arg(nm(flown), nm(j.totalNm()));
        }
    }
    return {};
}

QString JourneyListModel::whereText(const blocktime::JourneyView& j) {
    switch (j.state) {
        case blocktime::JourneyState::Flying: {
            if (!j.nextLeg) return {};
            const blocktime::JourneyLegView& next = j.legs[*j.nextLeg];
            return QStringLiteral("At %1 %2 · next %1 → %3")
                .arg(text(next.originIcao), text(next.originCity), text(next.destinationIcao));
        }
        case blocktime::JourneyState::Paused:
            if (!j.nextLeg) return {};
            return QStringLiteral("Any %1 at %2 can resume it").arg(text(j.layoutName), text(j.legs[*j.nextLeg].originIcao));
        case blocktime::JourneyState::Planned: {
            QStringList starts;
            for (const blocktime::JourneyLegView& l : j.legs) {
                if (!l.connecting && !starts.contains(text(l.originIcao))) starts << text(l.originIcao);
            }
            if (starts.size() > 3) return QStringLiteral("Can start at any of %1 airports").arg(starts.size());
            QString list;
            for (qsizetype i = 0; i < starts.size(); ++i) {
                if (i > 0) list += i + 1 == starts.size() ? QStringLiteral(" or ") : QStringLiteral(", ");
                list += starts[i];
            }
            return QStringLiteral("Can start at %1").arg(list);
        }
        case blocktime::JourneyState::Complete: {
            QStringList visited{text(j.startIcao)};
            for (const blocktime::JourneyLegView& l : j.legs) {
                if (!visited.contains(text(l.destinationIcao))) visited << text(l.destinationIcao);
            }
            return visited.join(QStringLiteral(" · "));
        }
    }
    return {};
}

QVariantList JourneyListModel::legBar(const blocktime::JourneyView& j) {
    QVariantList out;
    const double total = j.totalNm();
    for (std::size_t i = 0; i < j.legs.size(); ++i) {
        const blocktime::JourneyLegView& l = j.legs[i];
        const QString state = l.flightId    ? QStringLiteral("flown")
                              : j.nextLeg == i ? QStringLiteral("next")
                                               : QStringLiteral("todo");
        out << QVariantMap{{"share", total > 0 ? l.distanceNm / total : 1.0 / static_cast<double>(j.legs.size())},
                           {"state", state},
                           {"joinsPrevious", l.connecting}};
    }
    return out;
}

QVariantList JourneyListModel::mapLegs(const blocktime::JourneyView& j) {
    if (j.legs.empty()) return {};
    // Longitudes unwrapped leg by leg, so a leg across the antimeridian stays short (Review Focus 4).
    struct Point {
        double lat, lon;
    };
    std::vector<std::pair<Point, Point>> legs;
    double lon = j.legs.front().originLon;
    double minLat = 90, maxLat = -90;
    for (const blocktime::JourneyLegView& l : j.legs) {
        double to = l.destLon;
        while (to - lon > 180) to -= 360;
        while (to - lon < -180) to += 360;
        legs.push_back({{l.originLat, lon}, {l.destLat, to}});
        minLat = std::min({minLat, l.originLat, l.destLat});
        maxLat = std::max({maxLat, l.originLat, l.destLat});
        lon = to;
    }
    const double k = std::cos((minLat + maxLat) / 2 * std::numbers::pi / 180);
    const auto px = [&](const Point& p) { return p.lon * k; };
    const auto py = [&](const Point& p) { return -p.lat; };
    double x0 = px(legs[0].first), x1 = x0, y0 = py(legs[0].first), y1 = y0;
    for (const auto& [a, b] : legs) {
        for (const Point& p : {a, b}) {
            x0 = std::min(x0, px(p));
            x1 = std::max(x1, px(p));
            y0 = std::min(y0, py(p));
            y1 = std::max(y1, py(p));
        }
    }
    const double w = kMapWidth - 2 * kMapMargin, h = kMapHeight - 2 * kMapMargin;
    const double spanX = x1 - x0, spanY = y1 - y0;
    const double scale = spanX <= 0 && spanY <= 0 ? 1
                         : spanX <= 0            ? h / spanY
                         : spanY <= 0            ? w / spanX
                                                 : std::min(w / spanX, h / spanY);
    const double offX = (kMapWidth - spanX * scale) / 2, offY = (kMapHeight - spanY * scale) / 2;
    QVariantList out;
    for (std::size_t i = 0; i < legs.size(); ++i) {
        const auto& [a, b] = legs[i];
        out << QVariantMap{{"x1", offX + (px(a) - x0) * scale}, {"y1", offY + (py(a) - y0) * scale},
                           {"x2", offX + (px(b) - x0) * scale}, {"y2", offY + (py(b) - y0) * scale},
                           {"flown", j.legs[i].flightId.has_value()}};
    }
    return out;
}
