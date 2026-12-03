// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One odometer counter's wheels for QML (docs/dashboard-redesign.md, milestone 20): the QML glides `value` from one
// sample to the next and draws `wheels`; the carry rule is odometer.h's.

#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "odometer.h"

class OdometerWheels : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString kind READ kind WRITE setKind NOTIFY wheelsChanged)  // "ias", "mach", "gs", "alt", "fuel", "time"
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY wheelsChanged)  // in the counter's unit
    // [{fixed: "." | ":" | "", radix, position, white, carrying}], left to right
    Q_PROPERTY(QVariantList wheels READ wheels NOTIFY wheelsChanged)

public:
    explicit OdometerWheels(QObject* parent = nullptr);

    QString kind() const { return kind_; }
    void setKind(const QString& kind);
    double value() const { return value_; }
    void setValue(double value);
    QVariantList wheels() const { return wheels_; }

signals:
    void wheelsChanged();

private:
    void rebuild();

    QString kind_ = QStringLiteral("ias");
    double value_ = 0;
    QVariantList wheels_;
};
