// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Journeys page's list (D-307, mockup m19 v4 screen 1): a card per journey with its name, start badge, layout,
// leg bar, progress, where it stands, a mini map of the loop and a status pill. Every text is made here.

#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "journey_store.h"

class JourneyListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString emptyText READ emptyText NOTIFY changed)

public:
    enum Role {
        JourneyIdRole = Qt::UserRole + 1,
        NameRole,
        StartIcaoRole,
        StartCityRole,
        LayoutNameRole,
        StateRole,
        PillTextRole,
        ProgressTextRole,
        DistanceTextRole,
        WhereTextRole,
        LegBarRole,
        MapLegsRole,
    };

    static constexpr double kMapWidth = 640, kMapHeight = 260, kMapMargin = 20;

    // blockMinutes: a complete journey's block time (the sum of its legs'), by journey id.
    explicit JourneyListModel(std::vector<blocktime::JourneyView> journeys,
                              std::map<std::int64_t, int> blockMinutes = {}, QObject* parent = nullptr);

    void reset(std::vector<blocktime::JourneyView> journeys, std::map<std::int64_t, int> blockMinutes = {});

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(journeys_.size()); }
    QString emptyText() const;  // "No journeys yet." or ""

    // The card's parts, public for tests.
    static QString stateName(blocktime::JourneyState state);
    static QString pillText(const blocktime::JourneyView& j);
    static QString progressText(const blocktime::JourneyView& j);
    QString distanceText(const blocktime::JourneyView& j) const;
    static QString whereText(const blocktime::JourneyView& j);
    static QVariantList legBar(const blocktime::JourneyView& j);   // {share, state, joinsPrevious} per leg
    static QVariantList mapLegs(const blocktime::JourneyView& j);  // {x1, y1, x2, y2, flown} in the map's box

signals:
    void changed();

private:
    std::vector<blocktime::JourneyView> journeys_;
    std::map<std::int64_t, int> blockMinutes_;
};
