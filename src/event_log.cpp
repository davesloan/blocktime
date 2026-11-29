// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "event_log.h"

#include "data_dir.h"
#include "flight_logs.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <format>
#include <fstream>
#include <iostream>
#include <sstream>

namespace blocktime {

std::string formatUtc(std::chrono::system_clock::time_point t) {
    return std::format("{:%FT%T}Z", std::chrono::floor<std::chrono::milliseconds>(t));
}

std::string utcTimestamp() { return formatUtc(std::chrono::system_clock::now()); }

std::optional<std::chrono::system_clock::time_point> parseUtc(std::string_view iso) {
    if (iso.size() < 20 || iso.back() != 'Z') return std::nullopt;
    std::istringstream in{std::string(iso)};
    std::chrono::sys_time<std::chrono::milliseconds> t;
    in >> std::chrono::parse("%FT%TZ", t);
    if (in.fail()) return std::nullopt;
    return t;
}

namespace {

// For error messages: UTF-8 bytes, which never throw (unlike path::string()).
std::string printable(const std::filesystem::path& p) {
    const std::u8string u8 = p.u8string();
    return {u8.begin(), u8.end()};
}

// A line's ts without parsing its JSON: write() puts it first, as {"ts":"…",…}. nullopt in any other form.
std::optional<std::chrono::system_clock::time_point> leadingTs(std::string_view text) {
    constexpr std::string_view prefix = R"({"ts":")";
    if (!text.starts_with(prefix)) return std::nullopt;
    const auto end = text.find('"', prefix.size());
    if (end == std::string_view::npos) return std::nullopt;
    return parseUtc(text.substr(prefix.size(), end - prefix.size()));
}

std::string compact(std::string_view ts, std::string_view type, const nlohmann::json& data) {
    nlohmann::ordered_json line;
    line["ts"] = ts;
    line["type"] = type;
    line["data"] = data;
    // Sim strings are not guaranteed to be UTF-8; replace bad bytes instead of throwing.
    return line.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

}  // namespace

std::vector<std::string> leadInLines(const std::filesystem::path& eventsDir) {
    std::optional<std::chrono::system_clock::time_point> since;
    if (const auto flights = flightLogFiles(eventsDir); !flights.empty()) {
        if (const auto last = lastLogLine(flights.back().path)) since = last->ts;
    }
    const std::string fromDay = since ? formatUtc(*since).substr(0, 10) : std::string();
    std::vector<std::string> out;
    for (const auto& file : betweenLogFiles(eventsDir)) {
        // between-YYYY-MM-DD.jsonl: a day before the last flight's end holds nothing after it.
        if (since && file.filename().string().substr(8, 10) < fromDay) continue;
        std::ifstream in(file, std::ios::binary);
        for (std::string text; std::getline(in, text);) {
            if (!text.empty() && text.back() == '\r') text.pop_back();
            const auto ts = leadingTs(text);
            // At or after: a between line in the same millisecond as the flight's last line came after it (that line
            // closed the flight file).
            if (ts && (!since || *ts >= *since)) out.push_back(std::move(text));
        }
    }
    return out;
}

std::filesystem::path EventLog::defaultDir() { return dataDir() / L"events"; }

EventLog::EventLog(std::filesystem::path dir) : dir_(std::move(dir)) {
    const auto flights = flightLogFiles(dir_);
    if (flights.empty()) return;
    const auto last = lastLogLine(flights.back().path);
    if (last && last->type == "flight_finished") return;
    inFlight_ = true;
    path_ = flights.back().path;
    plannedFlightId_ = flights.back().plannedFlightId;
}

bool EventLog::openFile(const std::filesystem::path& file) {
    if (out_.is_open() && file == path_) return true;
    out_.close();
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    path_ = file;
    // MSVC's ofstream opens with sharing allowed, so the Flights screen (D-060) can read while we append.
    out_.open(path_, std::ios::out | std::ios::app | std::ios::binary);
    if (!out_) {
        std::cerr << "ERROR: cannot open event log " << printable(path_) << "\n";
        return false;
    }
    // If a crash left a torn last line, start on a fresh line so our first event isn't glued to it (D-036).
    std::error_code sizeEc;
    if (const auto size = std::filesystem::file_size(path_, sizeEc); !sizeEc && size > 0) {
        std::ifstream in(path_, std::ios::binary);
        char last = '\n';
        if (in.seekg(-1, std::ios::end) && in.get(last) && last != '\n') out_ << '\n';
    }
    return true;
}

bool EventLog::writeLine(const std::string& text) {
    out_ << text << '\n';
    out_.flush();
    if (!out_) {
        std::cerr << "ERROR: failed writing event log " << printable(path_) << "\n";
        out_.close();
        return false;
    }
    return true;
}

bool EventLog::beginFlight(const std::string& ts, const nlohmann::json& data) {
    if (inFlight_) {
        // Start Recording without an end for the last flight (D-253): it ends here.
        nlohmann::json finished{{"planned_flight_id", plannedFlightId_.value_or(0)},
                                {"flight_id", lastFlightId_},
                                {"reason", "next_start"}};
        if (!openFile(path_) || !writeLine(compact(ts, "flight_finished", finished))) return false;
        out_.close();
        inFlight_ = false;
    }
    std::optional<std::int64_t> planned;
    if (const auto it = data.find("planned_flight_id"); it != data.end() && it->is_number_integer()) {
        planned = it->get<std::int64_t>();
    }
    // Named for this line's time, even when the lead-in's older lines come first: the planned flight's file is found
    // by a start at or after the plan (flightLogForPlanned). Another flight file in the same second gets the next one.
    // The lead-in is read before the new file exists: it starts after the newest flight file's last line (D-253).
    const std::vector<std::string> leadIn =
        data.value("at_block_out", false) ? leadInLines(dir_) : std::vector<std::string>{};
    auto started = *parseUtc(ts);
    auto file = flightsDir(dir_) / flightLogName(started, planned);
    std::error_code ec;
    while (std::filesystem::exists(file, ec)) {
        started += std::chrono::seconds(1);
        file = flightsDir(dir_) / flightLogName(started, planned);
    }
    if (!openFile(file)) return false;
    for (const std::string& line : leadIn) {
        if (!writeLine(line)) return false;
    }
    if (!writeLine(compact(ts, "flight_accepted", data))) return false;
    inFlight_ = true;
    plannedFlightId_ = planned;
    lastFlightId_.clear();
    return true;
}

bool EventLog::write(std::string_view type, const nlohmann::json& data) {
    const std::string ts = utcTimestamp();
    if (type == "flight_accepted") return beginFlight(ts, data);

    const auto file = inFlight_ ? path_ : betweenDir(dir_) / betweenLogName(ts.substr(0, 10));
    if (!openFile(file) || !writeLine(compact(ts, type, data))) return false;
    if (!inFlight_) return true;
    if (const auto it = data.find("flight_id"); it != data.end() && it->is_string() && !it->get_ref<const std::string&>().empty()) {
        lastFlightId_ = it->get<std::string>();
    }
    if (type == "flight_finished") {
        out_.close();
        inFlight_ = false;
    }
    return true;
}

}  // namespace blocktime
