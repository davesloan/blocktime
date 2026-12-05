// BlockTime
// Copyright (C) 2026 Dave Sloan
// SPDX-License-Identifier: GPL-3.0-or-later

#include "airline_db.h"

#include <array>
#include <format>
#include <system_error>

#include "app_settings.h"
#include "money_reset.h"

namespace blocktime {

namespace {

// Shapes enforced on every time column (D-081).
#define BT_INSTANT "'[0-9][0-9][0-9][0-9]-[0-1][0-9]-[0-3][0-9]T[0-2][0-9]:[0-5][0-9]:[0-5][0-9]Z'"
#define BT_DATE "'[0-9][0-9][0-9][0-9]-[0-1][0-9]-[0-3][0-9]'"

// Migration 2: the airline schema of milestone 4, exactly as docs/database.md describes it. Number 1 was the Qt
// test's schema and is never applied (D-086).
constexpr const char* kMigration2 = R"sql(
CREATE TABLE fleet (
  fleet_id INTEGER PRIMARY KEY,
  name TEXT NOT NULL UNIQUE CHECK (name <> '')
) STRICT;

CREATE TABLE aircraft_type (
  aircraft_type_id INTEGER PRIMARY KEY,
  code TEXT NOT NULL UNIQUE CHECK (code <> ''),
  family TEXT NOT NULL CHECK (family IN ('737', '777')),
  role TEXT NOT NULL CHECK (role IN ('airliner', 'executive', 'freighter')),
  turnaround_min INTEGER NOT NULL CHECK (turnaround_min > 0),
  cruise_speed_kt INTEGER NOT NULL CHECK (cruise_speed_kt > 0)
) STRICT;

CREATE TABLE airport (
  airport_id INTEGER PRIMARY KEY,
  icao_code TEXT NOT NULL UNIQUE CHECK (length(icao_code) = 4 AND icao_code NOT GLOB '*[^A-Z0-9]*'),
  name TEXT NOT NULL,
  latitude REAL NOT NULL CHECK (latitude BETWEEN -90 AND 90),
  longitude REAL NOT NULL CHECK (longitude BETWEEN -180 AND 180),
  elevation_ft INTEGER NOT NULL,
  country_code TEXT NOT NULL CHECK (length(country_code) = 2),
  time_zone TEXT NOT NULL CHECK (time_zone <> ''),
  longest_runway_ft INTEGER NOT NULL CHECK (longest_runway_ft > 0)
) STRICT;

CREATE TABLE airport_import (
  airport_import_id INTEGER PRIMARY KEY,
  imported_at TEXT NOT NULL CHECK (imported_at GLOB )sql" BT_INSTANT R"sql(),
  airport_count INTEGER NOT NULL CHECK (airport_count >= 0)
) STRICT;

CREATE TABLE airplane (
  airplane_id INTEGER PRIMARY KEY,
  registration TEXT NOT NULL UNIQUE CHECK (registration <> '' AND registration NOT GLOB '*[^A-Z0-9-]*'),
  tail_number TEXT CHECK (tail_number IS NULL OR tail_number <> ''),
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  fleet_id INTEGER NOT NULL REFERENCES fleet ON DELETE RESTRICT,
  airframe_name TEXT NOT NULL CHECK (airframe_name <> ''),
  simbrief_airframe_id TEXT NOT NULL UNIQUE CHECK (simbrief_airframe_id <> ''),
  leased_on TEXT NOT NULL CHECK (leased_on GLOB )sql" BT_DATE R"sql(),
  monthly_lease_cents INTEGER NOT NULL CHECK (monthly_lease_cents > 0 AND monthly_lease_cents % 500 = 0),
  location_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  fuel_on_board_lb INTEGER NOT NULL CHECK (fuel_on_board_lb >= 0),
  awaiting_delivery INTEGER NOT NULL CHECK (awaiting_delivery IN (0, 1)),
  returned_on TEXT CHECK (returned_on IS NULL OR returned_on GLOB )sql" BT_DATE R"sql(),
  return_reason TEXT CHECK (return_reason IS NULL OR return_reason IN ('unpaid')),
  CHECK ((returned_on IS NULL) = (return_reason IS NULL))
) STRICT;
CREATE INDEX airplane_aircraft_type ON airplane (aircraft_type_id);
CREATE INDEX airplane_fleet ON airplane (fleet_id);
CREATE INDEX airplane_location ON airplane (location_airport_id);

CREATE TABLE airplane_cabin (
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  seats INTEGER NOT NULL CHECK (seats > 0),
  PRIMARY KEY (airplane_id, cabin_class)
) STRICT;

CREATE TABLE airplane_hold (
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE CASCADE,
  hold TEXT NOT NULL CHECK (hold IN ('forward', 'aft', 'bulk', 'main_deck')),
  max_lb INTEGER NOT NULL CHECK (max_lb > 0),
  ratio INTEGER NOT NULL CHECK (ratio > 0),
  PRIMARY KEY (airplane_id, hold)
) STRICT;

CREATE TABLE ledger_category (
  code TEXT NOT NULL PRIMARY KEY CHECK (code <> ''),
  label TEXT NOT NULL CHECK (label <> '')
) STRICT;
INSERT INTO ledger_category (code, label) VALUES ('opening_cash', 'Opening cash'), ('lease', 'Lease');

CREATE TABLE ledger_line (
  ledger_line_id INTEGER PRIMARY KEY,
  category TEXT NOT NULL REFERENCES ledger_category ON DELETE RESTRICT,
  posted_at TEXT NOT NULL CHECK (posted_at GLOB )sql" BT_INSTANT R"sql(),
  amount_cents INTEGER NOT NULL CHECK (amount_cents <> 0 AND amount_cents % 500 = 0)
) STRICT;
CREATE INDEX ledger_line_category ON ledger_line (category);
CREATE INDEX ledger_line_posted_at ON ledger_line (posted_at);
CREATE UNIQUE INDEX ledger_line_one_opening_cash ON ledger_line (category) WHERE category = 'opening_cash';

CREATE TABLE lease_charge (
  ledger_line_id INTEGER PRIMARY KEY REFERENCES ledger_line ON DELETE RESTRICT,
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE RESTRICT,
  period_start TEXT NOT NULL CHECK (period_start GLOB )sql" BT_DATE R"sql(),
  UNIQUE (airplane_id, period_start)
) STRICT;
)sql";

// Migration 3: milestone 5's limits and planned flight (docs/database.md, D-100, D-103).
constexpr const char* kMigration3 = R"sql(
CREATE TABLE airplane_limits (
  airplane_id INTEGER PRIMARY KEY REFERENCES airplane ON DELETE CASCADE,
  min_runway_ft INTEGER NOT NULL CHECK (min_runway_ft > 0),
  mlw_lb INTEGER NOT NULL CHECK (mlw_lb > 0),
  passenger_weight_lb INTEGER NOT NULL CHECK (passenger_weight_lb > 0),
  bag_weight_lb INTEGER NOT NULL CHECK (bag_weight_lb >= 0),
  max_payload_lb INTEGER NOT NULL CHECK (max_payload_lb > 0)
) STRICT;

ALTER TABLE airplane ADD COLUMN free_flight_number TEXT
  CHECK (free_flight_number IS NULL OR
         (length(free_flight_number) BETWEEN 1 AND 4 AND free_flight_number NOT GLOB '*[^0-9]*'));
CREATE UNIQUE INDEX airplane_free_flight_number ON airplane (free_flight_number);

CREATE TABLE planned_flight (
  planned_flight_id INTEGER PRIMARY KEY,
  airplane_id INTEGER NOT NULL UNIQUE REFERENCES airplane ON DELETE RESTRICT,
  origin_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  flight_number TEXT NOT NULL CHECK (length(flight_number) BETWEEN 1 AND 4 AND flight_number NOT GLOB '*[^0-9]*'),
  kind TEXT NOT NULL CHECK (kind IN ('passenger', 'vip', 'charter', 'cargo', 'delivery')),
  cargo_lb INTEGER NOT NULL CHECK (cargo_lb >= 0),
  fuel_price_cents_per_100lb INTEGER NOT NULL CHECK (fuel_price_cents_per_100lb > 0),
  planned_at TEXT NOT NULL CHECK (planned_at GLOB )sql" BT_INSTANT R"sql(),
  origin_runway TEXT CHECK (origin_runway IS NULL OR origin_runway <> ''),
  destination_runway TEXT CHECK (destination_runway IS NULL OR destination_runway <> ''),
  CHECK (destination_airport_id <> origin_airport_id),
  CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))
) STRICT;
CREATE INDEX planned_flight_origin ON planned_flight (origin_airport_id);
CREATE INDEX planned_flight_destination ON planned_flight (destination_airport_id);

