// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ship_name.h"

#include <gtest/gtest.h>

using namespace blocktime;

TEST(ShipName, Formats) {
    EXPECT_EQ(shipName(4, "737-800 Economy"), "Ship 4 (737-800 Economy)");
    EXPECT_EQ(shipLabel(12), "Ship 12");
}
