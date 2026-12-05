// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "sim_connection.h"
#include "pmdg_probe.h"

#include <windows.h>

#include <tlhelp32.h>

#include <SimConnect.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <string>
#include <vector>

#include "telemetry_filter.h"

namespace blocktime {

namespace {

using Clock = std::chrono::steady_clock;

// After this many failed SimConnect calls in a row, end the session and reconnect (D-028).
constexpr int kMaxConsecutiveErrors = 10;
// Ask the sim for its "Sim" state this often once connected.
constexpr auto kHeartbeatInterval = std::chrono::seconds(5);
// After this long with no messages, log sim_unresponsive (the session is kept; D-028).
constexpr auto kSilenceWarning = std::chrono::seconds(30);
// Only used when FlightSimulator.exe can't be found: how long to wait for OPEN before retrying.
constexpr auto kHandshakeTimeoutNoProcess = std::chrono::minutes(5);
// MSFS 2020 process name (assumed the same for Steam and MS Store installs; unverified for Steam).
constexpr wchar_t kSimExeName[] = L"FlightSimulator.exe";

enum DefinitionId : SIMCONNECT_DATA_DEFINITION_ID {
    DEF_TELEMETRY = 1,
    DEF_TOUCHDOWN = 2,  // milestone 7's: each its own definition, so a name the sim refuses drops only that one
    DEF_BARO_MB = 3,
    DEF_BARO_STD = 4,
    DEF_RUNWAYS = 5,
    DEF_GSX_SERVICE = 6,  // milestone 8's GSX states (D-138)
    DEF_THRESHOLDS = 7,   // the runways' displaced thresholds, on their own so a refusal can't lose the runways (D-262)
    DEF_SI_SEATBELT = 8   // SayIntentions' seat-belt L:var, a probe (D-296)
};

enum RequestId : SIMCONNECT_DATA_REQUEST_ID {
    REQ_TELEMETRY = 1,         // periodic, once a second, only on change
    REQ_SNAPSHOT = 2,          // one-off full sample (after sim start / aircraft load / unpause)
    REQ_TOUCHDOWN = 3,         // every sim frame, only while fast sampling is on (D-125)
    REQ_BARO_MB = 4,           // the altimeter settings, once a second on change (D-123)
    REQ_BARO_STD = 5,
    REQ_GSX_SERVICE = 6,       // GSX's service states, once a second on change (D-138)
    REQ_PMDG_737 = 7,          // PMDG's SDK broadcasts, on change (D-159)
    REQ_PMDG_777 = 8,
    REQ_SI_SEATBELT = 9,       // L:SIAI_SEATBELT_LIGHT, once a second on change (D-296's probe)
    REQ_SIM_STATE = 10,        // RequestSystemState("Sim")
    REQ_AIRCRAFT_LOADED = 11,  // RequestSystemState("AircraftLoaded")
    REQ_RUNWAYS_FIRST = 20,    // facility data, one per airport asked for (D-126)
    REQ_RUNWAYS_COUNT = 20,
    REQ_THRESHOLDS_FIRST = 40,  // facility data, one per airport asked for (D-262)
    REQ_THRESHOLDS_COUNT = 20,
    REQ_SIZE_TEST_FIRST = 60,  // Size Test branch
    REQ_SIZE_TEST_COUNT = 10
};

#pragma pack(push, 1)
struct TouchdownRecord {
    double vsFpm;
    std::int32_t onGround;
    double aglFt, gForce, iasKt, lat, lon;
    double pitchDeg, bankDeg, headingTrueDeg, windDirDeg, windKt;  // the landing rating's (D-158)
};
struct BaroMbRecord {
    double capt, fo;
};
struct BaroStdRecord {
    std::int32_t capt, fo;
};
// The probe's facility layout (sim_probe.cpp), confirmed on the first probe flights.
struct AirportFacilityRecord {
    double lat, lon, alt;
};
struct RunwayFacilityRecord {
    double lat, lon, alt;
    float heading, length, width;
    std::int32_t primaryNumber, primaryDesignator, secondaryNumber, secondaryDesignator;
};
// DEF_THRESHOLDS' records (D-262): each runway's four numbers, then one PAVEMENT record per threshold, primary then
// secondary. The order is the SDK page's ("child data follows its parent"); first read in 0.20.0, unverified.
struct ThresholdRunwayRecord {
    std::int32_t primaryNumber, primaryDesignator, secondaryNumber, secondaryDesignator;
};
struct PavementRecord {
    float length;
    std::int32_t enable;
};
struct ParkingFacilityRecord {
    std::int32_t type, name, suffix;
    std::uint32_t number;
    float heading, radius, biasX, biasZ;
};
#pragma pack(pop)

struct FlightVar {
    const char* name;
    const char* units;
    SIMCONNECT_DATATYPE type;
};
constexpr FlightVar kTouchdownVars[] = {
    {"VERTICAL SPEED", "feet per minute", SIMCONNECT_DATATYPE_FLOAT64},
    {"SIM ON GROUND", "bool", SIMCONNECT_DATATYPE_INT32},
    {"PLANE ALT ABOVE GROUND", "feet", SIMCONNECT_DATATYPE_FLOAT64},
    {"G FORCE", "GForce", SIMCONNECT_DATATYPE_FLOAT64},
    {"AIRSPEED INDICATED", "knots", SIMCONNECT_DATATYPE_FLOAT64},
    {"PLANE LATITUDE", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"PLANE LONGITUDE", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"PLANE PITCH DEGREES", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"PLANE BANK DEGREES", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"PLANE HEADING DEGREES TRUE", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"AMBIENT WIND DIRECTION", "degrees", SIMCONNECT_DATATYPE_FLOAT64},
    {"AMBIENT WIND VELOCITY", "knots", SIMCONNECT_DATATYPE_FLOAT64},
};
// Two definitions, as in the probe: a refused STD name can't take the millibar values down with it.
constexpr FlightVar kBaroMbVars[] = {{"KOHLSMAN SETTING MB:1", "millibars", SIMCONNECT_DATATYPE_FLOAT64},
                                     {"KOHLSMAN SETTING MB:2", "millibars", SIMCONNECT_DATATYPE_FLOAT64}};
constexpr FlightVar kBaroStdVars[] = {{"KOHLSMAN SETTING STD:1", "bool", SIMCONNECT_DATATYPE_INT32},
                                      {"KOHLSMAN SETTING STD:2", "bool", SIMCONNECT_DATATYPE_INT32}};
// GSX Pro's L:vars, in GsxValues' order (gsx_watcher.h). All zeros when GSX isn't running.
constexpr FlightVar kGsxServiceVars[] = {
    {"L:FSDT_GSX_CATERING_STATE", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_REFUELING_STATE", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_BOARDING_STATE", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_DEBOARDING_STATE", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_DEPARTURE_STATE", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_NUMPASSENGERS_BOARDING_TOTAL", "number", SIMCONNECT_DATATYPE_FLOAT64},
    {"L:FSDT_GSX_NUMPASSENGERS_DEBOARDING_TOTAL", "number", SIMCONNECT_DATATYPE_FLOAT64},
};
static_assert(sizeof(GsxValues) == std::size(kGsxServiceVars) * sizeof(double));
constexpr const char* kRunwayFields[] = {
    "OPEN AIRPORT", "LATITUDE", "LONGITUDE", "ALTITUDE",
    "OPEN RUNWAY", "LATITUDE", "LONGITUDE", "ALTITUDE", "HEADING", "LENGTH", "WIDTH", "PRIMARY_NUMBER",
    "PRIMARY_DESIGNATOR", "SECONDARY_NUMBER", "SECONDARY_DESIGNATOR", "CLOSE RUNWAY",
    "OPEN TAXI_PARKING", "TYPE", "NAME", "SUFFIX", "NUMBER", "HEADING", "RADIUS", "BIAS_X", "BIAS_Z",
    "CLOSE TAXI_PARKING", "CLOSE AIRPORT",
};
constexpr const char* kThresholdFields[] = {
    "OPEN AIRPORT", "LATITUDE",
    "OPEN RUNWAY", "PRIMARY_NUMBER", "PRIMARY_DESIGNATOR", "SECONDARY_NUMBER", "SECONDARY_DESIGNATOR",
    "OPEN PRIMARY_THRESHOLD", "LENGTH", "ENABLE", "CLOSE PRIMARY_THRESHOLD",
    "OPEN SECONDARY_THRESHOLD", "LENGTH", "ENABLE", "CLOSE SECONDARY_THRESHOLD",
    "CLOSE RUNWAY", "CLOSE AIRPORT",
};
// The labels a refused field's simconnect_exception carries (kept as literals: check() keeps the pointer), so a
// threshold field can be told from the runway request's fields of the same name.
constexpr const char* kThresholdLabels[] = {
    "thresholds: OPEN AIRPORT",
    "thresholds: LATITUDE",
    "thresholds: OPEN RUNWAY",
    "thresholds: PRIMARY_NUMBER",
    "thresholds: PRIMARY_DESIGNATOR",
    "thresholds: SECONDARY_NUMBER",
    "thresholds: SECONDARY_DESIGNATOR",
    "thresholds: OPEN PRIMARY_THRESHOLD",
    "thresholds: primary LENGTH",
    "thresholds: primary ENABLE",
    "thresholds: CLOSE PRIMARY_THRESHOLD",
    "thresholds: OPEN SECONDARY_THRESHOLD",
    "thresholds: secondary LENGTH",
    "thresholds: secondary ENABLE",
    "thresholds: CLOSE SECONDARY_THRESHOLD",
    "thresholds: CLOSE RUNWAY",
    "thresholds: CLOSE AIRPORT",
};

enum EventId : SIMCONNECT_CLIENT_EVENT_ID { EVT_SIM = 1, EVT_PAUSE = 2, EVT_AIRCRAFT_LOADED = 3 };

constexpr char kSnapshotLabel[] = "snapshot";

SIMCONNECT_DATATYPE toSimConnect(VarType t) {
    switch (t) {
        case VarType::Float64: return SIMCONNECT_DATATYPE_FLOAT64;
        case VarType::Int32: return SIMCONNECT_DATATYPE_INT32;
        case VarType::String256: return SIMCONNECT_DATATYPE_STRING256;
        case VarType::String64: return SIMCONNECT_DATATYPE_STRING64;
    }
    return SIMCONNECT_DATATYPE_INVALID;
}

const char* exceptionName(DWORD e) {
    switch (e) {
        case SIMCONNECT_EXCEPTION_NONE: return "NONE";
        case SIMCONNECT_EXCEPTION_ERROR: return "ERROR";
        case SIMCONNECT_EXCEPTION_SIZE_MISMATCH: return "SIZE_MISMATCH";
        case SIMCONNECT_EXCEPTION_UNRECOGNIZED_ID: return "UNRECOGNIZED_ID";
        case SIMCONNECT_EXCEPTION_UNOPENED: return "UNOPENED";
        case SIMCONNECT_EXCEPTION_VERSION_MISMATCH: return "VERSION_MISMATCH";
        case SIMCONNECT_EXCEPTION_NAME_UNRECOGNIZED: return "NAME_UNRECOGNIZED";
        case SIMCONNECT_EXCEPTION_DATA_ERROR: return "DATA_ERROR";
        case SIMCONNECT_EXCEPTION_INVALID_DATA_TYPE: return "INVALID_DATA_TYPE";
        case SIMCONNECT_EXCEPTION_INVALID_DATA_SIZE: return "INVALID_DATA_SIZE";
        case SIMCONNECT_EXCEPTION_OUT_OF_BOUNDS: return "OUT_OF_BOUNDS";
        case SIMCONNECT_EXCEPTION_WEATHER_UNABLE_TO_GET_OBSERVATION: return "WEATHER_UNABLE_TO_GET_OBSERVATION";
        default: return "OTHER";
    }
}

HANDLE h(void* p) { return static_cast<HANDLE>(p); }

// Finds a running FlightSimulator.exe and opens it for "has it exited?" checks. Returns nullptr if not found.
HANDLE openSimProcess() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return nullptr;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    HANDLE proc = nullptr;
    for (BOOL ok = Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, kSimExeName) == 0) {
            proc = OpenProcess(SYNCHRONIZE, FALSE, pe.th32ProcessID);
            if (proc != nullptr) break;
        }
    }
    CloseHandle(snap);
    return proc;
}