CREATE TABLE planned_flight_cabin (
  planned_flight_id INTEGER NOT NULL REFERENCES planned_flight ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  passengers INTEGER NOT NULL CHECK (passengers >= 0),
  PRIMARY KEY (planned_flight_id, cabin_class)
) STRICT;

CREATE TABLE simbrief_plan (
  planned_flight_id INTEGER PRIMARY KEY REFERENCES planned_flight ON DELETE CASCADE,
  request_id TEXT NOT NULL CHECK (request_id <> ''),
  generated_at TEXT NOT NULL CHECK (generated_at GLOB )sql" BT_INSTANT R"sql(),
  imported_at TEXT NOT NULL CHECK (imported_at GLOB )sql" BT_INSTANT R"sql(),
  route TEXT NOT NULL,
  origin_runway TEXT NOT NULL,
  destination_runway TEXT NOT NULL,
  cruise_altitude_ft INTEGER NOT NULL CHECK (cruise_altitude_ft > 0),
  est_block_s INTEGER NOT NULL CHECK (est_block_s > 0),
  ramp_fuel_lb INTEGER NOT NULL CHECK (ramp_fuel_lb > 0),
  enroute_burn_lb INTEGER NOT NULL CHECK (enroute_burn_lb > 0),
  est_landing_weight_lb INTEGER NOT NULL CHECK (est_landing_weight_lb > 0),
  origin_transition_altitude_ft INTEGER NOT NULL CHECK (origin_transition_altitude_ft > 0),
  destination_transition_level_ft INTEGER NOT NULL CHECK (destination_transition_level_ft > 0),
  ofp_json TEXT NOT NULL CHECK (ofp_json <> '')
) STRICT;
)sql";

// Migration 4: milestone 6's flights as history, the matching check's sim folder (docs/database.md, D-112, D-115).
constexpr const char* kMigration4 = R"sql(
ALTER TABLE aircraft_type ADD COLUMN sim_folder TEXT NOT NULL DEFAULT '';

CREATE TABLE flight (
  flight_id INTEGER PRIMARY KEY,
  log_flight_id TEXT NOT NULL UNIQUE CHECK (log_flight_id <> ''),
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE RESTRICT,
  flight_number TEXT NOT NULL CHECK (length(flight_number) BETWEEN 1 AND 4 AND flight_number NOT GLOB '*[^0-9]*'),
  kind TEXT NOT NULL CHECK (kind IN ('passenger', 'vip', 'charter', 'cargo', 'delivery')),
  origin_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  planned_destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  arrival_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  cargo_lb INTEGER NOT NULL CHECK (cargo_lb >= 0),
  fuel_price_cents_per_100lb INTEGER NOT NULL CHECK (fuel_price_cents_per_100lb > 0),
  planned_at TEXT NOT NULL CHECK (planned_at GLOB )sql" BT_INSTANT R"sql(),
  block_out_at TEXT NOT NULL CHECK (block_out_at GLOB )sql" BT_INSTANT R"sql(),
  block_in_at TEXT NOT NULL CHECK (block_in_at GLOB )sql" BT_INSTANT R"sql(),
  fuel_on_record_lb INTEGER NOT NULL CHECK (fuel_on_record_lb >= 0),
  fuel_out_lb INTEGER NOT NULL CHECK (fuel_out_lb >= 0),
  fuel_in_lb INTEGER NOT NULL CHECK (fuel_in_lb >= 0),
  origin_runway TEXT CHECK (origin_runway IS NULL OR origin_runway <> ''),
  destination_runway TEXT CHECK (destination_runway IS NULL OR destination_runway <> ''),
  CHECK (block_in_at > block_out_at),
  CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))
) STRICT;
CREATE INDEX flight_airplane ON flight (airplane_id);
CREATE INDEX flight_origin ON flight (origin_airport_id);
CREATE INDEX flight_planned_destination ON flight (planned_destination_airport_id);
CREATE INDEX flight_arrival ON flight (arrival_airport_id);
CREATE INDEX flight_block_in ON flight (block_in_at);

CREATE TABLE flight_cabin (
  flight_id INTEGER NOT NULL REFERENCES flight ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  passengers INTEGER NOT NULL CHECK (passengers >= 0),
  PRIMARY KEY (flight_id, cabin_class)
) STRICT;

CREATE TABLE flight_plan (
  flight_id INTEGER PRIMARY KEY REFERENCES flight ON DELETE RESTRICT,
  request_id TEXT NOT NULL CHECK (request_id <> ''),
  generated_at TEXT NOT NULL CHECK (generated_at GLOB )sql" BT_INSTANT R"sql(),
  imported_at TEXT NOT NULL CHECK (imported_at GLOB )sql" BT_INSTANT R"sql(),
  route TEXT NOT NULL,
  origin_runway TEXT NOT NULL,
  destination_runway TEXT NOT NULL,
  cruise_altitude_ft INTEGER NOT NULL CHECK (cruise_altitude_ft > 0),
  est_block_s INTEGER NOT NULL CHECK (est_block_s > 0),
  ramp_fuel_lb INTEGER NOT NULL CHECK (ramp_fuel_lb > 0),
  enroute_burn_lb INTEGER NOT NULL CHECK (enroute_burn_lb > 0),
  est_landing_weight_lb INTEGER NOT NULL CHECK (est_landing_weight_lb > 0),
  origin_transition_altitude_ft INTEGER NOT NULL CHECK (origin_transition_altitude_ft > 0),
  destination_transition_level_ft INTEGER NOT NULL CHECK (destination_transition_level_ft > 0),
  ofp_json TEXT NOT NULL CHECK (ofp_json <> '')
) STRICT;

CREATE TABLE flight_money_line (
  ledger_line_id INTEGER PRIMARY KEY REFERENCES ledger_line ON DELETE RESTRICT,
  flight_id INTEGER NOT NULL REFERENCES flight ON DELETE RESTRICT
) STRICT;
CREATE INDEX flight_money_line_flight ON flight_money_line (flight_id);

INSERT INTO ledger_category (code, label) VALUES
  ('economy_fares', 'Economy fares'), ('business_fares', 'Business fares'), ('first_fares', 'First fares'),
  ('vip_fares', 'VIP fares'), ('charter', 'Charter'), ('cargo', 'Cargo'), ('fuel', 'Fuel'),
  ('landing_fee', 'Landing fee'), ('gate', 'Departure / gate'), ('handling', 'Ground handling'),
  ('ga_services', 'GA services'), ('atc', 'ATC / navigation'), ('catering', 'Catering'),
  ('cargo_handling', 'Cargo handling'), ('pilots', 'Pilots'), ('flight_attendants', 'Flight attendants'),
  ('maintenance', 'Maintenance');
)sql";

// Milestone 8 (D-137): each settled flight's phase starts and its completed GSX services, for the leg templates
// (D-075). Written once each; deboarding comes after block in, so its row is added when it ends. CASCADE as on
// flight_cabin: only tests delete flights. Both keys lead with flight_id, so the foreign key is indexed.
constexpr const char* kMigration5 = R"sql(
CREATE TABLE flight_phase (
  flight_id INTEGER NOT NULL REFERENCES flight ON DELETE CASCADE,
  seq INTEGER NOT NULL CHECK (seq >= 0),
  phase TEXT NOT NULL CHECK (phase IN ('pushback', 'taxi_out', 'takeoff', 'climb', 'cruise', 'descent', 'approach',
                                       'go_around', 'landing', 'taxi_in', 'arrived')),
  started_at TEXT NOT NULL CHECK (started_at GLOB )sql" BT_INSTANT R"sql(),
  PRIMARY KEY (flight_id, seq)
) STRICT;

CREATE TABLE flight_service (
  flight_service_id INTEGER PRIMARY KEY,
  flight_id INTEGER NOT NULL REFERENCES flight ON DELETE CASCADE,
  service TEXT NOT NULL CHECK (service IN ('catering', 'refuelling', 'boarding', 'deboarding')),
  started_at TEXT NOT NULL CHECK (started_at GLOB )sql" BT_INSTANT R"sql(),
  ended_at TEXT NOT NULL CHECK (ended_at GLOB )sql" BT_INSTANT R"sql(),
  CHECK (ended_at >= started_at),
  UNIQUE (flight_id, service, started_at)
) STRICT;
)sql";

// Milestone 9 (D-148): the parking spot at block out and block in, as the recorder named it ("Gate D14"). NULL when
// no spot was within 40 m, the airport's spots weren't loaded, or the flight is from before 0.10.0.
constexpr const char* kMigration6 = R"sql(
ALTER TABLE flight ADD COLUMN origin_parking TEXT CHECK (origin_parking IS NULL OR origin_parking <> '');
ALTER TABLE flight ADD COLUMN arrival_parking TEXT CHECK (arrival_parking IS NULL OR arrival_parking <> '');
)sql";

