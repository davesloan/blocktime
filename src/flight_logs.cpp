// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "flight_logs.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <fstream>

#include <nlohmann/json.hpp>

#include "event_log.h"

namespace blocktime {

namespace {

bool digits(std::wstring_view s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
}

// Narrow ASCII from a name already checked to be digits and punctuation.
std::string ascii(std::wstring_view s) {
    std::string out;
    for (wchar_t c : s) out += static_cast<char>(c);
    return out;
}

std::vector<std::filesystem::path> filesIn(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec)) files.push_back(it->path());
    }
    return files;
}

std::optional<LogLine> parseLine(const std::string& text) {
    const auto j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object() || !j.contains("ts") || !j["ts"].is_string() || !j.contains("type") || !j["type"].is_string()) {
        return std::nullopt;
    }
    const auto ts = parseUtc(j["ts"].get<std::string>());
    if (!ts) return std::nullopt;
    const auto data = j.value("data", nlohmann::json::object());
    return LogLine{*ts, j["type"].get<std::string>(), data.is_object() ? data : nlohmann::json::object()};
}

// The file has the flight's block_out, in the writer's compact form (as flight_events.cpp's findBlockOut looks).
bool hasBlockOut(const std::filesystem::path& file, std::string_view logFlightId) {
    const std::string idText = R"("flight_id":")" + std::string(logFlightId) + '"';
    std::ifstream in(file, std::ios::binary);
    std::string text;
    while (std::getline(in, text)) {
        if (text.find(R"("type":"block_out")") != std::string::npos && text.find(idText) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

std::filesystem::path flightsDir(const std::filesystem::path& eventsDir) { return eventsDir / L"flights"; }
std::filesystem::path betweenDir(const std::filesystem::path& eventsDir) { return eventsDir / L"between"; }

std::string flightLogName(Time started, std::optional<std::int64_t> plannedFlightId) {
    const auto s = std::chrono::floor<std::chrono::seconds>(started);
    std::string name = std::format("flight-{:%Y-%m-%dT%H%M%S}Z", s);
    if (plannedFlightId) name += "-p" + std::to_string(*plannedFlightId);
    return name + ".jsonl";
}

std::string betweenLogName(std::string_view utcDate) { return "between-" + std::string(utcDate) + ".jsonl"; }

std::optional<FlightLogFile> parseFlightLogName(const std::filesystem::path& file) {
    // Wide strings: path::string() throws for a name the ANSI code page can't hold (review finding #6).
    const std::wstring name = file.filename().wstring();
    constexpr std::wstring_view prefix = L"flight-", suffix = L".jsonl";
    // flight-YYYY-MM-DDTHHMMSSZ: 7 + 18 characters before the optional -pN.
    if (name.size() < prefix.size() + 18 + suffix.size() || !name.starts_with(prefix) || !name.ends_with(suffix)) {
        return std::nullopt;
    }
    const std::wstring_view stamp = std::wstring_view(name).substr(prefix.size(), 18);
    if (!digits(stamp.substr(0, 4)) || stamp[4] != L'-' || !digits(stamp.substr(5, 2)) || stamp[7] != L'-' ||
        !digits(stamp.substr(8, 2)) || stamp[10] != L'T' || !digits(stamp.substr(11, 6)) || stamp[17] != L'Z') {
        return std::nullopt;
    }
    const std::wstring_view rest =
        std::wstring_view(name).substr(prefix.size() + 18, name.size() - prefix.size() - 18 - suffix.size());
    std::optional<std::int64_t> id;
    if (!rest.empty()) {
        if (!rest.starts_with(L"-p") || !digits(rest.substr(2))) return std::nullopt;
        const std::string n = ascii(rest.substr(2));
        std::int64_t value = 0;
        if (std::from_chars(n.data(), n.data() + n.size(), value).ec != std::errc{}) return std::nullopt;
        id = value;
    }
    const std::string a = ascii(stamp);
    const auto started = parseUtc(a.substr(0, 11) + a.substr(11, 2) + ":" + a.substr(13, 2) + ":" + a.substr(15, 2) + "Z");
    if (!started) return std::nullopt;
    return FlightLogFile{file, *started, id};
}

std::vector<FlightLogFile> flightLogFiles(const std::filesystem::path& eventsDir) {
    std::vector<FlightLogFile> out;
    for (const auto& f : filesIn(flightsDir(eventsDir))) {
        if (auto parsed = parseFlightLogName(f)) out.push_back(std::move(*parsed));
    }
    std::sort(out.begin(), out.end(), [](const FlightLogFile& a, const FlightLogFile& b) {
        return a.started != b.started ? a.started < b.started : a.path < b.path;
    });
    return out;
}

std::vector<std::filesystem::path> betweenLogFiles(const std::filesystem::path& eventsDir) {
    std::vector<std::filesystem::path> out;
    for (const auto& f : filesIn(betweenDir(eventsDir))) {
        const std::wstring name = f.filename().wstring();
        if (name.size() == 8 + 10 + 6 && name.starts_with(L"between-") && name.ends_with(L".jsonl")) out.push_back(f);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::optional<FlightLogFile> flightLogFor(const std::filesystem::path& eventsDir, std::string_view logFlightId) {
    const auto out = parseUtc(logFlightId);
    if (!out) return std::nullopt;
    // A flight accepted at block out (D-250), or started while being pushed, has its marker after the release: its file
    // starts up to minutes after the flight id. Only that flight's file can hold its block_out, so a window is safe.
    const auto files = flightLogFiles(eventsDir);
    for (auto it = files.rbegin(); it != files.rend(); ++it) {
        if (it->started > *out + kStartedAfterRelease) continue;
        if (hasBlockOut(it->path, logFlightId)) return *it;
    }
    return std::nullopt;
}

std::optional<FlightLogFile> flightLogForPlanned(const std::filesystem::path& eventsDir, std::int64_t plannedFlightId,
                                                 std::string_view plannedAt) {
    // plannedAt has whole seconds or milliseconds; the file's name has whole seconds, so compare at seconds.
    const auto planned = parseUtc(plannedAt);
    const auto files = flightLogFiles(eventsDir);
    for (auto it = files.rbegin(); it != files.rend(); ++it) {
        if (it->plannedFlightId != plannedFlightId) continue;
        if (planned && it->started < std::chrono::floor<std::chrono::seconds>(*planned)) continue;
        return *it;
    }
    return std::nullopt;
}

std::optional<LogLine> lastLogLine(const std::filesystem::path& file) {
    // Only the tail: a flight's log runs to megabytes, and this is read every minute (the rotation worker and the
    // Flight Board, milestone 22). The last whole valid line in the last 64 KB; the whole file when there's none.
    constexpr std::streamoff kTail = 64 * 1024;
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    const std::streamoff size = in.tellg();
    const std::streamoff from = size > kTail ? size - kTail : 0;
    in.seekg(from);
    std::string text;
    if (from > 0) std::getline(in, text);  // a line cut by the window's start
    std::optional<LogLine> last;
    while (std::getline(in, text)) {
        if (auto line = parseLine(text)) last = std::move(line);
    }
    if (last || from == 0) return last;
    in.clear();
    in.seekg(0);
    while (std::getline(in, text)) {
        if (auto line = parseLine(text)) last = std::move(line);
    }
    return last;
}

bool recordingOpen(const std::filesystem::path& eventsDir) {
    const auto files = flightLogFiles(eventsDir);
    if (files.empty()) return false;
    const auto last = lastLogLine(files.back().path);
    return !last || last->type != "flight_finished";
}

}  // namespace blocktime