// Lower-cases and trims an aircraft.cfg path to the part from "simobjects\" on, so the absolute path from the
// AircraftLoaded event and the relative one from RequestSystemState compare equal.
std::string normalizeAircraftPath(const std::string& raw) {
    std::string s = raw;
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::replace(s.begin(), s.end(), '/', '\\');
    if (const auto pos = s.find("simobjects\\"); pos != std::string::npos) s.erase(0, pos);
    return s;
}

// Names for the Pause_EX1 bits, as listed in the SimConnect SDK and confirmed in the sim on 2026-11-22 (D-035):
// 1 = full pause (main menu, loading screens), 4 = active pause, 8 = sim pause (Escape menu).
// Bit 2 is the FSX legacy pause, documented as unused. Unknown bits are named "bit_<value>" so nothing is lost.
std::vector<std::string> pauseKinds(unsigned long flags) {
    struct Bit { unsigned long mask; const char* name; };
    static constexpr Bit kBits[] = {{1, "full"}, {2, "legacy"}, {4, "active"}, {8, "sim"}};
    std::vector<std::string> kinds;
    unsigned long rest = flags;
    for (const auto& b : kBits) {
        if (flags & b.mask) kinds.emplace_back(b.name);
        rest &= ~b.mask;
    }
    for (unsigned long mask = 1; rest != 0; mask <<= 1) {
        if (rest & mask) {
            kinds.push_back("bit_" + std::to_string(mask));
            rest &= ~mask;
        }
    }
    return kinds;
}