// Milestone 10 (D-160, docs/database.md): what each procedure check measured, or why it couldn't be, the landing's
// facts and Claude's review. Written once each; the scores are computed from them when shown. CASCADE as on
// flight_phase: only tests delete flights. The composite keys lead with flight_id, so those foreign keys are indexed.
constexpr const char* kMigration7 = R"sql(
CREATE TABLE check_part (code TEXT PRIMARY KEY CHECK (code <> '')) STRICT;
INSERT INTO check_part (code) VALUES
  ('beacon_late_s'), ('belts_off_departure_s'), ('taxi_max_kt'), ('origin_baro_off_tenths'), ('takeoff_strobes'),
  ('takeoff_landing_lights'), ('over_250_s'), ('std_late_s'), ('belts_off_descent_s'), ('destination_baro_off_tenths'),
  ('landing_lights_off_s'), ('stable_gear_down'), ('stable_landing_flaps'), ('stable_sink_fpm'),
  ('stable_vref_offset_kt'), ('stable_lined_up'), ('strobes_on_after_landing_s');

CREATE TABLE check_skip_reason (code TEXT PRIMARY KEY CHECK (code <> '')) STRICT;
INSERT INTO check_skip_reason (code) VALUES ('no_pmdg_data'), ('no_vref'), ('no_atis'), ('no_marker'), ('diverted');

CREATE TABLE flight_debrief (
  flight_id INTEGER PRIMARY KEY REFERENCES flight ON DELETE CASCADE,
  family TEXT NOT NULL CHECK (family IN ('737', '777'))
) STRICT;

CREATE TABLE flight_check_value (
  flight_id INTEGER NOT NULL REFERENCES flight_debrief ON DELETE CASCADE,
  part TEXT NOT NULL REFERENCES check_part ON DELETE RESTRICT,
  value INTEGER NOT NULL,
  PRIMARY KEY (flight_id, part)
) STRICT;
CREATE INDEX flight_check_value_part ON flight_check_value (part);

CREATE TABLE flight_check_skip (
  flight_id INTEGER NOT NULL REFERENCES flight_debrief ON DELETE CASCADE,
  part TEXT NOT NULL REFERENCES check_part ON DELETE RESTRICT,
  reason TEXT NOT NULL REFERENCES check_skip_reason ON DELETE RESTRICT,
  PRIMARY KEY (flight_id, part)
) STRICT;
CREATE INDEX flight_check_skip_part ON flight_check_skip (part);
CREATE INDEX flight_check_skip_reason ON flight_check_skip (reason);

CREATE TABLE flight_landing (
  flight_id INTEGER PRIMARY KEY REFERENCES flight_debrief ON DELETE CASCADE,
  vs_fpm INTEGER NOT NULL CHECK (vs_fpm >= 0),
  g_hundredths INTEGER NOT NULL CHECK (g_hundredths >= 0),
  bounces INTEGER NOT NULL CHECK (bounces >= 0),
  ias_kt INTEGER NOT NULL CHECK (ias_kt >= 0),
  heading_true_deg INTEGER NOT NULL CHECK (heading_true_deg BETWEEN 0 AND 359),
  wind_dir_deg INTEGER NOT NULL CHECK (wind_dir_deg BETWEEN 0 AND 359),
  wind_kt INTEGER NOT NULL CHECK (wind_kt >= 0),
  sim_pitch_tenths INTEGER,
  bank_tenths INTEGER,
  vref_kt INTEGER CHECK (vref_kt IS NULL OR vref_kt > 0),
  off_centreline_dm INTEGER,
  off_heading_tenths INTEGER
) STRICT;

CREATE TABLE flight_review (
  flight_id INTEGER PRIMARY KEY REFERENCES flight_debrief ON DELETE CASCADE,
  summary TEXT NOT NULL,
  landing TEXT NOT NULL,
  atc TEXT NOT NULL,
  model TEXT NOT NULL CHECK (model <> ''),
  written_at TEXT NOT NULL CHECK (written_at GLOB )sql" BT_INSTANT R"sql()
) STRICT;

CREATE TABLE flight_review_item (
  flight_id INTEGER NOT NULL REFERENCES flight_review ON DELETE CASCADE,
  seq INTEGER NOT NULL CHECK (seq >= 0),
  text TEXT NOT NULL CHECK (text <> ''),
  PRIMARY KEY (flight_id, seq)
) STRICT;
)sql";

// Two APU checks (D-172, D-173): the APU off by the transition altitude, and switched on by engine shutdown at block in.
// Flights measured before them have neither part and show both as not checked.
constexpr const char* kMigration8 = R"sql(
INSERT INTO check_part (code) VALUES ('apu_on_after_transition_s'), ('apu_on_at_shutdown');
)sql";

// D-181: the dashboard's "San Diego to Las Vegas". Filled by blocktime-import from OurAirports' municipality.
constexpr const char* kMigration9 = R"sql(
ALTER TABLE airport ADD COLUMN city TEXT NOT NULL DEFAULT '';
)sql";

// Migration 10 (D-238, review 2.1): the sets that will grow become lookup tables. Flight kinds will gain positioning
// legs and background flights; return reasons gain 'returned' with the settings screen. A rebuild by SQLite's 12-step
// recipe (it runs with foreign keys off, D-238): each table is recreated with its columns in the same order and every
// other rule as it was, the rows copied, the old table dropped and its indexes made again. The cargo rule names two
// kinds, so it stays a CHECK.
constexpr const char* kMigration10 = R"sql(
CREATE TABLE flight_kind (code TEXT PRIMARY KEY CHECK (code <> '')) STRICT;
INSERT INTO flight_kind (code) VALUES ('passenger'), ('vip'), ('charter'), ('cargo'), ('delivery');

CREATE TABLE return_reason (code TEXT PRIMARY KEY CHECK (code <> '')) STRICT;
INSERT INTO return_reason (code) VALUES ('unpaid');

CREATE TABLE airplane_new (
  airplane_id INTEGER PRIMARY KEY,
  registration TEXT NOT NULL UNIQUE CHECK (registration <> '' AND registration NOT GLOB '*[^A-Z0-9-]*'),
  tail_number TEXT CHECK (tail_number IS NULL OR tail_number <> ''),
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  fleet_id INTEGER NOT NULL REFERENCES fleet ON DELETE RESTRICT,
  airframe_name TEXT NOT NULL CHECK (airframe_name <> ''),
  simbrief_airframe_id TEXT NOT NULL UNIQUE CHECK (simbrief_airframe_id <> ''),
  leased_on TEXT NOT NULL CHECK (leased_on GLOB )sql" BT_DATE R"sql(),
  monthly_lease_cents INTEGER NOT NULL CHECK (monthly_lease_cents > 0 AND monthly_lease_cents % 500 = 0),
  location_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  fuel_on_board_lb INTEGER NOT NULL CHECK (fuel_on_board_lb >= 0),
  awaiting_delivery INTEGER NOT NULL CHECK (awaiting_delivery IN (0, 1)),
  returned_on TEXT CHECK (returned_on IS NULL OR returned_on GLOB )sql" BT_DATE R"sql(),
  return_reason TEXT REFERENCES return_reason ON DELETE RESTRICT,
  free_flight_number TEXT
    CHECK (free_flight_number IS NULL OR
           (length(free_flight_number) BETWEEN 1 AND 4 AND free_flight_number NOT GLOB '*[^0-9]*')),
  CHECK ((returned_on IS NULL) = (return_reason IS NULL))
) STRICT;
INSERT INTO airplane_new (airplane_id, registration, tail_number, aircraft_type_id, fleet_id, airframe_name,
                          simbrief_airframe_id, leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb,
                          awaiting_delivery, returned_on, return_reason, free_flight_number)
  SELECT airplane_id, registration, tail_number, aircraft_type_id, fleet_id, airframe_name, simbrief_airframe_id,
         leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb, awaiting_delivery, returned_on,
         return_reason, free_flight_number FROM airplane;
DROP TABLE airplane;
ALTER TABLE airplane_new RENAME TO airplane;
CREATE INDEX airplane_aircraft_type ON airplane (aircraft_type_id);
CREATE INDEX airplane_fleet ON airplane (fleet_id);
CREATE INDEX airplane_location ON airplane (location_airport_id);
CREATE UNIQUE INDEX airplane_free_flight_number ON airplane (free_flight_number);
CREATE INDEX airplane_return_reason ON airplane (return_reason);

