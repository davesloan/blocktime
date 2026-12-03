// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "odometer.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace blocktime {

namespace {

// A counter's wheels left to right: a digit is its radix, '.' or ':' a fixed wheel; whites: how many digit wheels on
// the right are cream.
struct Layout {
    std::string_view wheels;  // e.g. "aaaa": 'a' a radix-10 wheel, '6' a radix-6 wheel, '.' and ':' fixed
    int whites = 1;
};

Layout layoutOf(CounterKind kind) {
    switch (kind) {
        case CounterKind::Ias:
        case CounterKind::Gs: return {"aaaa", 1};
        case CounterKind::Mach: return {"a.aa", 1};
        case CounterKind::Alt: return {"aaaaaa", 2};
        case CounterKind::Fuel: return {"aaaaaa", 3};
        case CounterKind::Time: return {"aaa:6a", 1};
    }
    return {"aaaa", 1};
}

}  // namespace

std::vector<WheelState> counterWheels(CounterKind kind, double value) {
    const Layout layout = layoutOf(kind);
    std::vector<WheelState> wheels(layout.wheels.size());
    double capacity = 1;
    for (const char c : layout.wheels) {
        if (c == 'a') capacity *= 10;
        else if (c == '6') capacity *= 6;
    }
    double v = std::isfinite(value) ? std::clamp(value, 0.0, capacity - 1) : 0.0;

    // Right to left: the place value grows by each digit wheel's radix.
    double place = 1;
    int whitesLeft = layout.whites;
    for (std::size_t i = wheels.size(); i-- > 0;) {
        WheelState& w = wheels[i];
        const char c = layout.wheels[i];
        if (c == '.' || c == ':') {
            w.fixed = c;
            w.radix = 1;
            continue;
        }
        w.radix = c == '6' ? 6 : 10;
        w.white = whitesLeft-- > 0;
        const double digit = std::fmod(std::floor(v / place), w.radix);
        const double lower = std::fmod(v, place);  // what the wheels on the right show
        const double carry = place > 1 ? std::max(0.0, lower - (place - 1)) : lower;
        w.position = digit + carry;
        w.carrying = place > 1 && carry > 0;
        place *= w.radix;
    }
    return wheels;
}

}  // namespace blocktime
