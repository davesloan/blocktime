// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rotation_config.h"

#include <algorithm>

#include "config_yaml.h"
#include "rates.h"

namespace blocktime {

namespace {

using config::YamlReader;

bool section(YamlReader& r, const YAML::Node& root, const char* key, YAML::Node& out) {
    out = root[key];
    if (!out.IsMap()) return r.fail(root, std::string("missing ") + key);
    return true;
}

bool whole(YamlReader& r, const YAML::Node& map, const char* key, int& out) {
    std::int64_t v = 0;
    if (!r.integer(map, key, v)) return false;
    out = static_cast<int>(v);
    return true;
}

bool admin(YamlReader& r, const YAML::Node& root, const char* key, AdminFeeRates& a) {
    YAML::Node m;
    return section(r, root, key, m) && r.number(m, "per_block_hour", a.perBlockHour) &&
           r.number(m, "per_nm", a.perNm) && r.number(m, "share_at_ramp_end", a.shareAtRampEnd);
}

bool parse(YamlReader& r, const YAML::Node& root, RotationConfig& c) {
    YAML::Node m;
    if (!section(r, root, "dispatch", m) || !whole(r, m, "hour", c.dispatchHour) ||
        !whole(r, m, "minute", c.dispatchMinute) || !whole(r, root, "curfew_hour", c.curfewHour) ||
        !whole(r, root, "slack_min", c.slackMin) || !whole(r, root, "spacing_min", c.spacingMin) ||
        !whole(r, root, "on_time_min", c.onTimeMin)) {
        return false;
    }
    if (!section(r, root, "variation", m) || !r.number(m, "taxi_out_minus_min", c.taxiOutMinusMin) ||
        !r.number(m, "taxi_out_plus_min", c.taxiOutPlusMin) ||
        !r.number(m, "taxi_out_long_chance", c.taxiOutLongChance) ||
        !r.number(m, "taxi_out_long_min_min", c.taxiOutLongMinMin) ||
        !r.number(m, "taxi_out_long_max_min", c.taxiOutLongMaxMin) ||
        !r.number(m, "taxi_in_minus_min", c.taxiInMinusMin) || !r.number(m, "taxi_in_plus_min", c.taxiInPlusMin) ||
        !r.number(m, "airborne_share", c.airborneShare) || !r.number(m, "ground_service_min", c.groundServiceMin)) {
        return false;
    }
    return section(r, root, "admin_fees", m) && r.number(m, "ramp_hours", c.rampHours) &&
           admin(r, m, "narrowbody", c.narrowbody) && admin(r, m, "widebody", c.widebody);
}

}  // namespace

std::optional<RotationConfig> readRotationConfig(const std::filesystem::path& file, std::string* error) {
    const auto text = config::readFile(file, error);
    if (!text) return std::nullopt;
    YamlReader r("rotations.yaml", error);
    const auto root = config::parseYaml(*text, r);
    if (!root) return std::nullopt;
    if (!root->IsMap()) return r.fail(*root, "expected key: value lines"), std::nullopt;
    RotationConfig c;
    if (!parse(r, *root, c)) return std::nullopt;
    return c;
}

std::filesystem::path defaultRotationConfigFile() { return defaultRatesFile().parent_path() / "rotations.yaml"; }

MoneyLine adminFeeLine(const RotationConfig& config, std::string_view family, double blockHours, double distanceNm,
                       double hoursBefore) {
    const AdminFeeRates& a = family == "777" ? config.widebody : config.narrowbody;
    const double progress = config.rampHours > 0 ? std::clamp(hoursBefore / config.rampHours, 0.0, 1.0) : 1.0;
    const double ramp = 1.0 - (1.0 - a.shareAtRampEnd) * progress;
    const double perHour = blockHours > 0 ? (a.perBlockHour + a.perNm * distanceNm / blockHours) * ramp : 0;
    return costLine("admin_fees", "Admin fees", {{blockHours, "h"}}, perHour);
}

}  // namespace blocktime