CREATE TABLE planned_flight_new (
  planned_flight_id INTEGER PRIMARY KEY,
  airplane_id INTEGER NOT NULL UNIQUE REFERENCES airplane ON DELETE RESTRICT,
  origin_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  flight_number TEXT NOT NULL CHECK (length(flight_number) BETWEEN 1 AND 4 AND flight_number NOT GLOB '*[^0-9]*'),
  kind TEXT NOT NULL REFERENCES flight_kind ON DELETE RESTRICT,
  cargo_lb INTEGER NOT NULL CHECK (cargo_lb >= 0),
  fuel_price_cents_per_100lb INTEGER NOT NULL CHECK (fuel_price_cents_per_100lb > 0),
  planned_at TEXT NOT NULL CHECK (planned_at GLOB )sql" BT_INSTANT R"sql(),
  origin_runway TEXT CHECK (origin_runway IS NULL OR origin_runway <> ''),
  destination_runway TEXT CHECK (destination_runway IS NULL OR destination_runway <> ''),
  CHECK (destination_airport_id <> origin_airport_id),
  CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))
) STRICT;
INSERT INTO planned_flight_new (planned_flight_id, airplane_id, origin_airport_id, destination_airport_id,
                                flight_number, kind, cargo_lb, fuel_price_cents_per_100lb, planned_at, origin_runway,
                                destination_runway)
  SELECT planned_flight_id, airplane_id, origin_airport_id, destination_airport_id, flight_number, kind, cargo_lb,
         fuel_price_cents_per_100lb, planned_at, origin_runway, destination_runway FROM planned_flight;
DROP TABLE planned_flight;
ALTER TABLE planned_flight_new RENAME TO planned_flight;
CREATE INDEX planned_flight_origin ON planned_flight (origin_airport_id);
CREATE INDEX planned_flight_destination ON planned_flight (destination_airport_id);
CREATE INDEX planned_flight_kind ON planned_flight (kind);

CREATE TABLE flight_new (
  flight_id INTEGER PRIMARY KEY,
  log_flight_id TEXT NOT NULL UNIQUE CHECK (log_flight_id <> ''),
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE RESTRICT,
  flight_number TEXT NOT NULL CHECK (length(flight_number) BETWEEN 1 AND 4 AND flight_number NOT GLOB '*[^0-9]*'),
  kind TEXT NOT NULL REFERENCES flight_kind ON DELETE RESTRICT,
  origin_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  planned_destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  arrival_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  cargo_lb INTEGER NOT NULL CHECK (cargo_lb >= 0),
  fuel_price_cents_per_100lb INTEGER NOT NULL CHECK (fuel_price_cents_per_100lb > 0),
  planned_at TEXT NOT NULL CHECK (planned_at GLOB )sql" BT_INSTANT R"sql(),
  block_out_at TEXT NOT NULL CHECK (block_out_at GLOB )sql" BT_INSTANT R"sql(),
  block_in_at TEXT NOT NULL CHECK (block_in_at GLOB )sql" BT_INSTANT R"sql(),
  fuel_on_record_lb INTEGER NOT NULL CHECK (fuel_on_record_lb >= 0),
  fuel_out_lb INTEGER NOT NULL CHECK (fuel_out_lb >= 0),
  fuel_in_lb INTEGER NOT NULL CHECK (fuel_in_lb >= 0),
  origin_runway TEXT CHECK (origin_runway IS NULL OR origin_runway <> ''),
  destination_runway TEXT CHECK (destination_runway IS NULL OR destination_runway <> ''),
  origin_parking TEXT CHECK (origin_parking IS NULL OR origin_parking <> ''),
  arrival_parking TEXT CHECK (arrival_parking IS NULL OR arrival_parking <> ''),
  CHECK (block_in_at > block_out_at),
  CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))
) STRICT;
INSERT INTO flight_new (flight_id, log_flight_id, airplane_id, flight_number, kind, origin_airport_id,
                        planned_destination_airport_id, arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb,
                        planned_at, block_out_at, block_in_at, fuel_on_record_lb, fuel_out_lb, fuel_in_lb,
                        origin_runway, destination_runway, origin_parking, arrival_parking)
  SELECT flight_id, log_flight_id, airplane_id, flight_number, kind, origin_airport_id, planned_destination_airport_id,
         arrival_airport_id, cargo_lb, fuel_price_cents_per_100lb, planned_at, block_out_at, block_in_at,
         fuel_on_record_lb, fuel_out_lb, fuel_in_lb, origin_runway, destination_runway, origin_parking,
         arrival_parking FROM flight;
DROP TABLE flight;
ALTER TABLE flight_new RENAME TO flight;
CREATE INDEX flight_airplane ON flight (airplane_id);
CREATE INDEX flight_origin ON flight (origin_airport_id);
CREATE INDEX flight_planned_destination ON flight (planned_destination_airport_id);
CREATE INDEX flight_arrival ON flight (arrival_airport_id);
CREATE INDEX flight_block_in ON flight (block_in_at);
CREATE INDEX flight_kind_code ON flight (kind);
)sql";

// Migration 11 (milestone 15b, docs/fleet.md): airplanes are leased in the app from a SimBrief screenshot (D-242) and
// fleets are gone (D-244). airplane is rebuilt without fleet_id; its registration, SimBrief airframe and flight number
// are unique among airplanes in the fleet only, so a returned plane can be leased again (D-246). The screenshot's
// other values, instant delivery and the lease refund get their tables.
constexpr const char* kMigration11 = R"sql(
CREATE TABLE airplane_new (
  airplane_id INTEGER PRIMARY KEY,
  registration TEXT NOT NULL CHECK (registration <> '' AND registration NOT GLOB '*[^A-Z0-9-]*'),
  tail_number TEXT CHECK (tail_number IS NULL OR tail_number <> ''),
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  airframe_name TEXT NOT NULL CHECK (airframe_name <> ''),
  simbrief_airframe_id TEXT NOT NULL CHECK (simbrief_airframe_id <> ''),
  leased_on TEXT NOT NULL CHECK (leased_on GLOB )sql" BT_DATE R"sql(),
  monthly_lease_cents INTEGER NOT NULL CHECK (monthly_lease_cents > 0 AND monthly_lease_cents % 500 = 0),
  location_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  fuel_on_board_lb INTEGER NOT NULL CHECK (fuel_on_board_lb >= 0),
  awaiting_delivery INTEGER NOT NULL CHECK (awaiting_delivery IN (0, 1)),
  returned_on TEXT CHECK (returned_on IS NULL OR returned_on GLOB )sql" BT_DATE R"sql(),
  return_reason TEXT REFERENCES return_reason ON DELETE RESTRICT,
  free_flight_number TEXT
    CHECK (free_flight_number IS NULL OR
           (length(free_flight_number) BETWEEN 1 AND 4 AND free_flight_number NOT GLOB '*[^0-9]*')),
  CHECK ((returned_on IS NULL) = (return_reason IS NULL))
) STRICT;
INSERT INTO airplane_new (airplane_id, registration, tail_number, aircraft_type_id, airframe_name,
                          simbrief_airframe_id, leased_on, monthly_lease_cents, location_airport_id, fuel_on_board_lb,
                          awaiting_delivery, returned_on, return_reason, free_flight_number)
  SELECT airplane_id, registration, tail_number, aircraft_type_id, airframe_name, simbrief_airframe_id, leased_on,
         monthly_lease_cents, location_airport_id, fuel_on_board_lb, awaiting_delivery, returned_on, return_reason,
         free_flight_number FROM airplane;
DROP TABLE airplane;
ALTER TABLE airplane_new RENAME TO airplane;
CREATE INDEX airplane_aircraft_type ON airplane (aircraft_type_id);
CREATE INDEX airplane_location ON airplane (location_airport_id);
CREATE INDEX airplane_return_reason ON airplane (return_reason);
CREATE UNIQUE INDEX airplane_registration_in_fleet ON airplane (registration) WHERE returned_on IS NULL;
CREATE UNIQUE INDEX airplane_simbrief_in_fleet ON airplane (simbrief_airframe_id) WHERE returned_on IS NULL;
CREATE UNIQUE INDEX airplane_free_flight_number ON airplane (free_flight_number) WHERE returned_on IS NULL;
DROP TABLE fleet;

INSERT INTO return_reason (code) VALUES ('returned');
INSERT INTO ledger_category (code, label) VALUES ('delivery_fee', 'Delivery fee'), ('lease_refund', 'Lease refund');

CREATE TABLE airplane_simbrief (
  airplane_id INTEGER PRIMARY KEY REFERENCES airplane ON DELETE CASCADE,
  read_at TEXT NOT NULL CHECK (read_at GLOB )sql" BT_INSTANT R"sql(),
  base_type TEXT NOT NULL CHECK (base_type <> ''),
  max_passengers INTEGER NOT NULL CHECK (max_passengers >= 0),
  empty_weight_lb INTEGER NOT NULL CHECK (empty_weight_lb > 0),
  mzfw_lb INTEGER NOT NULL CHECK (mzfw_lb > empty_weight_lb),
  mtow_lb INTEGER NOT NULL CHECK (mtow_lb > 0),
  max_fuel_lb INTEGER NOT NULL CHECK (max_fuel_lb > 0),
  max_cargo_lb INTEGER NOT NULL CHECK (max_cargo_lb > 0)
) STRICT;

