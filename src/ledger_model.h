// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Money screen: the ledger lines, newest first, and the cash in its short and full forms (D-080). A rotation's day
// of background legs is one group row; toggling it shows its legs as rows under it (D-337).

#pragma once

#include <set>
#include <string>
#include <vector>

#include <QAbstractListModel>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "airline_queries.h"
#include "money.h"

class LedgerModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(QString cashShort READ cashShort NOTIFY changed)
    Q_PROPERTY(QString cashFull READ cashFull NOTIFY changed)

public:
    enum Role { DateRole = Qt::UserRole + 1, TextRole, AmountRole, IncomeRole, KindRole, ExpandedRole };

    LedgerModel(std::vector<blocktime::LedgerView> lines, blocktime::Cents cash, QObject* parent = nullptr);

    void reset(std::vector<blocktime::LedgerView> lines, blocktime::Cents cash);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Opens or closes a group row's legs; other rows ignore it.
    Q_INVOKABLE void toggle(int row);

    QString cashShort() const;
    QString cashFull() const;

signals:
    void changed();

private:
    struct Row {
        std::size_t line;
        int leg = -1;  // -1: the line (or group) itself
    };
    void rebuild();

    std::vector<blocktime::LedgerView> lines_;
    std::vector<Row> rows_;
    std::set<std::string> expanded_;  // group keys
    blocktime::Cents cash_ = 0;
};
