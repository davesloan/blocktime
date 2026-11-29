// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Finds a flight that a killed recorder (or a power cut) left open in the event log, so the next start can
// close it as interrupted (D-048). A flight is never resumed (D-046). A flight never leaves its file (D-237), so only
// the newest flight file is read.

#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace blocktime {

// In the newest flight file under `eventsDir`, the last block_out, block_in or flight_interrupted line decides: a
// block_out means that flight is still open, and its flight_id is returned. Lines that don't parse (a torn last line,
// D-036) are skipped.
std::optional<std::string> findOpenFlight(const std::filesystem::path& eventsDir);

}  // namespace blocktime
