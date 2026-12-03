// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The redesigned Live's odometer counters (docs/dashboard-redesign.md, milestone 20): where each wheel stands for a
// value. The rightmost digit wheel turns with the value; each wheel to its left turns only while every wheel on its
// right rolls from its top digit to 0, as on a car's mileage counter. Pure logic; QML draws the wheels.

#pragma once

#include <vector>

namespace blocktime {

enum class CounterKind { Ias, Mach, Gs, Alt, Fuel, Time };

struct WheelState {
    char fixed = 0;         // '.' or ':' for a fixed wheel (no digits, never turns); 0 otherwise
    int radix = 10;         // digits on the wheel (6 for TIME's minutes' tens)
    double position = 0;    // 0 <= position < radix: the digit showing, with the fraction rolled to the next
    bool white = false;     // a cream wheel
    bool carrying = false;  // rolling because of a carry: its pinion turns
};

// The wheels left to right for `value` in the counter's unit (kt; Mach × 100; ft; lb; minutes). Negative counts as 0;
// above capacity shows capacity. Digit wheel k (0 = rightmost) with place value P (the product of the radices to its
// right): digit = floor(v / P) mod radix, carry = max(0, (v mod P) - (P - 1)), position = digit + carry.
std::vector<WheelState> counterWheels(CounterKind kind, double value);

}  // namespace blocktime