CREATE TABLE instant_delivery (
  instant_delivery_id INTEGER PRIMARY KEY,
  airplane_id INTEGER NOT NULL UNIQUE REFERENCES airplane ON DELETE RESTRICT,
  from_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  to_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  CHECK (to_airport_id <> from_airport_id)
) STRICT;
CREATE INDEX instant_delivery_from ON instant_delivery (from_airport_id);
CREATE INDEX instant_delivery_to ON instant_delivery (to_airport_id);

CREATE TABLE instant_delivery_line (
  ledger_line_id INTEGER PRIMARY KEY REFERENCES ledger_line ON DELETE RESTRICT,
  instant_delivery_id INTEGER NOT NULL REFERENCES instant_delivery ON DELETE RESTRICT
) STRICT;
CREATE INDEX instant_delivery_line_delivery ON instant_delivery_line (instant_delivery_id);

CREATE TABLE lease_refund (
  ledger_line_id INTEGER PRIMARY KEY REFERENCES ledger_line ON DELETE RESTRICT,
  airplane_id INTEGER NOT NULL UNIQUE REFERENCES airplane ON DELETE RESTRICT
) STRICT;
)sql";

// Migration 12 (milestone 16, D-222, D-251): the accepted breakdown, linked to the planned flight and moved to the
// settled flight at settlement, and the extra fuel sent to SimBrief. Additive: no rebuild.
constexpr const char* kMigration12 = R"sql(
ALTER TABLE planned_flight ADD COLUMN additional_fuel_lb INTEGER NOT NULL DEFAULT 0 CHECK (additional_fuel_lb >= 0);
ALTER TABLE flight ADD COLUMN additional_fuel_lb INTEGER NOT NULL DEFAULT 0 CHECK (additional_fuel_lb >= 0);

CREATE TABLE accepted_breakdown (
  accepted_breakdown_id INTEGER PRIMARY KEY,
  accepted_at TEXT NOT NULL CHECK (accepted_at GLOB )sql" BT_INSTANT R"sql(),
  at_block_out INTEGER NOT NULL CHECK (at_block_out IN (0, 1))
) STRICT;

CREATE TABLE accepted_line (
  accepted_breakdown_id INTEGER NOT NULL REFERENCES accepted_breakdown ON DELETE CASCADE,
  position INTEGER NOT NULL CHECK (position >= 0),
  category TEXT NOT NULL REFERENCES ledger_category (code) ON DELETE RESTRICT,
  label TEXT NOT NULL CHECK (label <> ''),
  cents INTEGER NOT NULL CHECK (cents % 500 = 0),
  rate_micro_dollars INTEGER NOT NULL,
  rate_basis INTEGER NOT NULL CHECK (rate_basis >= 1),
  rate_unit TEXT NOT NULL,
  PRIMARY KEY (accepted_breakdown_id, position)
) STRICT;
CREATE INDEX accepted_line_category ON accepted_line (category);

CREATE TABLE accepted_line_quantity (
  accepted_breakdown_id INTEGER NOT NULL,
  position INTEGER NOT NULL,
  quantity_position INTEGER NOT NULL CHECK (quantity_position >= 0),
  value REAL NOT NULL CHECK (value >= 0),
  unit TEXT NOT NULL CHECK (unit <> ''),
  PRIMARY KEY (accepted_breakdown_id, position, quantity_position),
  FOREIGN KEY (accepted_breakdown_id, position) REFERENCES accepted_line ON DELETE CASCADE
) STRICT;

CREATE TABLE planned_flight_acceptance (
  planned_flight_id INTEGER PRIMARY KEY REFERENCES planned_flight ON DELETE CASCADE,
  accepted_breakdown_id INTEGER NOT NULL UNIQUE REFERENCES accepted_breakdown ON DELETE RESTRICT
) STRICT;

CREATE TABLE flight_acceptance (
  flight_id INTEGER PRIMARY KEY REFERENCES flight ON DELETE RESTRICT,
  accepted_breakdown_id INTEGER NOT NULL UNIQUE REFERENCES accepted_breakdown ON DELETE RESTRICT
) STRICT;
)sql";


using detail::Migration;

// D-254: the destination altimeter in seconds late, like STD. Flights measured before it keep
// destination_baro_off_tenths (stored measurements are never rewritten).
constexpr const char* kMigration13 = R"sql(
INSERT INTO check_part (code) VALUES ('destination_baro_late_s');
)sql";

// Milestone 17 (D-262): the landing's runway ('' when none was named) and where the wheels touched, measured from the
// displaced threshold the sim gives. Information only, never scored; NULL on flights measured before 0.20.0 or on a
// runway whose threshold wasn't read.
constexpr const char* kMigration14 = R"sql(
ALTER TABLE flight_landing ADD COLUMN runway TEXT NOT NULL DEFAULT '';
ALTER TABLE flight_landing ADD COLUMN past_threshold_m INTEGER
  CHECK (past_threshold_m IS NULL OR past_threshold_m BETWEEN -5000 AND 10000);
ALTER TABLE flight_landing ADD COLUMN touchdown_off_centreline_dm INTEGER;
)sql";

// D-282: the handling line is "Ground crew" everywhere, like the board's GRD CREW. Only the lookup's label; ledger
// lines keep their code.
constexpr const char* kMigration15 = R"sql(
UPDATE ledger_category SET label = 'Ground crew' WHERE code = 'handling';
)sql";

// Milestone 18 (docs/money.md, D-284 to D-288): the money's fresh start. The lease is charged per block hour as a line
// on each flight, so airplane is rebuilt with hourly_lease_cents in monthly_lease_cents' place (each airplane's value
// from its type's new rate, frozen here, never read from the aircraft files) and the monthly lease's tables go. The
// ledger is emptied; the C++ step prices every settled flight again (money_reset.cpp, D-288). instant_delivery stays
// as the record of where a plane was delivered.
constexpr const char* kMigration16 = R"sql(
CREATE TABLE airplane_new (
  airplane_id INTEGER PRIMARY KEY,
  registration TEXT NOT NULL CHECK (registration <> '' AND registration NOT GLOB '*[^A-Z0-9-]*'),
  tail_number TEXT CHECK (tail_number IS NULL OR tail_number <> ''),
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  airframe_name TEXT NOT NULL CHECK (airframe_name <> ''),
  simbrief_airframe_id TEXT NOT NULL CHECK (simbrief_airframe_id <> ''),
  leased_on TEXT NOT NULL CHECK (leased_on GLOB )sql" BT_DATE R"sql(),
  hourly_lease_cents INTEGER NOT NULL CHECK (hourly_lease_cents > 0 AND hourly_lease_cents % 500 = 0),
  location_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  fuel_on_board_lb INTEGER NOT NULL CHECK (fuel_on_board_lb >= 0),
  awaiting_delivery INTEGER NOT NULL CHECK (awaiting_delivery IN (0, 1)),
  returned_on TEXT CHECK (returned_on IS NULL OR returned_on GLOB )sql" BT_DATE R"sql(),
  return_reason TEXT REFERENCES return_reason ON DELETE RESTRICT,
  free_flight_number TEXT
    CHECK (free_flight_number IS NULL OR
           (length(free_flight_number) BETWEEN 1 AND 4 AND free_flight_number NOT GLOB '*[^0-9]*')),
  CHECK ((returned_on IS NULL) = (return_reason IS NULL))
) STRICT;
INSERT INTO airplane_new (airplane_id, registration, tail_number, aircraft_type_id, airframe_name,
                          simbrief_airframe_id, leased_on, hourly_lease_cents, location_airport_id, fuel_on_board_lb,
                          awaiting_delivery, returned_on, return_reason, free_flight_number)
  SELECT a.airplane_id, a.registration, a.tail_number, a.aircraft_type_id, a.airframe_name, a.simbrief_airframe_id,
         a.leased_on,
         CASE t.code WHEN '737-600' THEN 50000 WHEN '737-800 BBJ2' THEN 60000 WHEN '737-800' THEN 94000
                     WHEN '737-800 BCF' THEN 34000 WHEN '777-200ER' THEN 327000 WHEN '777-300ER' THEN 400000
                     WHEN '777F' THEN 519500 END,
         a.location_airport_id, a.fuel_on_board_lb, a.awaiting_delivery, a.returned_on, a.return_reason,
         a.free_flight_number
  FROM airplane a JOIN aircraft_type t USING (aircraft_type_id);
DROP TABLE airplane;
ALTER TABLE airplane_new RENAME TO airplane;
CREATE INDEX airplane_aircraft_type ON airplane (aircraft_type_id);
CREATE INDEX airplane_location ON airplane (location_airport_id);
CREATE INDEX airplane_return_reason ON airplane (return_reason);
CREATE UNIQUE INDEX airplane_registration_in_fleet ON airplane (registration) WHERE returned_on IS NULL;
CREATE UNIQUE INDEX airplane_simbrief_in_fleet ON airplane (simbrief_airframe_id) WHERE returned_on IS NULL;
CREATE UNIQUE INDEX airplane_free_flight_number ON airplane (free_flight_number) WHERE returned_on IS NULL;

