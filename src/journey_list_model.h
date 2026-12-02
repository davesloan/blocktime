// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Journeys page's model (D-307). In 19a only its count and one line of text; 19b grows it into the list.

#pragma once

#include <vector>

#include <QAbstractListModel>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "journey_store.h"

class JourneyListModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the app")
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString emptyText READ emptyText NOTIFY changed)

public:
    enum Role { NameRole = Qt::UserRole + 1 };

    explicit JourneyListModel(std::vector<blocktime::JourneyView> journeys, QObject* parent = nullptr);

    void reset(std::vector<blocktime::JourneyView> journeys);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return static_cast<int>(journeys_.size()); }
    // "No journeys yet. New Journey comes in the next version." or "2 journeys" (19b replaces it with the list).
    QString emptyText() const;

signals:
    void changed();

private:
    std::vector<blocktime::JourneyView> journeys_;
};
