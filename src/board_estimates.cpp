// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "board_estimates.h"

#include <algorithm>

namespace blocktime {

std::vector<EstimateOut> estimateLegs(std::optional<std::chrono::sys_seconds> freeAt,
                                      const std::vector<EstimateIn>& legs) {
    std::vector<EstimateOut> out;
    out.reserve(legs.size());
    for (const EstimateIn& leg : legs) {
        auto departs = leg.scheduledOut;
        if (freeAt) departs = std::max(departs, *freeAt + std::chrono::seconds(leg.groundBeforeS));
        const auto arrives = departs + (leg.scheduledIn - leg.scheduledOut);
        out.push_back({departs, arrives});
        freeAt = arrives;
    }
    return out;
}

}  // namespace blocktime