DROP TABLE lease_charge;
DROP TABLE lease_refund;
DROP TABLE instant_delivery_line;

DELETE FROM flight_money_line;
DELETE FROM ledger_line;
DROP INDEX ledger_line_one_opening_cash;

-- A planned flight's acceptance was priced at the old rates: it's dropped, and the flight is priced again when Dave
-- accepts or re-imports it (docs/money.md). Foreign keys are off here, so nothing cascades.
DELETE FROM accepted_line_quantity WHERE accepted_breakdown_id IN
  (SELECT accepted_breakdown_id FROM planned_flight_acceptance);
DELETE FROM accepted_line WHERE accepted_breakdown_id IN (SELECT accepted_breakdown_id FROM planned_flight_acceptance);
DELETE FROM accepted_breakdown WHERE accepted_breakdown_id IN
  (SELECT accepted_breakdown_id FROM planned_flight_acceptance);
DELETE FROM planned_flight_acceptance;

DELETE FROM ledger_category WHERE code IN ('opening_cash', 'delivery_fee', 'lease_refund');
INSERT INTO ledger_category (code, label) VALUES ('self_delivery_bonus', 'Self-Delivery Bonus');
)sql";

// Fix step 4 (D-300, D-301): a settled flight's track, written once when it settles or by the startup backfill from
// its log. One flight_track row per flight (distance over every sample, before thinning; the highest altitude from
// telemetry) and its points thinned by shape. No row: the flight's log wasn't found, and the map draws the airports.
constexpr const char* kMigration17 = R"sql(
CREATE TABLE flight_track (
  flight_id INTEGER PRIMARY KEY REFERENCES flight ON DELETE CASCADE,
  distance_m INTEGER NOT NULL CHECK (distance_m >= 0),
  max_alt_ft INTEGER NOT NULL CHECK (max_alt_ft BETWEEN -2000 AND 200000)
) STRICT;
CREATE TABLE flight_track_point (
  flight_id INTEGER NOT NULL REFERENCES flight_track ON DELETE CASCADE,
  seq INTEGER NOT NULL CHECK (seq >= 0),
  lat REAL NOT NULL CHECK (lat BETWEEN -90 AND 90),
  lon REAL NOT NULL CHECK (lon BETWEEN -180 AND 180),
  alt_ft INTEGER NOT NULL CHECK (alt_ft BETWEEN -2000 AND 200000),
  PRIMARY KEY (flight_id, seq)
) STRICT;
)sql";

// Milestone 18c, ships (docs/ships.md, D-304, D-305): one SimBrief profile per layout, shared by its ships. A layout
// table (synced from the aircraft files at start, like aircraft_type) owns the seats and hold shares, and its
// simbrief_profile row what the screenshot gave. airplane is rebuilt with layout_id in place of its type, layout name,
// registration, tail number and SimBrief airframe, keeping every airplane_id (its ship number); the four per-airplane
// tables go. The 737-800 layouts take Dave's names, and the 737-600 type goes if no ship uses it.
constexpr const char* kMigration18 = R"sql(
CREATE TABLE layout (
  layout_id INTEGER PRIMARY KEY,
  aircraft_type_id INTEGER NOT NULL REFERENCES aircraft_type ON DELETE RESTRICT,
  name TEXT NOT NULL UNIQUE CHECK (name <> '')
) STRICT;
CREATE INDEX layout_aircraft_type ON layout (aircraft_type_id);

CREATE TABLE layout_cabin (
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  seats INTEGER NOT NULL CHECK (seats > 0),
  PRIMARY KEY (layout_id, cabin_class)
) STRICT;

CREATE TABLE layout_hold (
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE CASCADE,
  hold TEXT NOT NULL CHECK (hold IN ('forward', 'aft', 'bulk', 'main_deck')),
  share_lb INTEGER NOT NULL CHECK (share_lb > 0),
  ratio INTEGER NOT NULL CHECK (ratio > 0),
  PRIMARY KEY (layout_id, hold)
) STRICT;

CREATE TABLE simbrief_profile (
  layout_id INTEGER PRIMARY KEY REFERENCES layout ON DELETE CASCADE,
  simbrief_airframe_id TEXT NOT NULL UNIQUE CHECK (simbrief_airframe_id <> ''),
  read_at TEXT NOT NULL CHECK (read_at GLOB )sql" BT_INSTANT R"sql(),
  base_type TEXT NOT NULL CHECK (base_type <> ''),
  max_passengers INTEGER NOT NULL CHECK (max_passengers >= 0),
  empty_weight_lb INTEGER NOT NULL CHECK (empty_weight_lb > 0),
  mzfw_lb INTEGER NOT NULL CHECK (mzfw_lb > empty_weight_lb),
  mtow_lb INTEGER NOT NULL CHECK (mtow_lb > 0),
  max_fuel_lb INTEGER NOT NULL CHECK (max_fuel_lb > 0),
  max_cargo_lb INTEGER NOT NULL CHECK (max_cargo_lb > 0),
  min_runway_ft INTEGER NOT NULL CHECK (min_runway_ft > 0),
  mlw_lb INTEGER NOT NULL CHECK (mlw_lb > 0),
  passenger_weight_lb INTEGER NOT NULL CHECK (passenger_weight_lb > 0),
  bag_weight_lb INTEGER NOT NULL CHECK (bag_weight_lb >= 0)
) STRICT;

-- 1. A layout for each layout name in use, by the new names, in the order its first ship was leased.
CREATE TEMP TABLE ship_layout_name AS
  SELECT airplane_id, aircraft_type_id,
         CASE airframe_name WHEN '737-800 Two-class' THEN '737-800 Premium'
                            WHEN '737-800 All-economy' THEN '737-800 Economy' ELSE airframe_name END AS name
  FROM airplane;
INSERT INTO layout (aircraft_type_id, name)
  SELECT MIN(aircraft_type_id), name FROM ship_layout_name GROUP BY name ORDER BY MIN(airplane_id);
CREATE TEMP TABLE ship_layout AS
  SELECT s.airplane_id, l.layout_id FROM ship_layout_name s JOIN layout l USING (name);

-- 2. Cabins and holds from each layout's newest ship (the start-up sync writes the files' over them right after).
CREATE TEMP TABLE newest_ship AS
  SELECT layout_id, MAX(airplane_id) AS airplane_id FROM ship_layout GROUP BY layout_id;
INSERT INTO layout_cabin (layout_id, cabin_class, seats)
  SELECT n.layout_id, c.cabin_class, c.seats FROM newest_ship n JOIN airplane_cabin c USING (airplane_id);
INSERT INTO layout_hold (layout_id, hold, share_lb, ratio)
  SELECT n.layout_id, h.hold, h.max_lb, h.ratio FROM newest_ship n JOIN airplane_hold h USING (airplane_id);

-- 3. A profile per layout from its newest leased ship with a SimBrief row and limits. Returned ships' rows go.
INSERT INTO simbrief_profile (layout_id, simbrief_airframe_id, read_at, base_type, max_passengers, empty_weight_lb,
                              mzfw_lb, mtow_lb, max_fuel_lb, max_cargo_lb, min_runway_ft, mlw_lb, passenger_weight_lb,
                              bag_weight_lb)
  SELECT s.layout_id, a.simbrief_airframe_id, b.read_at, b.base_type, b.max_passengers, b.empty_weight_lb, b.mzfw_lb,
         b.mtow_lb, b.max_fuel_lb, b.max_cargo_lb, m.min_runway_ft, m.mlw_lb, m.passenger_weight_lb, m.bag_weight_lb
  FROM airplane a JOIN ship_layout s USING (airplane_id) JOIN airplane_simbrief b USING (airplane_id)
  JOIN airplane_limits m USING (airplane_id)
  WHERE a.airplane_id = (SELECT MAX(a2.airplane_id) FROM airplane a2 JOIN ship_layout s2 USING (airplane_id)
                         JOIN airplane_simbrief USING (airplane_id) JOIN airplane_limits USING (airplane_id)
                         WHERE s2.layout_id = s.layout_id AND a2.returned_on IS NULL);