long long secondsSince(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - t).count();
}

}  // namespace

SimConnection::SimConnection(EventLog& log, SampleCallback onSample, SimStateCallback onSimState, bool probe)
    : log_(log), onSample_(std::move(onSample)), onSimState_(std::move(onSimState)) {
    if (probe) probe_.emplace(log_);
}

void SimConnection::requestProbeFacilities(const std::vector<std::string>& icaos) {
    if (probe_ && handle_ != nullptr && handshake_) probe_->requestFacilities(handle_, icaos);
}

void SimConnection::setFlightCallbacks(FastSampleCallback onFast, AltimeterCallback onAltimeter,
                                       AirportCallback onAirport, GsxCallback onGsx) {
    onFast_ = std::move(onFast);
    onAltimeter_ = std::move(onAltimeter);
    onAirport_ = std::move(onAirport);
    onGsx_ = std::move(onGsx);
}

bool SimConnection::requestAirports(const std::vector<std::string>& icaos) {
    if (handle_ == nullptr || !handshake_) return false;
    for (const std::string& icao : icaos) {
        if (icao.empty()) continue;
        const unsigned long id = REQ_RUNWAYS_FIRST + nextRunwayRequest_++ % REQ_RUNWAYS_COUNT;
        airportRequests_[id] = AirportFacilities{icao, 0, 0, {}, {}};
        check(SimConnect_RequestFacilityData(h(handle_), DEF_RUNWAYS, id, icao.c_str()), "airport request");
        const unsigned long tid = REQ_THRESHOLDS_FIRST + nextThresholdRequest_++ % REQ_THRESHOLDS_COUNT;
        thresholdRequests_[tid] = ThresholdRequest{AirportRunways{icao, {}}, 0};
        check(SimConnect_RequestFacilityData(h(handle_), DEF_THRESHOLDS, tid, icao.c_str()), "thresholds request");
    }
    return true;
}

