# The airline database

The schema of `%LOCALAPPDATA%\BlockTime\blocktime.db`, the one SQLite file that holds the airline (design.md §2).
It follows the database rules in `CLAUDE.md` (D-078), applied for what they protect (D-090). Keep this file true: a
schema change updates it in the same commit.

**Status:** built through milestone 19a (schema version 19, `src/airline_db.cpp`).

## Conventions

| What | How |
|---|---|
| Tables | `STRICT`. Every column `NOT NULL` unless empty has a clear meaning, stated with the column. |
| Keys | `INTEGER PRIMARY KEY` surrogate ids named `<table>_id`. Natural identifiers get `UNIQUE`. |
| Relations | Foreign keys with an explicit `ON DELETE`. `PRAGMA foreign_keys = ON` on every connection. Every foreign key column has an index (a primary key or `UNIQUE` that starts with the column counts). |
| Times (D-081) | UTC instants as `TEXT` `YYYY-MM-DDTHH:MM:SSZ`, whole seconds, the same shape as the event log without the milliseconds. A `CHECK` enforces the shape. Calendar dates (a lease start) as `TEXT` `YYYY-MM-DD`. Both sort correctly as text. |
| Money | `INTEGER` cents, always a multiple of 500 (every line rounded to $5 when posted, D-080). |
| Weights | `INTEGER` pounds. |
| Booleans | `INTEGER` with `CHECK (x IN (0, 1))`. |
| Coordinates | `REAL` degrees, with range checks. |
| History | Ledger lines and flights are written once and never updated or deleted. A correction is a new, reversing line. |
| Changes | Anything that touches several tables (leasing an airplane, settling a flight) runs in one transaction. |
| Migrations | Numbered, each in a transaction, tracked with `PRAGMA user_version`. Tests build an empty database through every migration. Before running any pending migration on an existing airline, `openAirlineDatabase` copies it to `blocktime.before-schema-N.db` with `VACUUM INTO`, and doesn't migrate if it can't (D-226). A migration that rebuilds a table (SQLite's 12-step recipe) runs with foreign keys off and must leave `PRAGMA foreign_key_check` empty before it commits (review 1.5, D-238). |

Connection settings: `foreign_keys = ON`, `journal_mode = WAL` (the UI can read while the airline writes),
`synchronous = FULL` (money is never lost to a power cut; the cost is a few milliseconds per transaction).

**What the schema guards, and what tests guard (D-090).** The schema enforces what protects against real bugs:
relations between real entities, unique layout names, SimBrief Internal IDs and ICAO codes, and money in $5 steps.
Values written by a single, validated code path (a layout's cabins and holds, written from the aircraft files at
start) are checked by that code and its tests, not by extra tables or triggers.

**Layouts and ships (D-091, D-243, D-304).** The aircraft files in `data/aircraft/` hold **layouts** (airframes): a
type in one configuration (737-800 Premium). Each layout is a `layout` row, written from the files at every start like
the types, with its seats and hold shares. A layout has at most one **SimBrief profile** (`simbrief_profile`): the
values read from a screenshot of its shared SimBrief airframe, which every airplane of the layout flies. An
**airplane** (a ship, named "Ship N (layout)" by its `airplane_id`) points at its layout and keeps only its own state
and lease terms: where it is, its fuel, the hourly lease rate copied from its type when it was leased (D-082), and its
flight number. Until migration 18 each airplane carried its own copy of the seats, holds, limits and SimBrief values.

## Entity diagram

```mermaid
erDiagram
    aircraft_type ||--o{ layout : "in a configuration (m18c)"
    layout ||--o{ airplane : "is a"
    layout ||--o{ layout_cabin : "seats by class"
    layout ||--o{ layout_hold : "hold shares"
    layout ||--o| simbrief_profile : "its SimBrief profile"
    airport ||--o{ airplane : "parked at"
    ledger_category ||--o{ ledger_line : classifies
    airplane ||--o| planned_flight : "planned (m5)"
    airport ||--o{ planned_flight : "from / to (m5)"
    planned_flight ||--o{ planned_flight_cabin : "passengers by class"
    planned_flight ||--o| simbrief_plan : "imported plan"
    airplane ||--o{ flight : "flew (m6)"
    airport ||--o{ flight : "from / planned to / arrived at (m6)"
    flight ||--o{ flight_cabin : "passengers by class"
    flight ||--o| flight_plan : "the plan it flew"
    flight ||--o{ flight_money_line : "its money"
    ledger_line ||--o| flight_money_line : "money for"
    flight ||--o{ flight_phase : "phase starts (m8)"
    flight ||--o| flight_track : "its track (fix step 4)"
    flight_track ||--o{ flight_track_point : "thinned points"
    flight ||--o{ flight_service : "GSX services (m8)"
    flight ||--o| flight_debrief : "measured (m10)"
    flight_debrief ||--o{ flight_check_value : "what each check measured"
    flight_debrief ||--o{ flight_check_skip : "why a check wasn't measured"
    check_part ||--o{ flight_check_value : names
    check_part ||--o{ flight_check_skip : names
    check_skip_reason ||--o{ flight_check_skip : explains
    flight_debrief ||--o| flight_landing : "the touchdown"
    flight_debrief ||--o| flight_review : "Claude's review"
    flight_review ||--o{ flight_review_item : "what to work on"
    flight_kind ||--o{ planned_flight : "kind (m10)"
    flight_kind ||--o{ flight : "kind (m10)"
    return_reason ||--o{ airplane : "why returned (m10)"
    airplane ||--o| instant_delivery : "bought delivery (m15b)"
    airport ||--o{ instant_delivery : "from / to (m15b)"
    accepted_breakdown ||--o{ accepted_line : "its lines (m16)"
    accepted_line ||--o{ accepted_line_quantity : "its working"
    ledger_category ||--o{ accepted_line : classifies
    planned_flight ||--o| planned_flight_acceptance : "accepted (m16)"
    accepted_breakdown ||--o| planned_flight_acceptance : "for"
    flight ||--o| flight_acceptance : "as accepted (m16)"
    accepted_breakdown ||--o| flight_acceptance : "for"
    layout ||--o{ journey : "flown by (m19a)"
    airport ||--o{ journey : "starts and ends at"
    airplane ||--o| journey : "the ship on it"
    journey ||--o{ journey_skipped_digit : "last digits skipped"
    journey ||--|{ journey_leg : "its legs in order"
    airport ||--o{ journey_leg : "to"
    journey_leg ||--o| journey_leg_flight : "flown as"
    flight ||--o| journey_leg_flight : "was leg"
    planned_flight ||--o| planned_flight_journey_leg : "plans leg"
    journey_leg ||--o| planned_flight_journey_leg : "planned as"
    journey ||--o{ rotation_ship : "its rotation's ships (m21)"
    airplane ||--o| rotation_ship : "on a rotation"
    airplane ||--o{ ship_day : "a day dispatched"
    journey ||--o{ ship_day : "of the rotation"
    ship_day ||--o{ scheduled_leg : "its frozen legs"
    journey_leg ||--o{ scheduled_leg : "flies"
    scheduled_leg ||--o{ scheduled_leg_cabin : "load sheet by class"
    scheduled_leg ||--o| background_leg : "departed as"
    background_leg ||--o{ background_leg_phase : "phase starts"
    background_leg ||--o| background_leg_settlement : "settled"
    background_leg_settlement ||--o{ background_leg_money_line : "its money"
    ledger_line ||--o| background_leg_money_line : "money for"
```

## Tables

### The airline itself: no table

The airline's name, ICAO code and callsign live only in `airline.yaml` and are read from it on every start. They
have no history behind them, so a database copy would only repeat the config (D-093). They get a table when the
settings screen moves them into the app (D-092). There's no starting cash since migration 16: an airline starts at $0
(D-288).

### `fleet` (removed in migration 11)

Named groups of airplanes until milestone 15b, when rotations took over that job (D-244).

### `aircraft_type`

What a plane is (737-800, 737-800 BBJ2, 777F). Reference data: every type in the catalog is written here at each
start, and edits to a type in the catalog update its row (D-093). The lease rate is copied onto each airplane, so
a catalog edit never changes an airplane already leased (D-082). A type no layout uses may be deleted (migration 18
deleted the 737-600's).

| Column | Type | Rules |
|---|---|---|
| `aircraft_type_id` | INTEGER PK | |
| `code` | TEXT | `UNIQUE` (`737-800`, `737-800 BBJ2`) |
| `family` | TEXT | `CHECK (family IN ('737', '777'))`; fixed by D-039. Rotations (D-075) and costs depend on it. |
| `role` | TEXT | `CHECK (role IN ('airliner', 'executive', 'freighter'))`. Decides the kind of flight (design.md §13.1): an airliner flies passengers and can carry belly cargo (D-089); an executive jet (the BBJ2) flies VIP or charter, never with belly cargo; a freighter flies cargo. |
| `turnaround_min` | INTEGER | > 0 (35 for 737s, 60 for 777s) |
| `cruise_speed_kt` | INTEGER | > 0, for previews |
| `sim_folder` | TEXT | added in schema 4 (D-112): the folder of the variant's `aircraft.cfg` in the sim (`PMDG 737-800BBJ2`), for the matching check (D-088). Written from the catalog at every start, so the column's default `''` never outlives a start |

### `airplane`

One leased plane (a ship), its lease terms, and where it is now. Rebuilt in migration 18: everything that describes
it is its layout's (D-304), and it has no registration or tail number (D-305).

| Column | Type | Rules |
|---|---|---|
| `airplane_id` | INTEGER PK | the ship number: "Ship 4" (`ship_name.h`). Kept through every rebuild |
| `layout_id` | INTEGER | FK → `layout`, `ON DELETE RESTRICT`; its type is the layout's |
| `leased_on` | TEXT | calendar date the lease started |
| `hourly_lease_cents` | INTEGER | > 0, multiple of 500; the type's lease per block hour at lease time, kept for the life of the lease (D-082, D-284). `monthly_lease_cents` until migration 16 |
| `location_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; **current state**, moves after each flight |
| `fuel_on_board_lb` | INTEGER | ≥ 0; **current state** (design.md §11, fuel stays in the tanks) |
| `awaiting_delivery` | INTEGER | boolean; **current state**: 1 until the factory delivery flight is settled (milestone 6) |
| `free_flight_number` | TEXT NULL | added in schema 3 (D-106): the default flight number of its free flights, 1–4 digits, unique among airplanes in the fleet (a partial unique index). NULL means none is set, and New Flight's field starts empty. Set at Add Aircraft |
| `returned_on` | TEXT NULL | calendar date the lease ended; NULL while the airplane is still leased |
| `return_reason` | TEXT NULL | FK → `return_reason`, `ON DELETE RESTRICT` (schema 10; a `CHECK` before); set together with `returned_on` (`CHECK ((returned_on IS NULL) = (return_reason IS NULL))`). `'returned'` (Dave returns it from the aircraft screen) since migration 11; `'unpaid'` only on airplanes returned before migration 16, when a lease month could go unpaid |

Indexes: `layout_id`, `location_airport_id` (New Flight lists what's parked at an airport), `return_reason`, and the
partial unique index on `free_flight_number` (`WHERE returned_on IS NULL`).

Until migration 18 the table also had `registration` and `simbrief_airframe_id` (each unique in the fleet),
`tail_number`, `aircraft_type_id` and `airframe_name` (the layout's name as text).

An airplane is **in the fleet** while `returned_on` is NULL. A returned airplane stays in the database: its flights
point at it, and it keeps its number. A new lease is a new row with the next number.

The current-state columns, and `returned_on` and `return_reason` once, are the only columns in the database that are
ever updated. Everything that changes them (a settled flight) also writes the facts behind the change.

### `airplane_cabin` and `airplane_hold` (dropped in migration 18)

Each airplane's seats per cabin class and its holds (`max_lb`, `ratio`), copied from its layout when it was leased.
Migration 18 moved them to the layout (`layout_cabin`, `layout_hold`).

### `ledger_category`

What a money line is for. A lookup table rather than a `CHECK`, because the list grows with each milestone (flight
income and each cost item in milestone 6), and SQLite can't change a `CHECK` without rebuilding the table.

| Column | Type | Rules |
|---|---|---|
| `code` | TEXT PK | stable natural key: `lease` (milestone 4; a flight's Lease line since migration 16), the flight lines (milestone 6), `self_delivery_bonus` (migration 16). `opening_cash`, `delivery_fee` and `lease_refund` were deleted by migration 16 |
| `label` | TEXT | shown on the money screen |

### `ledger_line`

Every money movement. Cash is the sum of all lines; it isn't stored anywhere else, so it can't disagree with them.

| Column | Type | Rules |
|---|---|---|
| `ledger_line_id` | INTEGER PK | |
| `category` | TEXT | FK → `ledger_category`, `ON DELETE RESTRICT`; indexed |
| `posted_at` | TEXT | UTC instant: when the money moved in airline time (a flight's block in) |
| `amount_cents` | INTEGER | multiple of 500, not 0; income positive, costs negative |

Indexes: `posted_at` (the money screen lists lines newest first). Until migration 16, a partial unique index
`ON ledger_line (category) WHERE category = 'opening_cash'` let starting cash be posted only once.

### `lease_charge` (dropped in migration 16)

One lease month charged for one airplane, until the lease became a line on each flight (D-284). It's its own fact, and it has a money line.

| Column | Type | Rules |
|---|---|---|
| `ledger_line_id` | INTEGER PK | FK → `ledger_line`, `ON DELETE RESTRICT` |
| `airplane_id` | INTEGER | FK → `airplane`, `ON DELETE RESTRICT` |
| `period_start` | TEXT | calendar date |

**`UNIQUE (airplane_id, period_start)`**: a month can never be charged twice, even if the app crashes mid-catch-up.
The money screen builds each line's text from it ("Lease N738BT, 22 Nov – 21 Dec"), so no description column
duplicates the data. Flight money lines in milestone 6 follow the same shape: each cost item points at its line.

### `airport` and `airport_import`

Imported from OurAirports, joined with an airport time zone dataset on the ICAO code (D-079, D-084).

`airport`:

| Column | Type | Rules |
|---|---|---|
| `airport_id` | INTEGER PK | |
| `icao_code` | TEXT | `UNIQUE`, 4 capitals/digits |
| `name` | TEXT | |
| `latitude` | REAL | −90..90 |
| `longitude` | REAL | −180..180 |
| `elevation_ft` | INTEGER | |
| `country_code` | TEXT | ISO 3166-1 alpha-2 |
| `city` | TEXT | OurAirports' `municipality` (`San Diego`); `''` when it has none, and the airport's name stands in for it. The dashboard's "San Diego to Las Vegas" (migration 9, D-181) |
| `time_zone` | TEXT | IANA name (`America/Los_Angeles`); airports without one aren't imported |
| `longest_runway_ft` | INTEGER | > 0; the longest open, paved runway. New Flight's runway check (design.md §4) compares the airplane's minimum runway with it. Runway layouts for phases and gates come from the sim (D-074, D-079) |

`airport_import`, a log of imports so the app can say when the data was last refreshed: `airport_import_id` PK,
`imported_at` UTC instant, `airport_count`. A refresh updates airports by ICAO code and adds new ones. Airplanes point
at airports, so none is ever deleted; one that drops out of the source keeps its last values.

**Import filter (D-094):** OurAirports types `large_airport` and `medium_airport`, not closed, with a 4-character
ICAO code, at least one open paved runway of 4,000 ft or more, and a time zone in the dataset. The first real import
(2026-11-23) kept 4,265 of 86,383 airports, in a 512 KB database. Details in `docs/notes/airport-data.md`.

## Milestone 4's processes

**Types from the catalog (D-093).** At each start, every type in the catalog is inserted or updated in
`aircraft_type`, before any leasing.

**Leasing (milestone 15b, D-242; layouts since milestone 18c, D-304).** Airplanes are leased in the app (Add Aircraft,
`leaseAirplane` in `leasing.h`), in one transaction: the airplane on its layout, its type's `hourly_lease_cents`, an
instant delivery's row, and for a layout's first lease its `simbrief_profile` from the screenshot. Nothing is posted
(D-284). Every check runs again inside the transaction (a screenshot only when the layout has no profile, its seats
against the layout, its Internal ID not another layout's profile, the flight number free in the fleet, slots, the
delivery airport and its runway, cash not below zero); if one fails nothing is written. Until milestone 15b, airplanes
were leased from `airline.yaml` at start.

**Monthly lease charges (until migration 16).** The app charged every lease month whose start had passed, in date
order, and returned an airplane (reason `unpaid`) when cash couldn't cover one. Since milestone 18 the lease is a line
on each flight and nothing is charged by the calendar (D-284).

**The old test database.** A `blocktime.db` with `user_version` 1 is the Qt test's (D-061). It's renamed to
`blocktime.test-schema.db` (kept, not deleted) and a new file is built through the migrations. The real schema's
first migration is number 2, so the two can never be confused. BlockTime 0.4 and older set `user_version` to 1 on
any `blocktime.db` they opened, so a version-1 file that has an `airplane` table is a real airline: its version is put
back and a notice says so (D-098).

**Concurrency.** The app and `blocktime-import` may both have the file open. Every connection waits up to 5 s for a
lock (`busy_timeout`), and a transaction that can't begin writes nothing (D-098).

## Milestone 5's tables (schema version 3)

Migration 3 adds four tables and one column, `airplane.free_flight_number` (D-106, in the `airplane` table above).

### `airplane_limits` (dropped in migration 18)

The values New Flight needs before a SimBrief plan exists (D-100): min runway, MLW, passenger and bag weights and max
payload, one row per airplane. Since migration 18 they come from the layout's `simbrief_profile` (`airplaneLimits`,
max payload being MZFW − empty weight).

### `planned_flight`

The flight set up in New Flight and not flown yet (D-103). **Current state, not history:** Cancel flight deletes it,
and milestone 6 turns a flown one into a `flight`. One at a time, which the app checks (New Flight is disabled while
one exists); `UNIQUE (airplane_id)` is the part the schema can say.

| Column | Type | Rules |
|---|---|---|
| `planned_flight_id` | INTEGER PK | |
| `airplane_id` | INTEGER | `UNIQUE`; FK → `airplane`, `ON DELETE RESTRICT` |
| `origin_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed. Where the airplane was parked when the flight was planned |
| `destination_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed. `CHECK (destination_airport_id <> origin_airport_id)` |
| `flight_number` | TEXT | 1–4 digits (D-102) |
| `kind` | TEXT | FK → `flight_kind`, `ON DELETE RESTRICT`; indexed (schema 10; a `CHECK` before). `passenger`, `vip`, `charter`, `cargo`, `delivery` (design.md §13.1) |
| `cargo_lb` | INTEGER | ≥ 0; belly cargo on a passenger flight, or a freighter's load. `CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))`. 0 on a passenger flight means belly cargo wasn't chosen |
| `fuel_price_cents_per_100lb` | INTEGER | > 0; locked when planned (design.md §11) |
| `planned_at` | TEXT | UTC instant Dave pressed Plan flight; an imported OFP must be generated after it (D-105) |
| `origin_runway` | TEXT NULL | from the origin's ATIS; NULL means none was found and SimBrief chose |
| `destination_runway` | TEXT NULL | from the destination's ATIS; NULL as above |

Bags (passengers × bag weight) and the weight per hold (the bags and cargo split by the airplane's hold ratios,
design.md §9) aren't stored: they follow from what is.

### `planned_flight_cabin`

Passengers rolled per cabin class (design.md §9). A delivery or freighter flight has no rows.

| Column | Type | Rules |
|---|---|---|
| `planned_flight_id` | INTEGER | FK → `planned_flight`, `ON DELETE CASCADE` |
| `cabin_class` | TEXT | `CHECK (cabin_class IN ('economy', 'business', 'first'))` |
| `passengers` | INTEGER | ≥ 0 |

Primary key `(planned_flight_id, cabin_class)`.

### `simbrief_plan`

The imported SimBrief plan (D-101). The OFP's JSON is kept verbatim (the allowed source-document copy, D-078), next
to the fields the app uses, taken from it at import. Importing again replaces the row.

| Column | Type | Rules |
|---|---|---|
| `planned_flight_id` | INTEGER PK | FK → `planned_flight`, `ON DELETE CASCADE` |
| `request_id` | TEXT | SimBrief's id for this OFP (`params.request_id`) |
| `generated_at` | TEXT | UTC instant (`params.time_generated`) |
| `imported_at` | TEXT | UTC instant |
| `route` | TEXT | `general.route`, for the copy button |
| `origin_runway`, `destination_runway` | TEXT | `origin.plan_rwy`, `destination.plan_rwy` |
| `cruise_altitude_ft` | INTEGER | > 0; `general.initial_altitude` |
| `est_block_s` | INTEGER | > 0; `times.est_block` (`HH:MM:SS` in the OFP) |
| `ramp_fuel_lb` | INTEGER | > 0; `fuel.plan_ramp` |
| `enroute_burn_lb` | INTEGER | > 0; `fuel.enroute_burn` |
| `est_landing_weight_lb` | INTEGER | > 0; `weights.est_ldw` |
| `origin_transition_altitude_ft` | INTEGER | > 0; `origin.trans_alt`, for milestone 7 |
| `destination_transition_level_ft` | INTEGER | > 0; `destination.trans_level` (feet), for milestone 7 |
| `ofp_json` | TEXT | the whole OFP as fetched |

## Milestone 5's processes

**Limits at lease time (D-100, superseded by D-242).** Until milestone 15b, leasing copied the airframe's `limits`
from the catalog with the airplane's overrides from `airline.yaml`. Now they come from the SimBrief reading.

**Free-flight numbers (D-106).** Set when the airplane is leased (Add Aircraft's flight number; until milestone 15b,
from `airline.yaml` at every start). A planned flight keeps its own
`flight_number`, so changing the default changes nothing already planned.

**Planning (design.md §13.1–13.2).** Plan flight writes `planned_flight` and its cabins in one transaction, after the
ATIS runways are fetched. Importing a plan writes or replaces `simbrief_plan`. Cancel flight deletes the planned
flight (its cabins and plan go with it).

## Milestone 6's tables (schema version 4)

Migration 4 adds four tables, the column `aircraft_type.sim_folder` (D-112, in the `aircraft_type` table above) and
17 `ledger_category` rows, one per money line a flight can have: `economy_fares`, `business_fares`, `first_fares`,
`vip_fares`, `charter`, `cargo`, `fuel`, `landing_fee`, `gate`, `handling`, `ga_services`, `atc`, `catering`,
`cargo_handling`, `pilots`, `flight_attendants`, `maintenance`. Each is labelled as the preview labels its line.

### `flight`

One settled flight (D-115). **History:** written once, when the flight is settled, and never updated or deleted.
The planned flight it came from is deleted in the same transaction.

| Column | Type | Rules |
|---|---|---|
| `flight_id` | INTEGER PK | |
| `log_flight_id` | TEXT | `UNIQUE`, not empty: the event log's `flight_id` (the block-out time with milliseconds). A flight can't be settled twice (D-113) |
| `airplane_id` | INTEGER | FK → `airplane`, `ON DELETE RESTRICT`; indexed |
| `flight_number` | TEXT | 1–4 digits, as planned |
| `kind` | TEXT | FK → `flight_kind`, `ON DELETE RESTRICT`; indexed (`flight_kind_code`), as `planned_flight.kind` |
| `origin_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed |
| `planned_destination_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed |
| `arrival_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed. Where it parked: the imported airport nearest the block-in position (D-113). Differs from the planned destination after a diversion |
| `cargo_lb` | INTEGER | ≥ 0; `CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))` |
| `fuel_price_cents_per_100lb` | INTEGER | > 0; the price locked when it was planned |
| `planned_at` | TEXT | UTC instant |
| `block_out_at`, `block_in_at` | TEXT | UTC instants, whole seconds; `CHECK (block_in_at > block_out_at)`. `block_in_at` is indexed (the Flights list sorts by it) |
| `fuel_on_record_lb` | INTEGER | ≥ 0; the airplane's fuel on board before the flight (design.md §11) |
| `fuel_out_lb` | INTEGER | ≥ 0; at block out |
| `fuel_in_lb` | INTEGER | ≥ 0; when the last engine stopped (`shutdown_fuel_lb`, D-110), the airplane's new fuel on board |
| `origin_runway`, `destination_runway` | TEXT NULL | the ATIS runways, as on `planned_flight`; NULL means none was found |
| `origin_parking`, `arrival_parking` | TEXT NULL | migration 6 (D-148): the parking spot the recorder named at block out and block in ("Gate D14", "Parking 70"); NULL when no spot was within 40 m, the airport's spots weren't loaded, or the flight is from before 0.10.0 |