-- 4. airplane keeps its own state and lease rate; the per-airplane descriptions go.
CREATE TABLE airplane_new (
  airplane_id INTEGER PRIMARY KEY,
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE RESTRICT,
  leased_on TEXT NOT NULL CHECK (leased_on GLOB )sql" BT_DATE R"sql(),
  hourly_lease_cents INTEGER NOT NULL CHECK (hourly_lease_cents > 0 AND hourly_lease_cents % 500 = 0),
  location_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  fuel_on_board_lb INTEGER NOT NULL CHECK (fuel_on_board_lb >= 0),
  awaiting_delivery INTEGER NOT NULL CHECK (awaiting_delivery IN (0, 1)),
  returned_on TEXT CHECK (returned_on IS NULL OR returned_on GLOB )sql" BT_DATE R"sql(),
  return_reason TEXT REFERENCES return_reason ON DELETE RESTRICT,
  free_flight_number TEXT
    CHECK (free_flight_number IS NULL OR
           (length(free_flight_number) BETWEEN 1 AND 4 AND free_flight_number NOT GLOB '*[^0-9]*')),
  CHECK ((returned_on IS NULL) = (return_reason IS NULL))
) STRICT;
INSERT INTO airplane_new (airplane_id, layout_id, leased_on, hourly_lease_cents, location_airport_id, fuel_on_board_lb,
                          awaiting_delivery, returned_on, return_reason, free_flight_number)
  SELECT a.airplane_id, s.layout_id, a.leased_on, a.hourly_lease_cents, a.location_airport_id, a.fuel_on_board_lb,
         a.awaiting_delivery, a.returned_on, a.return_reason, a.free_flight_number
  FROM airplane a JOIN ship_layout s USING (airplane_id);
DROP TABLE airplane_cabin;
DROP TABLE airplane_hold;
DROP TABLE airplane_limits;
DROP TABLE airplane_simbrief;
DROP TABLE airplane;
ALTER TABLE airplane_new RENAME TO airplane;
CREATE INDEX airplane_layout ON airplane (layout_id);
CREATE INDEX airplane_location ON airplane (location_airport_id);
CREATE INDEX airplane_return_reason ON airplane (return_reason);
CREATE UNIQUE INDEX airplane_free_flight_number ON airplane (free_flight_number) WHERE returned_on IS NULL;
DROP TABLE newest_ship;
DROP TABLE ship_layout;
DROP TABLE ship_layout_name;

-- 5. The 737-600 is gone from the files (D-304); its type row goes too unless a ship uses it.
DELETE FROM aircraft_type WHERE code = '737-600'
  AND NOT EXISTS (SELECT 1 FROM layout l WHERE l.aircraft_type_id = aircraft_type.aircraft_type_id);
)sql";

// Milestone 19a (D-307, D-309): journeys. New tables only; flight and planned_flight point at nothing new; the links
// live in their own tables so history rows never change. A leg's origin is the previous leg's destination (the
// journey's start for leg 1), not stored. A journey's state and next leg are derived from these rows.
constexpr const char* kMigration19 = R"sql(
CREATE TABLE journey (
  journey_id INTEGER PRIMARY KEY,
  name TEXT NOT NULL UNIQUE CHECK (length(trim(name)) > 0),
  layout_id INTEGER NOT NULL REFERENCES layout ON DELETE RESTRICT,
  start_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  airplane_id INTEGER UNIQUE REFERENCES airplane ON DELETE RESTRICT,
  first_flight_number INTEGER NOT NULL CHECK (first_flight_number BETWEEN 100 AND 9999),
  created_at TEXT NOT NULL CHECK (created_at GLOB )sql" BT_INSTANT R"sql()
) STRICT;
CREATE INDEX journey_layout ON journey (layout_id);
CREATE INDEX journey_start_airport ON journey (start_airport_id);

CREATE TABLE journey_skipped_digit (
  journey_id INTEGER NOT NULL REFERENCES journey ON DELETE CASCADE,
  digit INTEGER NOT NULL CHECK (digit BETWEEN 0 AND 9),
  PRIMARY KEY (journey_id, digit)
) STRICT;

CREATE TABLE journey_leg (
  journey_leg_id INTEGER PRIMARY KEY,
  journey_id INTEGER NOT NULL REFERENCES journey ON DELETE CASCADE,
  seq INTEGER NOT NULL CHECK (seq >= 1),
  destination_airport_id INTEGER NOT NULL REFERENCES airport ON DELETE RESTRICT,
  connecting INTEGER NOT NULL CHECK (connecting IN (0, 1) AND NOT (seq = 1 AND connecting = 1)),
  flight_number TEXT NOT NULL UNIQUE
    CHECK (length(flight_number) BETWEEN 3 AND 4 AND flight_number NOT GLOB '*[^0-9]*'
           AND substr(flight_number, 1, 1) <> '0'),
  UNIQUE (journey_id, seq)
) STRICT;
CREATE INDEX journey_leg_destination ON journey_leg (destination_airport_id);

CREATE TABLE journey_leg_flight (
  journey_leg_id INTEGER PRIMARY KEY REFERENCES journey_leg ON DELETE CASCADE,
  flight_id INTEGER NOT NULL UNIQUE REFERENCES flight ON DELETE RESTRICT
) STRICT;

CREATE TABLE planned_flight_journey_leg (
  planned_flight_id INTEGER PRIMARY KEY REFERENCES planned_flight ON DELETE CASCADE,
  journey_leg_id INTEGER NOT NULL UNIQUE REFERENCES journey_leg ON DELETE RESTRICT
) STRICT;
)sql";

// Milestone 21 (D-328 to D-331, D-338): rotations. A complete journey with ships assigned is a rotation; the dispatcher
// writes each ship's day (ship_day, scheduled_leg); a departed leg's rolled timeline is written once (background_leg)
// and never deleted: it points at its scheduled leg with RESTRICT. A settled leg's money is ledger lines, as a
// flight's. Undeparted scheduled legs are deleted when a day is cut short (curfew, pause, remove).
constexpr const char* kMigration20 = R"sql(
ALTER TABLE journey ADD COLUMN belly_cargo INTEGER NOT NULL DEFAULT 1 CHECK (belly_cargo IN (0, 1));

CREATE TABLE rotation_ship (
  airplane_id INTEGER PRIMARY KEY REFERENCES airplane ON DELETE RESTRICT,
  journey_id INTEGER NOT NULL REFERENCES journey ON DELETE RESTRICT,
  paused INTEGER NOT NULL CHECK (paused IN (0, 1)),
  removing INTEGER NOT NULL CHECK (removing IN (0, 1)),
  active_since TEXT NOT NULL CHECK (active_since GLOB )sql" BT_INSTANT R"sql(),
  CHECK (NOT (paused = 1 AND removing = 1))
) STRICT;
CREATE INDEX rotation_ship_journey ON rotation_ship (journey_id);

CREATE TABLE ship_day (
  ship_day_id INTEGER PRIMARY KEY,
  airplane_id INTEGER NOT NULL REFERENCES airplane ON DELETE RESTRICT,
  journey_id INTEGER NOT NULL REFERENCES journey ON DELETE RESTRICT,
  dispatched_at TEXT NOT NULL CHECK (dispatched_at GLOB )sql" BT_INSTANT R"sql(),
  UNIQUE (airplane_id, dispatched_at)
) STRICT;
CREATE INDEX ship_day_journey ON ship_day (journey_id);

CREATE TABLE scheduled_leg (
  scheduled_leg_id INTEGER PRIMARY KEY,
  ship_day_id INTEGER NOT NULL REFERENCES ship_day ON DELETE CASCADE,
  journey_leg_id INTEGER NOT NULL REFERENCES journey_leg ON DELETE RESTRICT,
  day_seq INTEGER NOT NULL CHECK (day_seq >= 1),
  scheduled_out_at TEXT NOT NULL CHECK (scheduled_out_at GLOB )sql" BT_INSTANT R"sql(),
  scheduled_in_at TEXT NOT NULL CHECK (scheduled_in_at GLOB )sql" BT_INSTANT R"sql(),
  cargo_lb INTEGER NOT NULL CHECK (cargo_lb >= 0),
  CHECK (scheduled_in_at > scheduled_out_at),
  UNIQUE (ship_day_id, day_seq)
) STRICT;
CREATE INDEX scheduled_leg_journey_leg ON scheduled_leg (journey_leg_id);

CREATE TABLE scheduled_leg_cabin (
  scheduled_leg_id INTEGER NOT NULL REFERENCES scheduled_leg ON DELETE CASCADE,
  cabin_class TEXT NOT NULL CHECK (cabin_class IN ('economy', 'business', 'first')),
  passengers INTEGER NOT NULL CHECK (passengers >= 0),
  PRIMARY KEY (scheduled_leg_id, cabin_class)
) STRICT;