bool SimConnection::requestSizeTest(const std::string& icao) {
    if (handle_ == nullptr || !handshake_ || icao.empty()) return false;
    const unsigned long id = REQ_SIZE_TEST_FIRST + nextSizeTestRequest_++ % REQ_SIZE_TEST_COUNT;
    airportRequests_[id] = AirportFacilities{icao, 0, 0, {}, {}};
    sizeTestIds_.insert(id);
    return check(SimConnect_RequestFacilityData(h(handle_), DEF_RUNWAYS, id, icao.c_str()), "size test request");
}

void SimConnection::setFastSampling(bool on) {
    if (on == fastOn_ || handle_ == nullptr || !handshake_) return;
    fastOn_ = on;
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_TOUCHDOWN, DEF_TOUCHDOWN, SIMCONNECT_OBJECT_ID_USER,
                                            on ? SIMCONNECT_PERIOD_SIM_FRAME : SIMCONNECT_PERIOD_NEVER),
          "touchdown request");
}

SimConnection::~SimConnection() { close("recorder_exit"); }

void SimConnection::markLost(const char* reason) {
    if (lost_) return;
    lost_ = true;
    lostReason_ = reason;
}

bool SimConnection::check(long hr, const char* label) {
    if (SUCCEEDED(hr)) {
        consecutiveErrors_ = 0;
        DWORD sendId = 0;
        if (SUCCEEDED(SimConnect_GetLastSentPacketID(h(handle_), &sendId))) {
            sent_[sentNext_] = {sendId, label};
            sentNext_ = (sentNext_ + 1) % sent_.size();
        }
        return true;
    }
    ++consecutiveErrors_;
    std::cerr << std::format("SimConnect call failed: {} (hr=0x{:08X}, {} in a row)\n", label,
                             static_cast<unsigned long>(hr), consecutiveErrors_);
    if (consecutiveErrors_ >= kMaxConsecutiveErrors) markLost("too_many_errors");
    return false;
}

const char* SimConnection::labelForSendId(unsigned long sendId) const {
    for (const auto& c : sent_) {
        if (c.label != nullptr && c.sendId == sendId) return c.label;
    }
    return nullptr;
}

bool SimConnection::open() {
    if (handle_ != nullptr) return true;
    HANDLE hs = nullptr;
    // No window, no event handle, config index 0 (same as Little Navmap). Fails quietly when MSFS isn't up.
    if (FAILED(SimConnect_Open(&hs, "BlockTime Recorder", nullptr, 0, nullptr, 0)) || hs == nullptr) return false;
    handle_ = hs;
    simProcess_ = openSimProcess();
    handshake_ = false;
    connectedLogged_ = false;
    simRunning_ = -1;
    pauseFlags_ = -1;
    lastAircraft_.clear();
    consecutiveErrors_ = 0;
    lost_ = false;
    lostReason_.clear();
    unresponsive_ = false;
    sent_ = {};
    sentNext_ = 0;
    fastOn_ = false;
    airportRequests_.clear();
    sizeTestIds_.clear();
    thresholdRequests_.clear();
    lastMessage_ = lastHeartbeat_ = Clock::now();

    if (!setup()) {
        close("setup_failed");
        return false;
    }
    return true;
}

