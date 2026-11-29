// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One event log line read back (D-060): what the readers hand around.

#pragma once

#include <chrono>
#include <string>

#include <nlohmann/json.hpp>

namespace blocktime {

struct LogLine {
    std::chrono::system_clock::time_point ts;  // when the line was written (telemetry has no data.time)
    std::string type;
    nlohmann::json data;
};

}  // namespace blocktime