CREATE TABLE background_leg (
  scheduled_leg_id INTEGER PRIMARY KEY REFERENCES scheduled_leg ON DELETE RESTRICT,
  block_out_at TEXT NOT NULL CHECK (block_out_at GLOB )sql" BT_INSTANT R"sql(),
  takeoff_at TEXT NOT NULL CHECK (takeoff_at GLOB )sql" BT_INSTANT R"sql(),
  landing_at TEXT NOT NULL CHECK (landing_at GLOB )sql" BT_INSTANT R"sql(),
  block_in_at TEXT NOT NULL CHECK (block_in_at GLOB )sql" BT_INSTANT R"sql(),
  fuel_on_record_lb INTEGER NOT NULL CHECK (fuel_on_record_lb >= 0),
  fuel_out_lb INTEGER NOT NULL CHECK (fuel_out_lb >= 0),
  fuel_in_lb INTEGER NOT NULL CHECK (fuel_in_lb >= 0),
  CHECK (takeoff_at > block_out_at AND landing_at > takeoff_at AND block_in_at > landing_at)
) STRICT;
CREATE INDEX background_leg_block_in ON background_leg (block_in_at);

CREATE TABLE background_leg_phase (
  scheduled_leg_id INTEGER NOT NULL REFERENCES background_leg ON DELETE CASCADE,
  seq INTEGER NOT NULL CHECK (seq >= 0),
  phase TEXT NOT NULL CHECK (phase IN ('pushback', 'taxi_out', 'takeoff', 'climb', 'cruise', 'descent', 'approach',
                                       'go_around', 'landing', 'taxi_in', 'arrived')),
  started_at TEXT NOT NULL CHECK (started_at GLOB )sql" BT_INSTANT R"sql(),
  PRIMARY KEY (scheduled_leg_id, seq)
) STRICT;

CREATE TABLE background_leg_settlement (
  scheduled_leg_id INTEGER PRIMARY KEY REFERENCES background_leg ON DELETE RESTRICT,
  settled_at TEXT NOT NULL CHECK (settled_at GLOB )sql" BT_INSTANT R"sql()
) STRICT;

CREATE TABLE background_leg_money_line (
  ledger_line_id INTEGER PRIMARY KEY REFERENCES ledger_line ON DELETE RESTRICT,
  scheduled_leg_id INTEGER NOT NULL REFERENCES background_leg_settlement ON DELETE RESTRICT
) STRICT;
CREATE INDEX background_leg_money_line_leg ON background_leg_money_line (scheduled_leg_id);

INSERT INTO ledger_category (code, label) VALUES ('admin_fees', 'Admin fees');
)sql";

#undef BT_INSTANT
#undef BT_DATE

constexpr std::array kMigrations{Migration{2, kMigration2}, Migration{3, kMigration3}, Migration{4, kMigration4},
                                 Migration{5, kMigration5}, Migration{6, kMigration6}, Migration{7, kMigration7},
                                 Migration{8, kMigration8}, Migration{9, kMigration9},
                                 Migration{10, kMigration10, true}, Migration{11, kMigration11, true},
                                 Migration{12, kMigration12}, Migration{13, kMigration13},
                                 Migration{14, kMigration14}, Migration{15, kMigration15},
                                 Migration{16, kMigration16, true, &resetFlightMoney},
                                 Migration{17, kMigration17}, Migration{18, kMigration18, true},
                                 Migration{19, kMigration19}, Migration{20, kMigration20}};

// The first row PRAGMA foreign_key_check finds pointing at nothing, as "flight row 3 → airplane"; "" if none.
std::string firstDanglingRow(db::Database& db) {
    db::Statement q(db, "PRAGMA foreign_key_check");
    if (!q.next()) return q.error();
    return std::format("{} row {} → {}", q.text(0), q.isNull(1) ? std::string("?") : q.text(1), q.text(2));
}

// Turns foreign keys back on when it goes out of scope, after the transaction's own end: SQLite ignores the pragma
// inside a transaction.
struct ForeignKeysBackOn {
    db::Database& db;
    explicit ForeignKeysBackOn(db::Database& d) : db(d) {}
    ForeignKeysBackOn(const ForeignKeysBackOn&) = delete;
    ForeignKeysBackOn& operator=(const ForeignKeysBackOn&) = delete;
    ~ForeignKeysBackOn() { db.exec("PRAGMA foreign_keys = ON"); }
};

constexpr int kFirstRealSchemaVersion = 2;  // what a clobbered milestone 4 airline really is (D-098)

constexpr int kTestSchemaVersion = 1;  // the Qt test's database (D-061)

bool hasTable(db::Database& db, const char* name) {
    db::Statement q(db, "SELECT 1 FROM sqlite_schema WHERE type = 'table' AND name = ?");
    q.bind(1, std::string_view(name));
    return q.next();
}

}  // namespace

bool migrateAirlineDatabase(db::Database& db, std::string* error) {
    return migrateAirlineDatabaseTo(db, kAirlineSchemaVersion, error);
}

bool migrateAirlineDatabaseTo(db::Database& db, int target, std::string* error) {
    // WAL can't be switched inside a transaction, and an in-memory database just answers "memory".
    if (!db.exec("PRAGMA foreign_keys = ON; PRAGMA journal_mode = WAL; PRAGMA synchronous = FULL;", error)) return false;

    const int current = db.userVersion();
    if (current > kAirlineSchemaVersion) {
        if (error) *error = std::format("The database is from a newer BlockTime (schema {}).", current);
        return false;
    }
    if (current == kTestSchemaVersion) {
        if (error) *error = "The database holds the Qt test's schema (1), not the airline's.";
        return false;
    }
    for (const Migration& m : kMigrations) {
        if (m.version <= current || m.version > target) continue;
        if (!detail::applyMigration(db, m, error)) return false;
    }
    if (error) error->clear();
    return true;
}

bool detail::applyMigration(db::Database& db, const Migration& m, std::string* error) {
    std::string message;
    const auto fail = [&] {
        if (error) *error = std::format("Migration {} failed: {}", m.version, message);
        return false;
    };
    ForeignKeysBackOn backOn{db};  // declared before the transaction, so it runs after its rollback
    if (m.rebuild && !db.exec("PRAGMA foreign_keys = OFF", &message)) return fail();
    db::Transaction tx(db);
    if (!tx.active()) {
        message = tx.error();
        return fail();
    }
    if (!db.exec(m.sql, &message)) return fail();
    if (m.step && !m.step(db, &message)) return fail();
    if (m.rebuild) {
        const std::string dangling = firstDanglingRow(db);
        if (!dangling.empty()) {
            message = "foreign key check failed: " + dangling;
            return fail();
        }
    }
    if (!db.exec(std::format("PRAGMA user_version = {}", m.version), &message) || !tx.commit(&message)) return fail();
    return true;
}

AirlineDbOpen openAirlineDatabase(const std::filesystem::path& file) {
    AirlineDbOpen result;
    result.db = db::Database::open(file, &result.error);
    if (!result.db) return result;

    if (result.db->userVersion() == kTestSchemaVersion && hasTable(*result.db, "airplane")) {
        // BlockTime 0.4 and older ran "PRAGMA user_version = 1" on any blocktime.db it opened. This is a real
        // airline, not the Qt test's file: put the version back (the stray airframes table does no harm). Only 0.4 did
        // this, before any schema after 2 existed, so it's 2; the migrations after it still run below.
        if (!result.db->exec(std::format("PRAGMA user_version = {}", kFirstRealSchemaVersion), &result.error)) {
            result.db.reset();
            return result;
        }
        result.versionRestored = true;
    }
    if (result.db->userVersion() == kTestSchemaVersion) {
        result.db.reset();  // close it before renaming
        std::error_code ec;
        std::filesystem::rename(file, file.parent_path() / "blocktime.test-schema.db", ec);
        if (ec) {
            result.error = "Couldn't set the Qt test's database aside: " + ec.message();
            return result;
        }
        result.testSchemaSetAside = true;
        result.db = db::Database::open(file, &result.error);
        if (!result.db) return result;
    }
    if (const int version = result.db->userVersion(); version > 0 && version < kAirlineSchemaVersion) {
        // A migration can't be undone, so the airline is copied aside first. A copy left by an earlier try that
        // failed is kept: it's the one from before that migration.
        const auto backup = file.parent_path() / std::format("blocktime.before-schema-{}.db", kAirlineSchemaVersion);
        std::error_code ec;
        if (!std::filesystem::exists(backup, ec)) {
            db::Statement vacuum(*result.db, "VACUUM INTO ?");
            const std::u8string name = backup.u8string();  // sqlite3 takes UTF-8
            vacuum.bind(1, std::string_view(reinterpret_cast<const char*>(name.data()), name.size()));
            if (!vacuum.run()) {
                result.error = "Couldn't back up blocktime.db before updating it, so it wasn't updated: " + vacuum.error();
                result.db.reset();
                return result;
            }
        }
        result.backup = backup;
    }
    if (!migrateAirlineDatabase(*result.db, &result.error)) result.db.reset();
    return result;
}

std::filesystem::path defaultAirlineDatabaseFile() { return defaultSettingsFile().parent_path() / "blocktime.db"; }

}  // namespace blocktime