bool SimConnection::setup() {
    bool ok = true;
    for (const auto& v : kTelemetryVars) {
        ok &= check(SimConnect_AddToDataDefinition(h(handle_), DEF_TELEMETRY, v.name, v.units, toSimConnect(v.type),
                                                   v.epsilon),
                    v.name);
    }
    ok &= check(SimConnect_SubscribeToSystemEvent(h(handle_), EVT_SIM, "Sim"), "subscribe Sim");
    ok &= check(SimConnect_SubscribeToSystemEvent(h(handle_), EVT_PAUSE, "Pause_EX1"), "subscribe Pause_EX1");
    ok &= check(SimConnect_SubscribeToSystemEvent(h(handle_), EVT_AIRCRAFT_LOADED, "AircraftLoaded"),
                "subscribe AircraftLoaded");
    ok &= check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_TELEMETRY, DEF_TELEMETRY, SIMCONNECT_OBJECT_ID_USER,
                                                  SIMCONNECT_PERIOD_SECOND, SIMCONNECT_DATA_REQUEST_FLAG_CHANGED),
                "telemetry request");
    ok &= check(SimConnect_RequestSystemState(h(handle_), REQ_SIM_STATE, "Sim"), "state Sim");
    ok &= check(SimConnect_RequestSystemState(h(handle_), REQ_AIRCRAFT_LOADED, "AircraftLoaded"),
                "state AircraftLoaded");
    // Milestone 7's requests don't decide whether the session works either: a refused name shows as a
    // simconnect_exception and only that request is lost.
    const auto define = [&](SIMCONNECT_DATA_DEFINITION_ID def, const auto& vars) {
        for (const FlightVar& v : vars) {
            check(SimConnect_AddToDataDefinition(h(handle_), def, v.name, v.units, v.type), v.name);
        }
    };
    define(DEF_TOUCHDOWN, kTouchdownVars);
    define(DEF_BARO_MB, kBaroMbVars);
    define(DEF_BARO_STD, kBaroStdVars);
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_BARO_MB, DEF_BARO_MB, SIMCONNECT_OBJECT_ID_USER,
                                            SIMCONNECT_PERIOD_SECOND, SIMCONNECT_DATA_REQUEST_FLAG_CHANGED),
          "altimeter request");
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_BARO_STD, DEF_BARO_STD, SIMCONNECT_OBJECT_ID_USER,
                                            SIMCONNECT_PERIOD_SECOND, SIMCONNECT_DATA_REQUEST_FLAG_CHANGED),
          "altimeter STD request");
    define(DEF_GSX_SERVICE, kGsxServiceVars);
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_GSX_SERVICE, DEF_GSX_SERVICE, SIMCONNECT_OBJECT_ID_USER,
                                            SIMCONNECT_PERIOD_SECOND, SIMCONNECT_DATA_REQUEST_FLAG_CHANGED),
          "GSX request");
    // D-296's probe: whether SayIntentions' seat-belt variable exists in the sim, follows the switch, and moves when
    // BlockTime's setVar goes. An L:var nobody wrote reads 0.
    check(SimConnect_AddToDataDefinition(h(handle_), DEF_SI_SEATBELT, "L:SIAI_SEATBELT_LIGHT", "number",
                                         SIMCONNECT_DATATYPE_FLOAT64),
          "L:SIAI_SEATBELT_LIGHT");
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_SI_SEATBELT, DEF_SI_SEATBELT, SIMCONNECT_OBJECT_ID_USER,
                                            SIMCONNECT_PERIOD_SECOND, SIMCONNECT_DATA_REQUEST_FLAG_CHANGED),
          "SI seat-belt request");
    for (const char* f : kRunwayFields) check(SimConnect_AddToFacilityDefinition(h(handle_), DEF_RUNWAYS, f), f);
    static_assert(std::size(kThresholdFields) == std::size(kThresholdLabels));
    for (std::size_t i = 0; i < std::size(kThresholdFields); ++i) {
        check(SimConnect_AddToFacilityDefinition(h(handle_), DEF_THRESHOLDS, kThresholdFields[i]), kThresholdLabels[i]);
    }
    // PMDG's broadcasts (D-159): true only when the build has the SDK header. Whether one arrives depends on the
    // aircraft loaded and on EnableDataBroadcast in its options file (737 and 777 alike).
    const bool pmdg737 = probe::registerPmdg737(handle_, REQ_PMDG_737);
    const bool pmdg777 = probe::registerPmdg777(handle_, REQ_PMDG_777);
    log_.write("pmdg_data", {{"737", pmdg737}, {"777", pmdg777}});
    // The probe's requests don't decide whether the session works: a failure is logged, not fatal (D-116).
    if (probe_ && !probe_->setup(handle_, pmdg737, pmdg777)) {
        log_.write("warning", {{"message", "probe setup failed in part"}});
    }
    return ok;
}

void SimConnection::requestSnapshot() {
    if (handle_ == nullptr) return;
    check(SimConnect_RequestDataOnSimObject(h(handle_), REQ_SNAPSHOT, DEF_TELEMETRY, SIMCONNECT_OBJECT_ID_USER,
                                            SIMCONNECT_PERIOD_ONCE),
          kSnapshotLabel);
}

bool SimConnection::simProcessGone() const {
    return simProcess_ != nullptr && WaitForSingleObject(h(simProcess_), 0) == WAIT_OBJECT_0;
}

void SimConnection::heartbeat() {
    const auto now = Clock::now();
    // Before the handshake MSFS is still starting: don't poke it, just wait for OPEN. Without a process to
    // watch we can't tell "still starting" from "died while starting", so give up after a generous wait.
    if (!handshake_) {
        if (simProcess_ == nullptr && now - lastMessage_ >= kHandshakeTimeoutNoProcess) markLost("handshake_timeout");
        return;
    }
    if (now - lastHeartbeat_ >= kHeartbeatInterval) {
        lastHeartbeat_ = now;
        check(SimConnect_RequestSystemState(h(handle_), REQ_SIM_STATE, "Sim"), "heartbeat");
    }
    if (!unresponsive_ && now - lastMessage_ >= kSilenceWarning) {
        unresponsive_ = true;
        log_.write("sim_unresponsive", {{"silent_s", secondsSince(lastMessage_)}});
    }
}

