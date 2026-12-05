// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ledger_model.h"

#include <utility>

#include "dates.h"

LedgerModel::LedgerModel(std::vector<blocktime::LedgerView> lines, blocktime::Cents cash, QObject* parent)
    : QAbstractListModel(parent), lines_(std::move(lines)), cash_(cash) {
    rebuild();
}

void LedgerModel::rebuild() {
    rows_.clear();
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        rows_.push_back({i});
        if (!lines_[i].legs.empty() && expanded_.contains(lines_[i].groupKey))
            for (int leg = 0; leg < static_cast<int>(lines_[i].legs.size()); ++leg) rows_.push_back({i, leg});
    }
}

void LedgerModel::toggle(int row) {
    if (row < 0 || row >= rowCount()) return;
    const Row r = rows_[static_cast<std::size_t>(row)];
    const blocktime::LedgerView& line = lines_[r.line];
    if (r.leg >= 0 || line.legs.empty()) return;
    beginResetModel();
    if (!expanded_.erase(line.groupKey)) expanded_.insert(line.groupKey);
    rebuild();
    endResetModel();
}

void LedgerModel::reset(std::vector<blocktime::LedgerView> lines, blocktime::Cents cash) {
    beginResetModel();
    lines_ = std::move(lines);
    cash_ = cash;
    rebuild();
    endResetModel();
    emit changed();
}

int LedgerModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant LedgerModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= rowCount()) return {};
    const Row r = rows_[static_cast<std::size_t>(index.row())];
    const blocktime::LedgerView& line = lines_[r.line];
    if (r.leg >= 0) {
        const blocktime::LedgerLeg& leg = line.legs[static_cast<std::size_t>(r.leg)];
        switch (role) {
        case DateRole: return QString();
        case TextRole: return QString::fromStdString(leg.text);
        case AmountRole: return QString::fromStdString(blocktime::formatMoneyFull(leg.netCents));
        case IncomeRole: return leg.netCents > 0;
        case KindRole: return QStringLiteral("leg");
        case ExpandedRole: return false;
        default: return {};
        }
    }
    switch (role) {
    case DateRole: {
        if (!line.date.empty()) return QString::fromStdString(line.date);
        // Built by hand (tests): posted_at's first 10 characters are its UTC date.
        const auto date = blocktime::parseDate(std::string_view(line.postedAt).substr(0, 10));
        return date ? QString::fromStdString(blocktime::formatDayMonthYear(*date)) : QString();
    }
    case TextRole: return QString::fromStdString(line.text);
    case AmountRole: return QString::fromStdString(blocktime::formatMoneyFull(line.amountCents));
    case IncomeRole: return line.amountCents > 0;
    case KindRole: return line.legs.empty() ? QStringLiteral("line") : QStringLiteral("group");
    case ExpandedRole: return !line.legs.empty() && expanded_.contains(line.groupKey);
    default: return {};
    }
}

QHash<int, QByteArray> LedgerModel::roleNames() const {
    return {{DateRole, "date"},     {TextRole, "text"}, {AmountRole, "amount"},
            {IncomeRole, "income"}, {KindRole, "kind"}, {ExpandedRole, "expanded"}};
}

QString LedgerModel::cashShort() const { return QString::fromStdString(blocktime::formatMoneyShort(cash_)); }

QString LedgerModel::cashFull() const { return QString::fromStdString(blocktime::formatMoneyFull(cash_)); }
