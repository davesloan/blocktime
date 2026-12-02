// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "journey_list_model.h"

JourneyListModel::JourneyListModel(std::vector<blocktime::JourneyView> journeys, QObject* parent)
    : QAbstractListModel(parent), journeys_(std::move(journeys)) {}

void JourneyListModel::reset(std::vector<blocktime::JourneyView> journeys) {
    beginResetModel();
    journeys_ = std::move(journeys);
    endResetModel();
    emit changed();
}

int JourneyListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(journeys_.size());
}

QVariant JourneyListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= count()) return {};
    if (role == NameRole) return QString::fromStdString(journeys_[static_cast<std::size_t>(index.row())].name);
    return {};
}

QHash<int, QByteArray> JourneyListModel::roleNames() const { return {{NameRole, "name"}}; }

QString JourneyListModel::emptyText() const {
    if (journeys_.empty()) return QStringLiteral("No journeys yet. New Journey comes in the next version.");
    return journeys_.size() == 1 ? QStringLiteral("1 journey") : QStringLiteral("%1 journeys").arg(count());
}