bool SimConnection::pump() {
    if (handle_ == nullptr) return false;
    if (probe_) probe_->tick();
    // Drain the queue before checking the process, so messages that already arrived aren't dropped.
    const bool processGone = simProcessGone();
    // GetNextDispatch returns E_FAIL when the queue is empty, so failures here are not counted as errors.
    for (int i = 0; i < 1000 && !lost_; ++i) {
        SIMCONNECT_RECV* msg = nullptr;
        DWORD size = 0;
        if (FAILED(SimConnect_GetNextDispatch(h(handle_), &msg, &size)) || msg == nullptr) break;
        if (unresponsive_) {
            unresponsive_ = false;
            log_.write("sim_responsive", {{"silent_s", secondsSince(lastMessage_)}});
        }
        lastMessage_ = Clock::now();
        clock_.onMessage(lastMessage_, pauseFlags_ <= 0);  // a pause adds nothing to phase holds (D-058)
        handleMessage(msg, size);
    }
    if (processGone && !lost_) markLost("sim_process_gone");
    if (!lost_) heartbeat();
    return !lost_;
}

void SimConnection::handleMessage(const void* raw, unsigned long size) {
    const auto* msg = static_cast<const SIMCONNECT_RECV*>(raw);
    switch (msg->dwID) {
        case SIMCONNECT_RECV_ID_OPEN: {
            const auto* o = static_cast<const SIMCONNECT_RECV_OPEN*>(msg);
            handshake_ = true;
            connectedLogged_ = log_.write(
                "sim_connected",
                {{"app_name", std::string(simString(o->szApplicationName, sizeof(o->szApplicationName)))},
                 {"app_version", std::format("{}.{}.{}.{}", o->dwApplicationVersionMajor, o->dwApplicationVersionMinor,
                                             o->dwApplicationBuildMajor, o->dwApplicationBuildMinor)},
                 {"simconnect_version", std::format("{}.{}.{}.{}", o->dwSimConnectVersionMajor,
                                                    o->dwSimConnectVersionMinor, o->dwSimConnectBuildMajor,
                                                    o->dwSimConnectBuildMinor)},
                 {"recorder_version", BLOCKTIME_VERSION},
                 {"process_watch", simProcess_ != nullptr}});
            if (simProcess_ == nullptr) {
                log_.write("warning", {{"message", "FlightSimulator.exe not found; crash detection relies on "
                                                   "SimConnect errors only"}});
            }
            break;
        }
        case SIMCONNECT_RECV_ID_QUIT:
            markLost("sim_quit");
            break;

        case SIMCONNECT_RECV_ID_EXCEPTION: {
            const auto* e = static_cast<const SIMCONNECT_RECV_EXCEPTION*>(msg);
            const char* call = labelForSendId(e->dwSendID);
            // A snapshot sent before the user aircraft exists fails with UNRECOGNIZED_ID; harmless.
            const bool ignored =
                e->dwException == SIMCONNECT_EXCEPTION_WEATHER_UNABLE_TO_GET_OBSERVATION ||
                (e->dwException == SIMCONNECT_EXCEPTION_UNRECOGNIZED_ID && call != nullptr &&
                 std::strcmp(call, kSnapshotLabel) == 0);
            log_.write("simconnect_exception", {{"code", e->dwException},
                                                {"name", exceptionName(e->dwException)},
                                                {"call", call != nullptr ? call : "unknown"},
                                                {"send_id", e->dwSendID},
                                                {"index", e->dwIndex},
                                                {"ignored", ignored}});
            break;
        }
        case SIMCONNECT_RECV_ID_EVENT: {
            const auto* e = static_cast<const SIMCONNECT_RECV_EVENT*>(msg);
            if (e->uEventID == EVT_SIM) setSimRunning(e->dwData == 1);
            else if (e->uEventID == EVT_PAUSE) setPauseFlags(e->dwData);
            break;
        }
        case SIMCONNECT_RECV_ID_EVENT_FILENAME: {
            const auto* e = static_cast<const SIMCONNECT_RECV_EVENT_FILENAME*>(msg);
            if (e->uEventID == EVT_AIRCRAFT_LOADED) {
                logAircraft(std::string(simString(e->szFileName, sizeof(e->szFileName))));
                requestSnapshot();
            }
            break;
        }
        case SIMCONNECT_RECV_ID_SYSTEM_STATE: {
            const auto* s = static_cast<const SIMCONNECT_RECV_SYSTEM_STATE*>(msg);
            if (s->dwRequestID == REQ_SIM_STATE) {
                setSimRunning(s->dwInteger == 1);
            } else if (s->dwRequestID == REQ_AIRCRAFT_LOADED) {
                logAircraft(std::string(simString(s->szString, sizeof(s->szString))));
            }
            break;
        }
        case SIMCONNECT_RECV_ID_SIMOBJECT_DATA: {
            const auto* d = static_cast<const SIMCONNECT_RECV_SIMOBJECT_DATA*>(msg);
            if (probe_ && SimProbe::owns(d->dwRequestID)) {
                const std::size_t offset = offsetof(SIMCONNECT_RECV_SIMOBJECT_DATA, dwData);
                if (size > offset) probe_->onSimObjectData(d->dwRequestID, reinterpret_cast<const char*>(d) + offset,
                                                           size - offset);
                break;
            }
            const std::size_t offset = offsetof(SIMCONNECT_RECV_SIMOBJECT_DATA, dwData);
            const char* data = reinterpret_cast<const char*>(d) + offset;
            const std::size_t dataSize = size > offset ? size - offset : 0;
            if (d->dwRequestID == REQ_TOUCHDOWN) {
                TouchdownRecord r{};
                if (dataSize < sizeof(r) || !onFast_) break;
                std::memcpy(&r, data, sizeof(r));
                onFast_(FastSample{std::chrono::system_clock::now(), r.onGround != 0, r.vsFpm, r.aglFt, r.gForce,
                                   r.iasKt, r.lat, r.lon, r.pitchDeg, r.bankDeg, r.headingTrueDeg, r.windDirDeg,
                                   r.windKt});
                break;
            }
            if (d->dwRequestID == REQ_BARO_MB) {
                BaroMbRecord r{};
                if (dataSize < sizeof(r)) break;
                std::memcpy(&r, data, sizeof(r));
                baroMb_[0] = r.capt;
                baroMb_[1] = r.fo;
                if (onAltimeter_) onAltimeter_(AltimeterSample{baroMb_[0], baroMb_[1], baroStd_[0], baroStd_[1]});
                break;
            }
            if (d->dwRequestID == REQ_BARO_STD) {
                BaroStdRecord r{};
                if (dataSize < sizeof(r)) break;
                std::memcpy(&r, data, sizeof(r));
                baroStd_[0] = r.capt != 0;
                baroStd_[1] = r.fo != 0;
                if (onAltimeter_) onAltimeter_(AltimeterSample{baroMb_[0], baroMb_[1], baroStd_[0], baroStd_[1]});
                break;
            }
            if (d->dwRequestID == REQ_SI_SEATBELT) {
                double value = 0;
                if (dataSize < sizeof(value) || !onSiSeatbelt_) break;
                std::memcpy(&value, data, sizeof(value));
                onSiSeatbelt_(value);
                break;
            }
            if (d->dwRequestID == REQ_GSX_SERVICE) {
                GsxValues v{};
                if (dataSize < sizeof(v) || !onGsx_) break;
                std::memcpy(&v, data, sizeof(v));
                onGsx_(v);
                break;
            }
            if (d->dwRequestID != REQ_TELEMETRY && d->dwRequestID != REQ_SNAPSHOT) break;
            if (size < offset + sizeof(TelemetrySample)) {
                log_.write("simconnect_exception", {{"name", "SHORT_TELEMETRY_PACKET"}, {"size", size}});
                break;
            }
            TelemetrySample sample{};
            std::memcpy(&sample, reinterpret_cast<const char*>(d) + offset, sizeof(sample));
            if (onSample_) onSample_(sample, simRunning());
            break;
        }
        case SIMCONNECT_RECV_ID_CLIENT_DATA: {
            const auto* d = static_cast<const SIMCONNECT_RECV_CLIENT_DATA*>(msg);
            const std::size_t offset = offsetof(SIMCONNECT_RECV_CLIENT_DATA, dwData);
            if (size <= offset) break;
            const bool is737 = d->dwRequestID == REQ_PMDG_737;
            if (!is737 && d->dwRequestID != REQ_PMDG_777) break;
            const char* data = reinterpret_cast<const char*>(d) + offset;
            const auto cockpit = is737 ? probe::decodeCockpit737(data, size - offset)
                                       : probe::decodeCockpit777(data, size - offset);
            if (cockpit && onCockpit_) onCockpit_(*cockpit);
            if (probe_) probe_->onPmdg(is737, data, size - offset);
            break;
        }
        case SIMCONNECT_RECV_ID_FACILITY_DATA: {
            const auto* r = static_cast<const SIMCONNECT_RECV_FACILITY_DATA*>(msg);
            if (const auto t = thresholdRequests_.find(r->UserRequestId); t != thresholdRequests_.end()) {
                onThresholdRecord(t->second, r->Type, &r->Data, r->dwSize, offsetof(SIMCONNECT_RECV_FACILITY_DATA, Data));
                break;
            }
            const auto it = airportRequests_.find(r->UserRequestId);
            if (it == airportRequests_.end()) {
                if (probe_) probe_->onFacilityData(msg);
                break;
            }
            const std::size_t offset = offsetof(SIMCONNECT_RECV_FACILITY_DATA, Data);
            AirportFacilities& a = it->second;
            if (r->Type == SIMCONNECT_FACILITY_DATA_AIRPORT) {
                AirportFacilityRecord ap{};
                if (r->dwSize >= offset + sizeof(ap)) {
                    std::memcpy(&ap, &r->Data, sizeof(ap));
                    a.lat = ap.lat;
                    a.lon = ap.lon;
                }
            } else if (r->Type == SIMCONNECT_FACILITY_DATA_RUNWAY) {
                RunwayFacilityRecord w{};
                if (r->dwSize >= offset + sizeof(w)) {
                    std::memcpy(&w, &r->Data, sizeof(w));
                    a.runways.push_back(Runway{w.lat, w.lon, w.heading, w.length, w.width, w.primaryNumber,
                                               w.primaryDesignator, w.secondaryNumber, w.secondaryDesignator});
                }
            } else if (r->Type == SIMCONNECT_FACILITY_DATA_TAXI_PARKING) {
                ParkingFacilityRecord p{};
                if (r->dwSize >= offset + sizeof(p)) {
                    std::memcpy(&p, &r->Data, sizeof(p));
                    ParkingSpot spot;
                    spot.type = p.type;
                    spot.name = p.name;
                    spot.suffix = p.suffix;
                    spot.number = static_cast<int>(p.number);
                    spot.headingDeg = p.heading;
                    spot.radiusM = p.radius;
                    // The airport record comes first, so its reference point is known here.
                    placeSpot(spot, a.lat, a.lon, p.biasX, p.biasZ);
                    a.spots.push_back(spot);
                }
            }
            break;
        }
        case SIMCONNECT_RECV_ID_FACILITY_DATA_END: {
            const DWORD id = static_cast<const SIMCONNECT_RECV_FACILITY_DATA_END*>(msg)->RequestId;
            if (const auto t = thresholdRequests_.find(id); t != thresholdRequests_.end()) {
                if (onThresholds_) onThresholds_(std::move(t->second.airport));
                thresholdRequests_.erase(t);
                break;
            }
            const auto it = airportRequests_.find(id);
            if (it == airportRequests_.end()) {
                if (probe_) probe_->onFacilityDataEnd(id);
                break;
            }
            if (sizeTestIds_.erase(id) != 0) {
                if (onSizeTest_) onSizeTest_(std::move(it->second));
            } else if (onAirport_) {
                onAirport_(std::move(it->second));
            }
            airportRequests_.erase(it);
            break;
        }
        default:
            break;
    }
}

