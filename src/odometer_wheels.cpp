// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "odometer_wheels.h"

#include <QVariantMap>

using blocktime::CounterKind;

namespace {

CounterKind kindOf(const QString& kind) {
    if (kind == "mach") return CounterKind::Mach;
    if (kind == "gs") return CounterKind::Gs;
    if (kind == "alt") return CounterKind::Alt;
    if (kind == "fuel") return CounterKind::Fuel;
    if (kind == "time") return CounterKind::Time;
    return CounterKind::Ias;
}

}  // namespace

OdometerWheels::OdometerWheels(QObject* parent) : QObject(parent) { rebuild(); }

void OdometerWheels::setKind(const QString& kind) {
    if (kind == kind_) return;
    kind_ = kind;
    rebuild();
}

void OdometerWheels::setValue(double value) {
    if (value == value_) return;
    value_ = value;
    rebuild();
}

void OdometerWheels::rebuild() {
    QVariantList out;
    for (const blocktime::WheelState& w : blocktime::counterWheels(kindOf(kind_), value_)) {
        out << QVariantMap{{"fixed", w.fixed ? QString(QChar(w.fixed)) : QString()},
                           {"radix", w.radix},
                           {"position", w.position},
                           {"white", w.white},
                           {"carrying", w.carrying}};
    }
    wheels_ = out;
    emit wheelsChanged();
}