Not stored, because they follow from the columns (D-114): the block time (`block_in_at − block_out_at`), the fuel
added (`max(0, fuel_out_lb − fuel_on_record_lb)`) and the fuel used (`fuel_out_lb − fuel_in_lb`).

### `flight_cabin`

Passengers per cabin class, copied from `planned_flight_cabin`. Primary key `(flight_id, cabin_class)`.
`flight_id` is FK → `flight`, `ON DELETE CASCADE` (only tests delete flights).

### `flight_plan`

The SimBrief plan the flight flew: a copy of its `simbrief_plan` row, with the same columns, keyed by `flight_id`
(PK, FK → `flight`, `ON DELETE RESTRICT`) in place of `planned_flight_id`. Absent when Dave flew without importing a
plan. A copy rather than one plan table pointed at by both, so each table stays simple (D-115).

### `flight_money_line`

Each money line of a flight. The money itself is a `ledger_line`, as with `lease_charge`.

| Column | Type | Rules |
|---|---|---|
| `ledger_line_id` | INTEGER PK | FK → `ledger_line`, `ON DELETE RESTRICT` |
| `flight_id` | INTEGER | FK → `flight`, `ON DELETE RESTRICT`; indexed |

The line's category says what it's for, and the money screen builds its text from the flight ("XLY8 KBFI–KSAN ·
Fuel").

## Milestone 6's processes

**Settling a flight (D-109, D-113).** The recorder logs `block_out` with the `planned_flight_id` it matched. The app
settles the planned flight when its own log file (D-237) has such a `block_out`, released after the
flight was planned and not already a `flight`, followed by its `block_in`. An interrupted attempt is skipped, so the
same planned flight can be flown again (D-108). The app looks on every block event and once at startup, so a crash
between block in and settling only delays it. Settling is one transaction:

1. The arrival airport is the imported airport nearest the block-in position, at any distance.
2. A `flight` row, from the planned flight and the log; `flight_cabin` and `flight_plan` copied with
   `INSERT … SELECT`.
3. The money: the planned flight's preview inputs, with the real block time for crew and maintenance and the fuel
   added (`max(0, fuel_out_lb − fuel_on_board_lb)`) for fuel. Each line is a `ledger_line` posted at `block_in_at`
   plus a `flight_money_line`.
4. The airplane moves to the arrival airport, its `fuel_on_board_lb` becomes `fuel_in_lb`, and `awaiting_delivery`
   becomes 0.
5. The planned flight is deleted, with its cabins and plan.

`flight.log_flight_id` is `UNIQUE`, so a flight can never be settled twice, even if a planned flight's row id is
reused.

**Hours (D-114).** Dave's hours are `SUM(block_in_at − block_out_at)` over `flight`; nothing stores a total.

## Milestone 8's tables (schema version 5)

Each settled flight's timings, for the leg templates (D-075, D-137): the app reads only the last few
log files, so they are kept here (the logs themselves are never deleted, D-224). Flights settled before 0.9.0 have none.

### `flight_phase`

Each phase the flight entered, in order: the log's `phase_changed` events between block out and block in. A phase can
repeat (approach, go-around, approach). Taxi out is `taxi_out` to `takeoff`; taxi in is `taxi_in` to `arrived` (block
in). Primary key `(flight_id, seq)`.

| Column | Type | Rules |
|---|---|---|
| `flight_id` | INTEGER | FK → `flight`, `ON DELETE CASCADE` (only tests delete flights) |
| `seq` | INTEGER | ≥ 0; the order in the log |
| `phase` | TEXT | `CHECK` in the recorder's phases: `pushback`, `taxi_out`, `takeoff`, `climb`, `cruise`, `descent`, `approach`, `go_around`, `landing`, `taxi_in`, `arrived` |
| `started_at` | TEXT | UTC instant |

### `flight_service`

Each GSX service the flight completed (D-138): catering, refuelling and boarding before block out, and deboarding
after block in. An abandoned service (bypassed while performing) isn't stored. GSX's pushback isn't a service here:
the phases time it.

| Column | Type | Rules |
|---|---|---|
| `flight_service_id` | INTEGER PK | |
| `flight_id` | INTEGER | FK → `flight`, `ON DELETE CASCADE`; indexed by the `UNIQUE` |
| `service` | TEXT | `CHECK (service IN ('catering', 'refuelling', 'boarding', 'deboarding'))` |
| `started_at`, `ended_at` | TEXT | UTC instants; `CHECK (ended_at >= started_at)`. Started when GSX showed it performing (or, when it went from requested straight to completed, at the request, D-278), ended when it showed completed (or went back to available) |

`UNIQUE (flight_id, service, started_at)`: a service can run twice in one turnaround (two refuels), but the same one
is never stored twice.

## Milestone 8's processes

**Settling (D-137).** The scan that finds the flown flight (milestone 6's processes) also reads the `phase_changed`,
`gsx_service`, `sim_stopped` and `sim_disconnected` lines. It feeds them, with the block events, to a `GsxTimeline`
(`src/gsx_timeline.h`), the same code Live uses. The flight's `flight_phase` rows and its pre-departure
`flight_service` rows are written in the settling transaction.

**Deboarding.** It happens after block in, when the flight is already settled. `recordDeboardings` scans the log
the same way and adds each completed deboarding to the settled flight whose block in came before it, with
`INSERT OR IGNORE` on the `UNIQUE`. The app runs it at startup and whenever GSX deboarding ends.

## Milestone 9 (migration 6)

Migration 6 adds two columns to `flight`, `origin_parking` and `arrival_parking` (in the `flight` table above). Settling
copies them from the block events' `parking`. **The load-in spot** of a planned flight is the airplane's latest
flight's `arrival_parking`, when that flight ended at the planned origin (`currentPlannedFlight`, D-148).

## Milestone 10's tables (schema version 7)

The debrief (`docs/debrief.md`, D-160): what each procedure check **measured** and the landing's facts, written once
when the flight settles, and Claude's review, written once when it arrives. The scores aren't stored: they're computed
from these rows whenever they're shown (`src/debrief_score.h`), so a changed rule re-scores every flight. Flights
settled before 0.11.0 have no `flight_debrief` row and show no debrief. All tables `STRICT`, every relation
`ON DELETE CASCADE` back to `flight` as on `flight_phase` (only tests delete flights), lookups `ON DELETE RESTRICT`.

### `check_part` and `check_skip_reason`

Lookups, seeded by the migration: the 17 measured parts (`beacon_late_s` … `strobes_on_after_landing_s`; migration 8
adds the two APU parts, `apu_on_after_transition_s` and `apu_on_at_shutdown`, D-172, D-173; migration 13 adds
`destination_baro_late_s`, D-254; all listed in
`src/debrief_measure.h` with what each measures) and the 5 reasons a part couldn't be measured (`no_pmdg_data`,
`no_vref`, `no_atis`, `no_marker`, `diverted`). `code TEXT PRIMARY KEY`: the codes are the stable natural keys the code
uses. A new check is a new migration row.

### `flight_debrief`

One row per measured flight: `flight_id` (PK, FK → `flight`) and `family` (`CHECK (family IN ('737', '777'))`, which
the landing's pitch limit depends on). The other debrief rows reference it.

### `flight_check_value` and `flight_check_skip`

One row per check part: what it measured, or why it couldn't be. Primary key `(flight_id, part)` in each; `part` is FK
→ `check_part` and indexed, `reason` FK → `check_skip_reason` and indexed.

| Table | Columns |
|---|---|
| `flight_check_value` | `flight_id` FK → `flight_debrief`, `part`, `value INTEGER` (seconds, knots, fpm, tenths of hPa, or 0/1) |
| `flight_check_skip` | `flight_id` FK → `flight_debrief`, `part`, `reason` |

Each part of a measured flight is in exactly one of the two. One validated code path writes them (`settleFlight`),
so a test guards that rather than a trigger (D-090).

### `flight_landing`

The touchdown, one row per measured flight that logged one: `flight_id` (PK, FK → `flight_debrief`).

| Column | Type | Rules |
|---|---|---|
| `vs_fpm`, `g_hundredths`, `bounces`, `ias_kt`, `wind_kt` | INTEGER | ≥ 0. The sink rate is positive; 1.47 G is 147 |
| `heading_true_deg`, `wind_dir_deg` | INTEGER | 0–359, true, as the sim gives them |
| `sim_pitch_tenths`, `bank_tenths` | INTEGER NULL | the sim's pitch as logged (its sign is checked in the sim; the scoring flips it) and right wing down positive; NULL only means not logged |
| `vref_kt` | INTEGER NULL | > 0; NULL only means not known (no PMDG data, or not entered in the FMC) |
| `off_centreline_dm`, `off_heading_tenths` | INTEGER NULL | information only, never scored (D-122); NULL only means no runway was named. The roll's average offset, unsigned |
| `runway` | TEXT | migration 14 (D-262): the runway end landed on ("30L"); `''` when none was named or the flight was measured before 0.20.0 |
| `past_threshold_m` | INTEGER NULL | migration 14 (D-262): metres from the landing threshold (the sim's displaced threshold) to the touchdown, negative when short; −5,000 to 10,000. Information only. NULL only means not measured (before 0.20.0, or that end's threshold wasn't read) |
| `touchdown_off_centreline_dm` | INTEGER NULL | migration 14 (D-262): the touchdown's offset from the centreline in decimetres, right of the landing direction positive. Information only; NULL as above |

### `flight_review` and `flight_review_item`

Claude's review (D-156, D-161), once per flight, never replaced: `flight_id` (PK, FK → `flight_debrief`), `summary`,
`landing`, `atc` (TEXT, may be empty), `model` (not empty: the model that wrote it) and `written_at` (UTC instant).
What to work on is one `flight_review_item` per point: primary key `(flight_id, seq)`, FK → `flight_review`, `seq`
≥ 0, `text` not empty.

## Milestone 10's processes

**Settling.** `settleIfFlown` reads the flight's lines back (`loadFlightEvents`), measures them (`measureFlight`, with
"diverted" when the arrival isn't the planned destination) and `settleFlight` writes `flight_debrief`, the value and
skip rows and `flight_landing` in the settling transaction.

**The review.** Written after the transaction, in the background (`ReviewWriter`): one automatic try right after
settling, then only when Dave presses Retry. `storeReview` writes `flight_review` and its items in one transaction and
fails if the flight already has one.

## Milestone 10's APU checks (migration 8)

Migration 8 adds two `check_part` rows, `apu_on_after_transition_s` and `apu_on_at_shutdown` (D-172, D-173). No table
changes. Flights measured before it have neither part, valued or skipped, and show both checks as "Not measured on
this flight".

## Milestone 12's airport city (migration 9)

Migration 9 adds `airport.city` (D-181), empty until `blocktime-import` runs again; the dashboard shows the airport's
name for an empty city.

## Growing sets become lookups (schema version 10)

Migration 10 (review 2.1, D-238) is the first rebuild migration. It adds two lookup tables, seeded by the migration,
and rebuilds `airplane`, `planned_flight` and `flight` so their columns point at them:

- **`flight_kind`** (`code` TEXT PK): `passenger`, `vip`, `charter`, `cargo`, `delivery`. `planned_flight.kind` and
  `flight.kind` are foreign keys to it, so positioning legs or background flights are a new row, not a rebuild. The
  rule `CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))` stays: it's about two kinds, not the set.
- **`return_reason`** (`code` TEXT PK): `unpaid`. `airplane.return_reason` is a foreign key to it.

Every other column, rule and index is as before, in the same column order; the three new foreign keys are indexed.
`aircraft_type.family` and `role` stay `CHECK`s (D-039 fixes the families; every type has a role, D-090), and
`airplane.monthly_lease_cents` waits for D-219's per-hour lease (review 2.2); migration 16 replaced it.

## Milestone 15b's tables (migration 11, schema version 11)

`airplane` is rebuilt without `fleet_id`, and the `fleet` table is dropped (D-244). `return_reason` gains
`'returned'`; `ledger_category` gains `delivery_fee` and `lease_refund`.

### `airplane_simbrief` (dropped in migration 18)

The rest of an airplane's SimBrief screenshot (read time, base type, max passengers, empty weight, MZFW, MTOW, max
fuel, max cargo), one row per airplane; no row meant no screenshot yet. Migration 18 seeded each layout's
`simbrief_profile` from it.

### `instant_delivery` and `instant_delivery_line` (the lines dropped in migration 16)

Since milestone 18 instant delivery is free (D-287): `instant_delivery` is only the record of where a plane was
delivered, and `instant_delivery_line` is gone. What 15b built: an airplane delivered at once instead of flown from its factory (D-245): one row per lease at most (`UNIQUE` on the
airplane), with the factory and the airport, and its money lines (the delivery estimate's pilots, maintenance, ATC
and landing, plus the Delivery fee), each a `ledger_line` pointed at by an `instant_delivery_line` row. Delivering to
the factory itself writes nothing: there's nothing to buy.

| Column | Type | Rules |
|---|---|---|
| `instant_delivery_id` | INTEGER PK | |
| `airplane_id` | INTEGER | `UNIQUE`; FK → `airplane`, `ON DELETE RESTRICT` |
| `from_airport_id`, `to_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; each indexed; `CHECK` they differ |

| `instant_delivery_line` | Type | Rules |
|---|---|---|
| `ledger_line_id` | INTEGER PK | FK → `ledger_line`, `ON DELETE RESTRICT` |
| `instant_delivery_id` | INTEGER | FK → `instant_delivery`, `ON DELETE RESTRICT`; indexed |

### `lease_refund` (dropped in migration 16)

Until milestone 18, the refund when Dave returns an airplane (design.md §5, D-245): one `ledger_line` (category `lease_refund`) per lease
at most. Only a month already charged is refunded, and a $0 refund writes no line.

| Column | Type | Rules |
|---|---|---|
| `ledger_line_id` | INTEGER PK | FK → `ledger_line`, `ON DELETE RESTRICT` |
| `airplane_id` | INTEGER | `UNIQUE`; FK → `airplane`, `ON DELETE RESTRICT` |

## Milestone 15b's processes

- **Returning** (`returnAirplane`): `returned_on` today with reason `returned`. Refused while the airplane has a
  planned flight. Until milestone 18 it also posted a refund for the unused days of a month already charged.
- **A new screenshot** (`applyReread`): until migration 18 it replaced one airplane's limits, SimBrief values, holds,
  tail and Internal ID. Since then it replaces its layout's `simbrief_profile` (see milestone 18c's processes).

## Milestone 16's tables (migration 12, schema version 12)

Additive: `planned_flight` and `flight` gain `additional_fuel_lb` (INTEGER, ≥ 0, default 0 = none): the extra fuel
typed on the dispatch form and sent to SimBrief, copied to the flight at settlement.

### `accepted_breakdown`, `accepted_line` and `accepted_line_quantity`

The money as the dispatch report showed it when the flight was accepted (D-222, D-251): every line with its working,
and the rate locked. One breakdown per accepted flight. Income and cost follow the sign of `cents`; lines are in the
preview's order (income first). A rate is stored in millionths of a dollar so it stays an integer; quantities
(hours, passengers, pounds, miles) are `REAL` since they aren't money.

| `accepted_breakdown` | Type | Rules |
|---|---|---|
| `accepted_breakdown_id` | INTEGER PK | |
| `accepted_at` | TEXT | UTC instant |
| `at_block_out` | INTEGER | 0 or 1: 1 when block out accepted it (D-250) |

| `accepted_line` | Type | Rules |
|---|---|---|
| `accepted_breakdown_id` | INTEGER | FK → `accepted_breakdown`, `ON DELETE CASCADE` |
| `position` | INTEGER | ≥ 0; PK `(accepted_breakdown_id, position)` |
| `category` | TEXT | FK → `ledger_category`, `ON DELETE RESTRICT`; indexed |
| `label` | TEXT | not empty |
| `cents` | INTEGER | a multiple of 500 (D-080); 0 for a fuel line with nothing to add |
| `rate_micro_dollars` | INTEGER | the rate × 1,000,000 |
| `rate_basis` | INTEGER | ≥ 1 (100 for "/ 100 lb") |
| `rate_unit` | TEXT | "" when the quantities say it |

| `accepted_line_quantity` | Type | Rules |
|---|---|---|
| `(accepted_breakdown_id, position)` | INTEGER | FK → `accepted_line`, `ON DELETE CASCADE` |
| `quantity_position` | INTEGER | ≥ 0; PK with the two above |
| `value` | REAL | ≥ 0 |
| `unit` | TEXT | not empty: "passengers", "h", "pilots", "lb", "nm" |

### `planned_flight_acceptance` and `flight_acceptance`

Which flight a breakdown belongs to. A planned flight's link cascades when it's deleted; the settled flight's is
history (`RESTRICT`). The breakdown moves from one link to the other at settlement, so it's never copied. No row
means not accepted (a planned flight) or settled before milestone 16 (a flight).

| Column | Type | Rules |
|---|---|---|
| `planned_flight_id` / `flight_id` | INTEGER PK | FK → `planned_flight` (`CASCADE`) / `flight` (`RESTRICT`) |
| `accepted_breakdown_id` | INTEGER | `UNIQUE`; FK → `accepted_breakdown`, `ON DELETE RESTRICT` |

## Milestone 16's processes

- **Accept** (`acceptPlannedFlight`): in one transaction, the planned flight's old breakdown (if any) is deleted, then
  the new one, its lines and quantities, and the link are written.
- **Re-import after Accept** calls Accept again with the new preview and the same locked rates (D-233): one breakdown
  per flight, always the latest.
- **Change flight** (`updatePlannedFlight`, before Accept only) rewrites the row and its cabins and deletes the
  imported plan and any breakdown.
- **Cancel** deletes the planned flight's breakdown, then the planned flight (its cabins, plan and link cascade).
- **Settling** (`settleFlight`) prices from the accepted lines (only pilots, flight attendants, maintenance and fuel
  are worked out again), moves the breakdown to `flight_acceptance` and copies `additional_fuel_lb`, all in the
  settlement's transaction. A flight with no breakdown (recorded by 0.17) is priced from `rates.yaml` as before.

## The destination altimeter in seconds (migration 13, schema version 13)

Migration 13 adds one `check_part` row, `destination_baro_late_s` (D-254): the seconds from the transition level
until both altimeters are within 1 hPa of the destination ATIS. No table changes. Flights measured before it keep
`destination_baro_off_tenths` (valued or skipped), which still scores by the old rule; newer flights store only the
new part.

## Milestone 18: the money's fresh start (migration 16, schema version 16)

The lease is charged per block hour as a line on each flight (D-284), delivery flights are free with a $1,000
Self-Delivery Bonus (D-287), and Dave's airline started again from $0 with every settled flight priced once more
(D-288, `docs/money.md` "The reset"). Migration 16 is a rebuild (foreign keys off), in one transaction:

1. **`airplane` rebuilt** with `hourly_lease_cents` (> 0, a multiple of 500) in `monthly_lease_cents`' place. Each
   airplane's value is its type's new rate, written into the migration (737-600 $500, BBJ2 $600, 737-800 $940,
   737-800 BCF $340, 777-200ER $3,270, 777-300ER $4,000, 777F $5,195), returned airplanes included. A test checks
   those literals against the aircraft files at release. The six indexes are made again.
2. **Dropped:** `lease_charge`, `lease_refund` and `instant_delivery_line`. `instant_delivery` stays as the record of
   where a plane was delivered.
3. **The ledger is emptied:** every `flight_money_line` and `ledger_line`, and the opening cash's unique index.
   `ledger_category` loses `opening_cash`, `delivery_fee` and `lease_refund` and gains `self_delivery_bonus`
   ("Self-Delivery Bonus"). A planned flight's acceptance (breakdown, lines, quantities, link) is dropped: it was
   priced at the old rates, and the flight is priced again when Dave accepts or re-imports it.
4. **The C++ step** (`resetFlightMoney` in `money_reset.cpp`, run by `applyMigration` after the SQL and before the
   foreign key check, D-294) prices every settled flight again in `flight_id` order with rates frozen in the code
   (`resetRates()`, never `rates.yaml`): from its kind, `flight_cabin`, cargo, the great-circle distance from its
   origin to its planned destination, its airplane's seats, limits and new hourly lease, its plan's block time and ramp
   fuel when it has a `flight_plan`, its real block time (block in − block out) and the fuel added
   (`fuel_out_lb − fuel_on_record_lb`, never below 0) at its own fuel price. A flight with a `flight_acceptance` gets
   its breakdown's lines replaced by the new preview (`replaceAcceptedLines`, `accepted_at` kept) and settles from it
   with `settleAccepted`, so its summary rebuilds its workings (`settledMoney`); any other flight is priced as settled.
   The lines are posted at the flight's block in with their `flight_money_line` rows (`postFlightLines`, which
   settlement also uses).

This rewrite of history is the one approved exception to "history is facts" (D-288). On Dave's airline it gives
$198,605 (flights 1–12 within $5 of `docs/money.md`'s table).

## Milestone 18's processes

- **Leasing** posts nothing; **returning** posts nothing (`return_reason` `'returned'`). Instant delivery writes its
  `instant_delivery` row only. A lease is refused only while cash is below zero.
- **Settling** prices the Lease line with the rest: `quantities` the block hours, the rate the airplane's
  `hourly_lease_cents`. An accepted flight's Lease line is worked out again from the real block time, like pilots and
  maintenance. A delivery's only line is `self_delivery_bonus`.
- Nothing runs on a timer: `AirlineSession`'s minute tick only refreshes the notices.

## Fix step 4: tracks (migration 17, schema version 17)

A settled flight keeps its track (D-300, D-301), so the Flights and Journeys maps read the database instead of every
log on disk. The log stays the full record (D-008): this is a thinned copy, written once.

### `flight_track`

One row per flight that has a track. No row means its log wasn't found: the map draws a line between the two airports.
**History:** written once, in the settling transaction (behind its own savepoint, so a bad track never stops the money)
or by the startup backfill for flights settled before 0.24.0; never updated.

| Column | Type | Rules |
|---|---|---|
| `flight_id` | INTEGER | primary key, → `flight` ON DELETE CASCADE |
| `distance_m` | INTEGER | ≥ 0; summed over every position from block out to block in, before thinning |
| `max_alt_ft` | INTEGER | −2,000…200,000 (D-025's range); the highest telemetry `alt_ft` |

### `flight_track_point`

The thinned track (`thinTrack` in `flight_track.cpp`): Douglas–Peucker at 10 m on lat/lon, keeping the ends, the
highest point and both sides of every altitude-band change; at most 2,000 points (the tolerance doubles until it
fits). The block out and block in positions have altitude 0.

| Column | Type | Rules |
|---|---|---|
| `flight_id` | INTEGER | → `flight_track` ON DELETE CASCADE |
| `seq` | INTEGER | ≥ 0, from 0 in flown order; primary key with `flight_id` |
| `lat` | REAL | −90…90 |
| `lon` | REAL | −180…180 |
| `alt_ft` | INTEGER | −2,000…200,000 |

## Fix step 4's processes

- **Settling** reads the track from the flight's log lines (from its own `block_out` to its `block_in`) and writes
  both tables in the settling transaction.
- **The backfill** (`backfillFlightTracks`, run once at startup in `app_main.cpp`, before Flights first reads its
  rows) gives every flight without a `flight_track` row one from its log, one transaction per flight. A flight whose
  log isn't found is skipped and looked for again at the next start.
- **Flights** reads a flight's points by its `log_flight_id` when its map is drawn.

## Milestone 18c: ships (migration 18, schema version 18)

One SimBrief profile per layout, shared by its airplanes, so SayIntentions never rewrites the sim's registration
(`docs/ships.md`, D-304, D-305). Migration 18 is a rebuild (foreign keys off), in one transaction:

1. **`layout`, `layout_cabin`, `layout_hold` and `simbrief_profile` created** (below).
2. **A layout for each layout name in use**, by the new names (`737-800 Two-class` → `737-800 Premium`, `737-800
   All-economy` → `737-800 Economy`), in the order of its first airplane. Its cabins and holds are copied from its
   newest airplane; the start-up sync writes the files' over them right after.
3. **A profile per layout** from its newest leased airplane that has both an `airplane_simbrief` and an
   `airplane_limits` row. Returned airplanes' rows go: they describe no ship Dave can fly. A layout with no such
   airplane has no profile (Dave's BBJ2 VIP).
4. **`airplane` rebuilt** with `layout_id` in place of its type, layout name, registration, tail number and SimBrief
   airframe, keeping every `airplane_id`. `airplane_cabin`, `airplane_hold`, `airplane_limits` and
   `airplane_simbrief` are dropped.
5. **The 737-600 type is deleted** unless a layout uses it (its aircraft file is gone).

On Dave's airline: seven ships with their flights, Ships 4, 6 and 7 leased, three profiles, cash unchanged
(`Ships.DISABLED_DavesAirlineCopy`).

### `layout`

A type in one configuration, from the aircraft files (`737-800 Premium`). Reference data like `aircraft_type`:
written at every start (`syncCatalogLayouts` in `layouts.cpp`, after the types), by name. A layout the files no longer
have keeps its row and its last cabins and holds, for the returned airplanes that point at it.

| Column | Type | Rules |
|---|---|---|
| `layout_id` | INTEGER PK | |
| `aircraft_type_id` | INTEGER | FK → `aircraft_type`, `ON DELETE RESTRICT`; indexed |
| `name` | TEXT | `UNIQUE`, not empty |

### `layout_cabin` and `layout_hold`

The layout's seats per cabin class (none for a freighter) and its hold shares, replaced from the files at every start.
A hold's limit is SimBrief's Max Cargo split in these shares (`holdsForMaxCargo`, D-246), from the layout's profile.

| `layout_cabin` | Type | Rules |
|---|---|---|
| `layout_id` | INTEGER | FK → `layout`, `ON DELETE CASCADE` |
| `cabin_class` | TEXT | `CHECK (cabin_class IN ('economy', 'business', 'first'))` |
| `seats` | INTEGER | > 0 |

| `layout_hold` | Type | Rules |
|---|---|---|
| `layout_id` | INTEGER | FK → `layout`, `ON DELETE CASCADE` |
| `hold` | TEXT | `CHECK (hold IN ('forward', 'aft', 'bulk', 'main_deck'))` |
| `share_lb` | INTEGER | > 0; the hold's share of Max Cargo, from the file |
| `ratio` | INTEGER | > 0; the hold's share of the bag split (4 and 5 for the 737's 4:5) |

Primary keys `(layout_id, cabin_class)` and `(layout_id, hold)`.

### `simbrief_profile`

What the screenshot of the layout's shared SimBrief airframe gave (D-242, D-304). One row per layout at most; **no
row means no screenshot yet**, so the layout's ships can't be flown until one is read. **Current state:** a new
screenshot replaces the row; settled flights keep their own figures.

| Column | Type | Rules |
|---|---|---|
| `layout_id` | INTEGER PK | FK → `layout`, `ON DELETE CASCADE` |
| `simbrief_airframe_id` | TEXT | `UNIQUE`, not empty: SimBrief's Internal ID. Its registration is the livery's default and isn't stored (D-305) |
| `read_at` | TEXT | UTC instant of the reading |
| `base_type` | TEXT | not empty; SimBrief's Base Type (`B738`, `BBJ2`) |
| `max_passengers` | INTEGER | ≥ 0; equals the layout's seats when read |
| `empty_weight_lb`, `mtow_lb`, `max_fuel_lb`, `max_cargo_lb`, `min_runway_ft`, `mlw_lb`, `passenger_weight_lb` | INTEGER | > 0 |
| `mzfw_lb` | INTEGER | > `empty_weight_lb`; max payload is their difference |
| `bag_weight_lb` | INTEGER | ≥ 0 |

## Milestone 18c's processes

- **The layouts sync** at every start, after the types (`AirlineSession`): each layout in the files is inserted or
  updated by name, its cabins and holds replaced, in one transaction.
- **Leasing** a layout without a profile needs the screenshot, and writes the profile with the airplane; a layout with
  one takes no screenshot (`leaseAirplane`).
- **A new screenshot** (`applyReread`, from any ship of the layout) replaces the layout's `simbrief_profile`, so every
  ship of the layout flies the new values. Refused while the ship is returned, while any ship of the layout has a
  planned flight (its limits would change under the dispatch report), when the seats don't match the layout or the
  Internal ID is another layout's profile.
- **Flying** a ship whose layout has no profile is refused with "Ship N needs its layout's SimBrief profile: use New
  screenshot on the aircraft screen." (`flyRefusal`).
- **The event log** names the ship by `airplane_id` in `flight_accepted` (recorder.md).

## Milestone 19a: journeys (migration 19, schema version 19)

A journey is a loop of legs in one layout that Dave flies a leg at a time at full load; once every leg is flown it
can later run as a rotation (`docs/journeys.md`, D-307, D-309). Migration 19 only adds tables: `flight` and
`planned_flight` are unchanged, and a journey only points at them through link tables. **Derived, never stored:** a
journey's state (planned, flying, paused, complete) and its next leg (`journey_store.cpp`), and a leg's origin (the
previous leg's destination; the journey's start for leg 1).

### `journey`

| Column | Type | Rules |
|---|---|---|
| `journey_id` | INTEGER PK | |
| `name` | TEXT | `UNIQUE`, not blank |
| `layout_id` | INTEGER | FK → `layout`, `ON DELETE RESTRICT`; indexed |
| `start_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed; where the loop starts and ends |
| `airplane_id` | INTEGER NULL | FK → `airplane`, `ON DELETE RESTRICT`; `UNIQUE` (one journey per ship). The ship on it now; NULL when planned, paused or complete |
| `first_flight_number` | INTEGER | 100–9999; the legs are numbered from it (D-307) |
| `created_at` | TEXT | UTC instant |

### `journey_skipped_digit`

The last digits no leg number may end in, a row per digit (none by default). Primary key `(journey_id, digit)`;
`journey_id` FK `ON DELETE CASCADE`; `digit` 0–9.

### `journey_leg`

| Column | Type | Rules |
|---|---|---|
| `journey_leg_id` | INTEGER PK | |
| `journey_id` | INTEGER | FK → `journey`, `ON DELETE CASCADE`; `UNIQUE (journey_id, seq)` (also its index) |
| `seq` | INTEGER | ≥ 1, the leg's place in the loop |
| `destination_airport_id` | INTEGER | FK → `airport`, `ON DELETE RESTRICT`; indexed |
| `connecting` | INTEGER | 0 or 1; never 1 on leg 1. The load carries over from the previous leg |
| `flight_number` | TEXT | `UNIQUE` across all legs; 3–4 digits, no leading 0. Never a ship's free-flight number: checked in code (`journeyNumberClash`), since one index can't span two tables |

### `journey_leg_flight`

A flown leg's settled flight, written in the settle transaction. Primary key `journey_leg_id` (FK `ON DELETE
CASCADE`: it goes with its leg); `flight_id` `UNIQUE`, FK → `flight` `ON DELETE RESTRICT` (deleting a journey never
deletes a flight, and a linked flight can't be deleted).

### `planned_flight_journey_leg`

Marks a planned flight as a journey leg. Primary key `planned_flight_id` (FK `ON DELETE CASCADE`: cancelling or
settling the flight removes it); `journey_leg_id` `UNIQUE`, FK → `journey_leg` `ON DELETE RESTRICT`, so a journey
can't be deleted while one of its legs is planned.

## Milestone 21: rotations (migration 20, schema version 20)

A complete journey with ships assigned is a rotation (`docs/rotations.md`, D-328 to D-331, D-338). The dispatcher
writes each ship's day; at departure the leg's rolled timeline is written once and never deleted (D-331); at block in
its money is posted. Background legs are never in `flight`, so they don't count toward Dave's hours, slots or
logbook (D-114). Migration 20 adds one column and eight tables.

- **`journey.belly_cargo`** INTEGER 0/1, default 1: the rotation's belly cargo option (D-337). Only airliner layouts
  offer it.

### `rotation_ship`

| Column | Type | Rules |
|---|---|---|
| `airplane_id` | INTEGER PK | FK → `airplane`, `ON DELETE RESTRICT`: one rotation per ship |
| `journey_id` | INTEGER | FK → `journey`, `ON DELETE RESTRICT`; indexed. At most legs − 1 rows per journey (checked in code, `assignShip`) |
| `paused`, `removing` | INTEGER | 0/1 each, never both. Paused: Dave's for free flights after its current leg. Removing: the engine frees the ship (deletes the row) where it parks |
| `active_since` | TEXT | UTC instant: assigned or last resumed. With no `ship_day` since then, the ship's day is made at once |

A ship can't be on a journey and a rotation at once: checked in code (`shipRefusal`, `assignShip`), as one index
can't span two tables.

### `ship_day`

One dispatch of one ship (D-329): `ship_day_id` PK; `airplane_id` and `journey_id` FKs `ON DELETE RESTRICT`
(`journey_id` indexed); `dispatched_at` (UTC instant); `UNIQUE (airplane_id, dispatched_at)`. Written even with no
legs (a ship assigned during the curfew), so the next dispatch follows from the latest row.

### `scheduled_leg` and `scheduled_leg_cabin`

A leg of a ship's frozen day: `ship_day_id` (FK `ON DELETE CASCADE`), `journey_leg_id` (FK `ON DELETE RESTRICT`,
indexed), `day_seq` ≥ 1 (`UNIQUE (ship_day_id, day_seq)`), `scheduled_out_at` and `scheduled_in_at` (UTC instants,
in after out; on time is measured against them) and the load sheet's `cargo_lb`. Passengers per class are in
`scheduled_leg_cabin` (PK `(scheduled_leg_id, cabin_class)`, FK CASCADE). Undeparted legs are deleted when a day is cut
short (the curfew, a pause, a remove); a departed one can't be (below).

### `background_leg`

A departed leg's rolled timeline, written once at departure (D-331): `scheduled_leg_id` PK (FK → `scheduled_leg`,
**`ON DELETE RESTRICT`**: a departed leg's record can never go), `block_out_at`, `takeoff_at`, `landing_at`,
`block_in_at` (strictly increasing; `block_in_at` indexed), and `fuel_on_record_lb`, `fuel_out_lb`, `fuel_in_lb`.
Not stored, because they follow: its gates and route (the journey flight's), the fuel added
(`max(0, fuel_out − fuel_on_record)`), the fuel used (`fuel_out − fuel_in`).

### `background_leg_phase`

Its phase starts, mapped from the journey flight's (D-338): PK `(scheduled_leg_id, seq)`, FK CASCADE, `phase` as
`flight_phase`'s, `started_at`.

### `background_leg_settlement` and `background_leg_money_line`

A settled leg: `scheduled_leg_id` PK (FK → `background_leg`, `ON DELETE RESTRICT`) and `settled_at`. Its money lines
are `ledger_line`s posted at its block in, each linked by `background_leg_money_line` (`ledger_line_id` PK FK
RESTRICT, `scheduled_leg_id` FK RESTRICT, indexed), as `flight_money_line` does for Dave's flights. The money, the
settlement row, the links and the airplane's move are one transaction. A new `ledger_category`, `admin_fees` ("Admin
fees"), is the line only background legs pay (D-292).