void SimConnection::onThresholdRecord(ThresholdRequest& t, unsigned long type, const void* data, unsigned long size,
                                      std::size_t offset) {
    if (type == SIMCONNECT_FACILITY_DATA_RUNWAY) {
        ThresholdRunwayRecord w{};
        if (size < offset + sizeof(w)) return;
        std::memcpy(&w, data, sizeof(w));
        Runway runway;
        runway.primaryNumber = w.primaryNumber;
        runway.primaryDesignator = w.primaryDesignator;
        runway.secondaryNumber = w.secondaryNumber;
        runway.secondaryDesignator = w.secondaryDesignator;
        t.airport.runways.push_back(runway);
        t.pavements = 0;
    } else if (type == SIMCONNECT_FACILITY_DATA_PAVEMENT && !t.airport.runways.empty()) {
        PavementRecord p{};
        if (size < offset + sizeof(p)) return;
        std::memcpy(&p, data, sizeof(p));
        Runway& runway = t.airport.runways.back();
        (t.pavements++ == 0 ? runway.primaryThreshold : runway.secondaryThreshold) = Pavement{p.length, p.enable};
    }
}

void SimConnection::logAircraft(const std::string& rawPath) {
    if (rawPath.empty()) return;
    std::string norm = normalizeAircraftPath(rawPath);
    if (norm == lastAircraft_) return;
    lastAircraft_ = std::move(norm);
    log_.write("aircraft_loaded", {{"path", rawPath}});
}

void SimConnection::setSimRunning(bool running) {
    const int v = running ? 1 : 0;
    if (simRunning_ == v) return;
    simRunning_ = v;
    log_.write(running ? "sim_running" : "sim_stopped");
    if (onSimState_) onSimState_(running);
    if (running) {
        check(SimConnect_RequestSystemState(h(handle_), REQ_AIRCRAFT_LOADED, "AircraftLoaded"), "state AircraftLoaded");
        requestSnapshot();
    }
}

void SimConnection::setPauseFlags(unsigned long flags) {
    const auto v = static_cast<long long>(flags);
    if (pauseFlags_ == v) return;
    const bool first = pauseFlags_ == -1;
    const bool wasPaused = pauseFlags_ > 0;
    pauseFlags_ = v;
    // Raw Pause_EX1 flags are logged alongside their names (D-030, D-035).
    if (v != 0) {
        log_.write("paused", {{"flags", v}, {"kinds", pauseKinds(flags)}});
    } else if (wasPaused && !first) {
        log_.write("unpaused");
        requestSnapshot();
    }
}

void SimConnection::close(const std::string& reason) {
    if (handle_ == nullptr) return;
    SimConnect_Close(h(handle_));
    handle_ = nullptr;
    if (simProcess_ != nullptr) {
        CloseHandle(h(simProcess_));
        simProcess_ = nullptr;
    }
    if (connectedLogged_) log_.write("sim_disconnected", {{"reason", reason}});
    connectedLogged_ = false;
    handshake_ = false;
}

}  // namespace blocktime
