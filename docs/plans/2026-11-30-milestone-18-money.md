# Milestone 18 — Money: fares, the lease by the hour, and a fresh start Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the money item (D-216 to D-221) as designed with Dave on 2026-11-30: the lease charged per block hour as
a line on each flight, with no monthly charge and no refund; fares and rates retuned (the 777 at about 2× a 737-800,
the BBJ2 a little above it, freighters per family); free delivery flights with a $1,000 Self-Delivery Bonus;
widebody night loads of 60–90%; and Dave's airline started again from $0, every settled flight priced again once.

**Architecture:** the rates stay in `rates.yaml` (D-107) with new keys. The lease rate moves from a monthly value to
an hourly one, in the aircraft files, on `airplane` (copied at lease, D-082) and on `PriceInput`. `pricePreview`
adds the Lease line and `settleAccepted` re-works it from the real block time. Leasing loses its monthly charges,
refunds, opening cash and instant-delivery price. Migration 16 rebuilds `airplane`, empties the ledger and, in a new
C++ step the runner runs inside the migration's transaction, prices every settled flight again with rates frozen in
the migration. It replaces the accepted breakdowns of flights accepted on the dispatch report so their summaries
keep their workings. QML only displays new texts.

**Tech Stack:** C++20 (MSVC), SQLite (sqlite3 C API, migration 16), yaml-cpp (config readers), GoogleTest, Qt 6 /
QML.

**Spec:** `docs/money.md` (approved by Dave, 2026-11-30). Specs updated in Task 9: `docs/design.md` §5, §6, §9, §11
and §12, `docs/database.md`, `docs/fleet.md`, `docs/dispatch.md`. The decisions are D-283 to D-294.

## Global Constraints

- Every money line is a multiple of $5, rounded when posted (D-080). A fare is rounded per passenger (D-257).
- History is facts. Migration 16's rebuilt ledger is the one approved exception (D-288). Nothing else rewrites a
  settled flight, a ledger line or an accepted breakdown.
- Migration 16's rates and lease rates are written literally in the migration code. It never reads `rates.yaml`,
  the aircraft files or `Rates{}`'s defaults.
- Database rules (CLAUDE.md, D-078, D-090): STRICT, `NOT NULL`, `CHECK`, foreign keys with explicit `ON DELETE`, an
  index on every foreign key. `foreign_key_check` must be empty after the rebuild.
- `kAirlineSchemaVersion` = 16. The backup is `blocktime.before-schema-16.db` (D-226).
- `Rates{}`'s defaults equal `config/rates.yaml`, and a test checks it.
- QML only displays. Every text comes from C++ with a test. Theme values stay in `qml/Theme.qml`, and
  `blocktime-app_qmllint` reports only ReplayBar's old info line.
- No warnings at `/W4 /permissive- /utf-8`. Both `x64-debug` and `x64-release` build and pass `ctest`, since Dave
  runs the release build.
- Version 0.22.0 (`project(blocktime VERSION 0.22.0 …)`).
- Minus signs in user-facing text are U+2212 (`−`).
- Config readers follow the happy path only (D-099): no drift warnings and no checks beyond the existing reader
  style.
- No sim test. The money is checked against Dave's settled flights (the table in `docs/money.md`, step 5) and the
  fixtures.

## Findings and Dave's answers (2026-11-30)

- Dave's airline is at schema **14** (migration 15 has shipped but hasn't run there). Opening 0.22.0 runs 15 then 16
  and makes one backup. There is no planned flight (`planned_flight` is empty), and Dave won't plan one before
  0.22.0, so the upgrade steps only need to say "no planned flight".
- `settledMoney()` (src/settled_money.cpp) rebuilds a summary's workings from `flight_acceptance`. Dave chose to
  re-price flights 9–12's accepted breakdowns too, so their workings survive (docs/money.md, reset step 4).
- The `lease` ledger category already exists (label "Lease", from migration 2). The flight's Lease line reuses it.
- `starting_cash` in `airline.yaml` was $5,000,000. It goes, and a new airline starts at $0.
- `settleAccepted` adds a missing fuel line. Every accepted breakdown since 0.18 has one (Accept needs a plan, and
  the fuel line is kept even at $0). So the only flight that ever lacks one is a free delivery, which must stay free.

## Decisions (logged while planning, in `docs/decisions.md`)

- D-283 money targets (supersedes D-217). D-284 the lease per block hour (supersedes D-096, D-132, the monthly parts
  of D-083 and D-245's refund). D-285 the rates. D-286 widebody night loads. D-287 free delivery flights and the
  bonus (supersedes D-245's instant delivery price). D-288 the reset. D-289 no floor. D-290 not a FlyHub clone; the
  deposit is dropped and the money sponge deferred. D-291 the flights-per-month setting dropped (supersedes D-220).
  D-292 rotations' money rules. D-293 milestone 18b, the logbook.
- **D-294 (Claude's calls in this plan, approved by Dave 2026-11-30):**
  - The Lease line is the last cost. Its board label is "Lease" and its ring family is "crew", next to maintenance
    (both are per-hour costs of flying the airplane).
  - The bonus's board label is "Bonus" and its working reads "$1,000 / delivery".
  - `settleAccepted` no longer adds a missing fuel line.
  - `rollLoads` takes the family.
  - The runner's C++ step is a function pointer on `Migration`.
  - The categories `opening_cash`, `delivery_fee` and `lease_refund` are deleted with their tables.
  - The refusal text below zero is "Cash is below zero (−$X). Fly a leg to bring it back first."
  - Dave's airline is checked with a disabled test pointed at a copy.

## Review Focus

1. **Opening Dave's schema-14 airline:** 15 and 16 run together, behind one backup, and the balance equals the sum
   of the flights' lines. Pinned in Task 6: the reset test starts at schema 14.
2. **A drift between the migration's frozen lease rates and the aircraft files:** an unknown type code would fail
   the migration (NOT NULL). Pinned in Task 6: every catalog type's code has a frozen rate equal to its file's
   `lease_per_block_hour` at release.
3. **A flight that runs longer than planned:** the Lease line is re-worked, and the summary says why ("+$X vs the
   dispatch report: N minutes longer than planned"). Pinned in Task 3 (`changesAtSettling` with a lease line).
4. **A delivery accepted on the dispatch report, then flown:** it settles to the bonus only, with no fuel line, and
   its summary rebuilds. Pinned in Task 2 (`settleAccepted`) and Task 6 (the reset's delivery fixture).
5. **A brand-new airline at $0:** it can lease its first airplanes. Below $0 a lease is refused. Pinned in Task 5.

---

### Task 1: Rates — new values, freighter cargo per family, the bonus

**Files:**
- Modify: `src/rates.h`, `src/rates.cpp`, `config/rates.yaml`
- Test: `tests/rates_test.cpp`

**Interfaces:**
- Produces: `FamilyRates` gains `double freighterCargoBasePer100Lb = 0, freighterCargoPer100LbPerNm = 0;`.
  `Rates` gains `double selfDeliveryBonus = 1000;`. Defaults: `economyPerNm = 0.10`;
  `narrowbody{300, 900, 1.00, 200, 300, 42, 0.042}`; `widebody{900, 7500, 2.00, 300, 2500, 29, 0.029}`;
  `vipFareBase = 300, vipFarePerNm = 0.45`; `charterPerHour = 12500`. Every other default is unchanged.
- YAML keys: `narrowbody` and `widebody` each gain `freighter_cargo_base_per_100lb` and
  `freighter_cargo_per_100lb_per_nm`; a new top-level key `self_delivery_bonus: 1000`. The comment on `cargo:` says
  it's belly cargo on passenger flights.

- [ ] **Step 1: Write the failing tests** in `tests/rates_test.cpp`:
  - `TEST(Rates, ShippedFileEqualsDefaults)`: `loadRates("config/rates.yaml")` equals `Rates{}` (update the
    existing test if it already exists).
  - `TEST(Rates, MilestoneEighteenValues)`: `Rates r; EXPECT_EQ(r.economyPerNm, 0.10); EXPECT_EQ(r.widebody.handling, 7500); EXPECT_EQ(r.widebody.maintenancePerHour, 2500); EXPECT_EQ(r.vipFareBase, 300); EXPECT_EQ(r.vipFarePerNm, 0.45); EXPECT_EQ(r.charterPerHour, 12500); EXPECT_EQ(r.narrowbody.freighterCargoBasePer100Lb, 42); EXPECT_EQ(r.narrowbody.freighterCargoPer100LbPerNm, 0.042); EXPECT_EQ(r.widebody.freighterCargoBasePer100Lb, 29); EXPECT_EQ(r.widebody.freighterCargoPer100LbPerNm, 0.029); EXPECT_EQ(r.selfDeliveryBonus, 1000);`.
  - `TEST(Rates, MissingSelfDeliveryBonusNamed)`: a copy of the file without the key gives nullopt, and the error
    contains `missing self_delivery_bonus`.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R Rates` fails on the new values and the
  missing key.
- [ ] **Step 3: Implement.** Add the fields and defaults, read the new keys the way the family maps' other keys are
  read (all required), and update `config/rates.yaml` with the same values.
- [ ] **Step 4: Run them and check they pass:** `ctest --preset x64-debug -R Rates`.
- [ ] **Step 5: Commit** — "Rates for milestone 18: fares, the 777's ground crew and maintenance, freighters per
  family, the delivery bonus (D-285, D-287)".

### Task 2: Pricing — the Lease line, freighter cargo, free deliveries

**Files:**
- Modify: `src/pricing.h`, `src/pricing.cpp`
- Test: `tests/pricing_test.cpp`

**Interfaces:**
- Consumes: Task 1's `FamilyRates` freighter fields and `Rates::selfDeliveryBonus`.
- Produces:
  - `PriceInput` gains `Cents leaseCentsPerHour = 0;` (the airplane's hourly lease, D-284).
  - The Lease line is `{"lease", "Lease", -cents, {{crewH, "h"}}, leaseCentsPerHour / 100.0, 1, ""}`, appended
    after maintenance. Its working reads "1.9 h × $940". At $0 it's left out, as `add` already does.
  - A delivery's whole preview is `income = {{"self_delivery_bonus", "Self-Delivery Bonus", +bonus, {}, bonus, 1, "delivery"}}`
    with no costs, `fuelIncluded = true` and `totalCents` = the bonus.
  - Cargo income: when `role == "freighter"`, the rate is the family's freighter base + per-nm rate × distance;
    otherwise `cargoBasePer100Lb` + `cargoPer100LbPerNm` × distance, as today.
  - `settleAccepted(accepted, actualBlockHours, fuelAddedLb, fuelPriceCentsPer100Lb)` keeps its signature. It also
    re-works `lease` (`quantities[0].value = actualBlockHours`, like maintenance), re-works an existing fuel line,
    and **no longer adds** a missing one. The parameter `fuelPriceCentsPer100Lb` goes unused; leave it and note
    why, since its three callers stay unchanged.

- [ ] **Step 1: Write the failing tests** in `tests/pricing_test.cpp`:
  - `TEST(Pricing, LeaseLineFromPlanBlockTime)`: 737 airliner passenger, `planBlockS = 6840`,
    `leaseCentsPerHour = 94000`. The cost with category `"lease"` has `cents == -178500`,
    `workingText(...) == "1.9 h × $940"`, and is `p.costs.back()`.
  - `TEST(Pricing, LeaseLineUsesActualBlockTime)`: the same with `actualBlockHours = 2.0` gives `-188000`.
  - `TEST(Pricing, NoLeaseLineWithoutRate)`: `leaseCentsPerHour = 0` gives no `"lease"` line.
  - `TEST(Pricing, DeliveryIsFreeWithBonus)`: kind Delivery, 737, 560 nm, `planRampFuelLb = 9000`,
    `leaseCentsPerHour = 94000`. Expect `p.income.size() == 1`, `p.income[0].category == "self_delivery_bonus"`,
    `cents == 100000`, `workingText == "$1,000 / delivery"`, `p.costs.empty()`, `p.totalCents == 100000`,
    `p.fuelIncluded`.
  - `TEST(Pricing, NarrowbodyFreighterRate)`: 737 freighter, kind Cargo, `cargoLb = 20000`, 500 nm. The cargo line
    is `1260000`.
  - `TEST(Pricing, WidebodyFreighterRate)`: 777 freighter, `cargoLb = 100000`, 500 nm. The cargo line is `4350000`.
  - `TEST(Pricing, BellyCargoRateUnchanged)`: 737 airliner passenger, `cargoLb = 5000`, 500 nm. Cargo is `145000`.
  - `TEST(Pricing, MilestoneEighteenFares)`: at 500 nm the economy line's rate is `140`, VIP's is `525`, and a
    1.5 h charter is `2500000` (the 2 h minimum).
  - `TEST(Pricing, WidebodyGroundCrewAndMaintenance)`: 777 airliner passenger at 2.0 h. Handling is `-750000` and
    maintenance is `-500000`.
  - `TEST(Pricing, SettleAcceptedReworksLease)`: accepted at 1.9 h with lease 94000, settled at 2.25 h. The lease
    line is `-211500` (2.25 × 940 = 2,115).
  - `TEST(Pricing, SettleAcceptedDeliveryStaysFree)`: `settleAccepted(deliveryPreview, 1.5, 3000, 4100)` keeps
    `costs.empty()` and `totalCents == 100000`.
  - Update or delete the existing test that expected a missing fuel line to be added.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R Pricing`.
- [ ] **Step 3: Implement** in `pricePreview` and `settleAccepted`. A delivery returns right after its bonus line;
  the cargo rate branches on `in.role`.
- [ ] **Step 4: Run them and check they pass:** `ctest --preset x64-debug -R "Pricing|FlightSettlement|SettledMoney|FlightDraft"`.
  Fix the existing expectations that move with the new rates, and show each changed number in the diff.
- [ ] **Step 5: Commit** — "Pricing: the lease per block hour as a flight line, freighter rates per family, free
  deliveries with the bonus (D-284, D-285, D-287)".

### Task 3: How the new lines show — board, ring, workings, summary changes

**Files:**
- Modify: `src/dispatch_report.cpp`, `src/settled_money.cpp`
- Test: `tests/dispatch_report_test.cpp`, `tests/flight_summary_test.cpp` (or wherever `changesAtSettling` is
  tested)

**Interfaces:**
- Consumes: Task 2's lines `"lease"` and `"self_delivery_bonus"`.
- Produces: `boardLabel("lease", …) == "Lease"` and `boardLabel("self_delivery_bonus", …) == "Bonus"`;
  `ringFamily("lease") == "crew"`; `isCrewLine` and `chargedByTheHour` include `"lease"`. The `delivery_fee` entry
  in `kShort` is removed.

- [ ] **Step 1: Write the failing tests:**
  - `TEST(DispatchReport, LeaseAndBonusBoardLabels)`: the two labels above, and
    `boardText({"lease", "Lease", "−$1,785", Cost}, tiles)` starts with `"LEASE"` at the board's tile count.
  - `TEST(DispatchReport, LeaseInCrewRingFamily)`: `ringFamily("lease") == "crew"`.
  - `TEST(SettledMoney, LeaseChangeSaysMinutesLonger)`: `changesAtSettling` with the accepted lease at 1.9 h and the
    settled one at 2.0 h (`plannedBlockS = 6840`, `blockS = 7200`). The `"lease"` change's `why ==
    "+$95 vs the dispatch report: 6 minutes longer than planned"`.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R "DispatchReport|SettledMoney"`.
- [ ] **Step 3: Implement** the four changes above.
- [ ] **Step 4: Run them and check they pass:** the same command.
- [ ] **Step 5: Commit** — "Board, ring and summary: the Lease line with the crew, the delivery bonus (D-294)".

### Task 4: Loads — the widebody night band

**Files:**
- Modify: `src/loads.h`, `src/loads.cpp`, `src/flight_draft.cpp`
- Test: `tests/loads_test.cpp`

**Interfaces:**
- Produces: `LoadRoll rollLoads(const std::vector<Cabin>&, const std::vector<Hold>&, const AirplaneLimits&,
  FlightKind kind, std::string_view family, bool daytime, const Roll& roll);`. `passengerBand` gives `{0.60, 0.90}`
  at night for `kind == Passenger && family == "777"`. Everything else is unchanged (day 90–100%, other nights
  40–80%, charter 10–100%). `FlightDraft` passes `airplane_.family`.

- [ ] **Step 1: Write the failing tests:**
  - `TEST(Loads, WidebodyNightBand)`: 777, one economy cabin of 316 seats, night. A roll of `0.0` gives 189
    passengers; a roll of `0.999999` gives 284.
  - `TEST(Loads, NarrowbodyNightBandUnchanged)`: 737, 184 seats, night, roll `0.0`, gives 73.
  - `TEST(Loads, WidebodyDayBandUnchanged)`: 777, 316 seats, day, roll `0.0`, gives 284.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R Loads` (they won't compile until the
  signature changes).
- [ ] **Step 3: Implement** the new parameter and band, and update every caller and existing test to pass the
  family.
- [ ] **Step 4: Run them and check they pass:** `ctest --preset x64-debug -R "Loads|FlightDraft"`.
- [ ] **Step 5: Commit** — "Loads: 777 airliners roll 60–90% at night (D-286)".

### Task 5: The lease by the hour, end to end — catalog, schema, leasing, screens

The one task that changes the stored lease. Everything reading `monthly_lease_cents`, the lease tables and the
starting cash moves together, so the tree builds and passes at the commit.

**Files:**
- Modify: `data/aircraft/*.yaml` (all 7), `src/catalog.h`, `src/catalog.cpp`, `src/airline_db.h`,
  `src/airline_db.cpp`, `src/leasing.h`, `src/leasing.cpp`, `src/fleet_rules.h`, `src/fleet_rules.cpp`,
  `src/airline_config.h`, `src/airline_config.cpp`, `src/airline_session.h`, `src/airline_session.cpp`,
  `src/airline_queries.h`, `src/airline_queries.cpp`, `src/planned_flight.h`, `src/planned_flight.cpp`,
  `src/flight_draft.cpp`, `src/add_aircraft_model.h`, `src/add_aircraft_model.cpp`, `src/aircraft_model.h`,
  `src/aircraft_model.cpp`, `src/fleet_model.h`, `src/fleet_model.cpp`, `qml/AddAircraftPage.qml`,
  `qml/AircraftPage.qml`, `qml/FleetPage.qml`, `config/airline.example.yaml`, `tests/test_airline.h`
- Test: `tests/catalog_test.cpp`, `tests/airline_db_test.cpp`, `tests/leasing_test.cpp`,
  `tests/fleet_rules_test.cpp`, `tests/airline_config_test.cpp`, `tests/airline_session_test.cpp`,
  `tests/planned_flight_test.cpp`, `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 2's `PriceInput::leaseCentsPerHour`.
- Produces:
  - **Aircraft files:** `lease_per_month` becomes `lease_per_block_hour` (dollars, a positive multiple of 5): 737-600
    500, 737-800 BBJ2 600, 737-800 940, 737-800 BCF 340, 777-200ER 3270, 777-300ER 4000, 777F 5195.
    `delivery_fee_per_nm` is removed. `CatalogType::hourlyLeaseCents` replaces `monthlyLeaseCents`, and
    `deliveryFeePerNmDollars` goes.
  - **Migration 16's SQL** (`kMigration16`, `Migration{16, kMigration16, true}`; the C++ step is added in Task 6):
    1. Rebuild `airplane` by the 12-step recipe, exactly as migration 11's table, with `hourly_lease_cents INTEGER NOT
       NULL CHECK (hourly_lease_cents > 0 AND hourly_lease_cents % 500 = 0)` in `monthly_lease_cents`' place. Fill it
       with `CASE t.code WHEN '737-600' THEN 50000 WHEN '737-800 BBJ2' THEN 60000 WHEN '737-800' THEN 94000 WHEN
       '737-800 BCF' THEN 34000 WHEN '777-200ER' THEN 327000 WHEN '777-300ER' THEN 400000 WHEN '777F' THEN 519500 END`
       through a join to `aircraft_type`, returned airplanes included, then make the six indexes again.
    2. `DROP TABLE lease_charge; DROP TABLE lease_refund; DROP TABLE instant_delivery_line;`
    3. `DELETE FROM flight_money_line; DELETE FROM ledger_line; DROP INDEX ledger_line_one_opening_cash;`
    4. `DELETE FROM ledger_category WHERE code IN ('opening_cash', 'delivery_fee', 'lease_refund');` and
       `INSERT INTO ledger_category (code, label) VALUES ('self_delivery_bonus', 'Self-Delivery Bonus');`
    5. `kAirlineSchemaVersion = 16`.
  - **Leasing:**
    - `leaseAirplane` writes `hourly_lease_cents` from the type and posts nothing. Instant delivery writes its
      `instant_delivery` row and places the airplane there with 0 lb, as today, with no line.
    - `leaseRefusal` drops the "Not enough cash" check and refuses only when `cashCents(db) < 0`, with
      `std::format("Cash is below zero ({}). Fly a leg to bring it back first.", formatMoneyFull(cash))`.
    - `returnAirplane` posts nothing; the airplane gets `returned_on` and reason `'returned'`.
    - Removed: `postOpeningCash`, `settleLeases`, `LeaseOutcome`, `refundIfReturned`, `instantDeliveryPrice`,
      `unusedLeaseDays`, `leaseRefundCents`, and the lease-month helpers that nothing else uses.
  - **Config and session:** `AirlineConfig::startingCashCents` and the `starting_cash` key go, and an old key left in
    the file is ignored. `AirlineSession` no longer charges leases. `settle()` only refreshes the start notices, and
    `tick()` keeps its signature.
  - **Queries:** `AirplaneView::hourlyLeaseCents` replaces `monthlyLeaseCents`. `listLedger` drops the joins to the
    three dropped tables and their texts.
  - **Price inputs:** `PlannedFlightView` and `FlightAirplane` gain `Cents hourlyLeaseCents`, read from `airplane`.
    `priceInput()` and `FlightDraft`'s input set `in.leaseCentsPerHour`.
  - **Screens:**
    - `AddAircraftModel::leaseLines` gives `{label "Lease", amount "$940 per block hour"}`, plus
      `{label "Instant delivery", amount "Free"}` when instant delivery is picked. The delivery cost rows,
      `deliveryTotalText` and `cashAfterText` go. The QML note at AddAircraftPage.qml:492 becomes "Nothing is
      charged until it flies: the lease is a line on each flight, by the block hour."
    - `AircraftModel::recordCard` rows are "Fuel on board", "Flights · hours", and "Lease" with
      "$940 per block hour". `leaseMonthText`, `leaseMonthProgress` and their QML bar go.
    - `returnText()` is "The lease ends today. Its slot becomes empty. Its flights stay in your history. This can't
      be undone."
    - `FleetModel::leasesText` and the "Leases / month" stat go.
  - **`config/airline.example.yaml`** loses `starting_cash`.

- [ ] **Step 1: Write the failing tests:**
  - `TEST(Catalog, HourlyLeaseFromFile)`: the shipped 737-800's `hourlyLeaseCents == 94000` and the 777F's `519500`.
  - `TEST(AirlineDb, MigrationSixteenAirplaneHourlyLease)`: build to 15 (`migrateAirlineDatabaseTo(db, 15)`), insert
    a 737-800 and a returned 777-300ER, migrate. Expect `hourly_lease_cents` 94000 and 400000, `hasTable(lease_charge)`
    false (and the same for `lease_refund` and `instant_delivery_line`), the category `self_delivery_bonus` present,
    `opening_cash` absent, `foreign_key_check` empty and `user_version == 16`.
  - `TEST(Leasing, LeaseWritesHourlyRateAndPostsNothing)`: lease a 737-800. `hourly_lease_cents == 94000` and
    `SELECT count(*) FROM ledger_line` is 0.
  - `TEST(Leasing, InstantDeliveryIsFree)`: lease with `instantDeliveryIcao = "KSAN"`. No ledger line, an
    `instant_delivery` row, the airplane at KSAN with 0 lb and not awaiting delivery.
  - `TEST(Leasing, NewAirlineAtZeroCanLease)`: an empty ledger gives `leaseRefusal == ""`.
  - `TEST(Leasing, BelowZeroRefuses)`: one ledger line of −$5 (a flight line) gives
    `"Cash is below zero (−$5). Fly a leg to bring it back first."`.
  - `TEST(Leasing, ReturnPostsNothing)`: return gives no ledger line and `return_reason == 'returned'`.
  - `TEST(PlannedFlight, PriceInputCarriesHourlyLease)`: `priceInput(view).leaseCentsPerHour == 94000` for a
    737-800.
  - `TEST(QtModels, AddAircraftLeaseLinesHourly)`, `TEST(QtModels, AircraftRecordCardHourlyLease)`,
    `TEST(QtModels, ReturnTextNoRefund)`: the texts above.
  - Delete the tests of the removed functions (`settleLeases`, refunds, opening cash, the instant delivery price,
    `starting_cash`), and update `tests/test_airline.h`'s fixtures to the new column.
- [ ] **Step 2: Run them and check they fail:** `cmake --build --preset x64-debug` then `ctest --preset x64-debug`
  (compile errors first, then the new assertions).
- [ ] **Step 3: Implement** the "Produces" list in the order given: files and catalog, migration SQL, leasing,
  config and session, queries, price inputs, models, QML.
- [ ] **Step 4: Run and check everything passes:** `cmake --build --preset x64-debug && ctest --preset x64-debug`,
  then `cmake --build --preset x64-debug --target blocktime-app_qmllint` reports only ReplayBar's line. Check
  `--demo`: Add Aircraft shows "$940 per block hour", the aircraft screen has no lease month, and Fleet has no
  "Leases / month".
- [ ] **Step 5: Commit** — "The lease by the block hour: migration 16's airplane rebuild, no monthly charge, refund,
  opening cash or delivery fee (D-284, D-287, D-288)".

### Task 6: The reset — migration 16 prices every settled flight again

**Files:**
- Modify: `src/airline_db.h`, `src/airline_db.cpp`, `src/flight_settlement.h`, `src/flight_settlement.cpp`,
  `src/accepted_breakdown.h`, `src/accepted_breakdown.cpp`, `CMakeLists.txt`
- Create: `src/money_reset.h`, `src/money_reset.cpp`, `tests/money_reset_test.cpp`
- Test: `tests/airline_db_test.cpp`, `tests/money_reset_test.cpp`

**Interfaces:**
- Consumes: Task 2's pricing, Task 5's schema 16 and `airplane.hourly_lease_cents`.
- Produces:
  - `detail::Migration` gains `bool (*step)(db::Database&, std::string*) = nullptr;`, run by `applyMigration`
    after `m.sql` and before the foreign key check, inside the same transaction. If it fails, the migration fails
    and rolls back. Migration 16 becomes `Migration{16, kMigration16, true, &resetFlightMoney}`.
  - `bool postFlightLines(db::Database& db, std::int64_t flightId, std::string_view postedAt, const Preview& money,
    std::string* error);` in flight_settlement.h. It's the loop at flight_settlement.cpp:255, moved out, still
    skipping $0 lines, and settlement calls it.
  - `bool replaceAcceptedLines(db::Database& db, std::int64_t flightId, const Preview& money, std::string* error);`
    in accepted_breakdown.h. It deletes the flight's breakdown's `accepted_line` rows (their quantities cascade) and
    inserts `money`'s through `insertLines`, keeping `accepted_at` and `at_block_out`.
  - `src/money_reset.h`:
    - `Rates resetRates();` gives the milestone 18 rates as literals, equal to Task 1's defaults today but never
      reading them.
    - `bool resetFlightMoney(db::Database& db, std::string* error);` For each `flight` in `flight_id` order it
      builds a `PriceInput`:
      - `kind`; `family`, `role` and `cruiseSpeedKt` from `aircraft_type`;
      - `seatsInstalled` = SUM of `airplane_cabin.seats`; `cabins` from `flight_cabin`; `cargoLb`;
      - `distanceNm` = `distanceMeters(origin, planned destination) / 1852`;
      - `mlwLb` from `airplane_limits`; `fuelPriceCentsPer100Lb`;
      - `planBlockS` and `planRampFuelLb` from `flight_plan` when present; `fuelOnRecordLb`;
      - `leaseCentsPerHour` from `airplane.hourly_lease_cents`.

      The block time is `unixepoch(block_in_at) − unixepoch(block_out_at)`, and fuel added is
      `max(0, fuel_out_lb − fuel_on_record_lb)`. With a `flight_acceptance`, it sets `accepted =
      pricePreview(in, resetRates())`, calls `replaceAcceptedLines(flightId, accepted)`, then `settled =
      settleAccepted(accepted, blockH, fuelAdded, price)`. Without one, `in.actualBlockHours` and `in.fuelAddedLb`
      are set and `settled = pricePreview(in, resetRates())`. Then `postFlightLines(flightId, block_in_at,
      settled)`.

- [ ] **Step 1: Write the failing tests:**
  - `TEST(AirlineDb, MigrationStepRunsInTransaction)`: `applyMigration` with a test `Migration` whose step inserts a
    row and returns true commits both. A step that inserts then returns false leaves neither the SQL's change nor
    the row, and `user_version` unchanged.
  - `tests/money_reset_test.cpp` builds an airline to schema **14** with raw inserts. It has two airports on the
    equator 500 nm apart (destination longitude `500.0 * 1852.0 / 6371000.0 * 180.0 / std::numbers::pi`); types
    737-800 (airliner, 450 kt), 737-800 BBJ2 (executive, 48 seats), 777-300ER; airplanes N1 (737-800), N2 (BBJ2) and
    N3 (777-300ER, returned); and an opening cash line, a lease month with its `lease_charge`, a `lease_refund`, and
    an instant delivery with its line. It also has these flights:
    - F1, N1's delivery: fuel out 10,000 lb, on record 0.
    - F2, N1's passenger flight, accepted: economy 150 and business 12, cargo 3,000 lb, plan 6,840 s with 15,000 lb
      ramp, on record 2,000, out 15,400, block 7,200 s, fuel price 4100, with a breakdown in the old rates.
    - F3, N2's VIP flight: 20 passengers.
    - F4, N2's charter: no plan, 20 passengers, MLW 144,000 lb, block 4,500 s, fuel added 5,000 lb at 4100.
    - F5, N3's passenger flight, before it was returned.

    Then it opens the airline through `migrateAirlineDatabase`.
    - `TEST(MoneyReset, DeliveryIsBonusOnly)`: F1's ledger lines are exactly `{self_delivery_bonus: 100000}`.
    - `TEST(MoneyReset, CharterHandWorked)`: F4's lines are `charter +2500000`, `landing_fee −65000`,
      `ga_services −150000`, `atc −50000`, `catering −20000`, `pilots −62500`, `flight_attendants −28000`,
      `maintenance −37500`, `lease −75000`, `fuel −205000`, for a net of `1807000`.
    - `TEST(MoneyReset, AcceptedBreakdownRepriced)`: F2's accepted economy line has `rateDollars == 140`. Its lease
      line has rate 940 and quantity 1.9 h. Its settled lease line is `−188000`.
      `settledMoney(db, viewOf(F2)).workings` is true.
    - `TEST(MoneyReset, LedgerIsOnlyFlightLines)`: `SELECT count(*) FROM ledger_line l LEFT JOIN flight_money_line f
      USING (ledger_line_id) WHERE f.flight_id IS NULL` is 0. The balance equals the sum of each flight's
      `settled.totalCents` worked again in the test.
    - `TEST(MoneyReset, ReturnedAirplaneKeepsItsFlights)`: F5 has lines, and N3's `hourly_lease_cents == 400000`.
    - `TEST(MoneyReset, InstantDeliveryRowKept)`: the `instant_delivery` row survives, and `foreign_key_check` is
      empty.
    - `TEST(MoneyReset, FrozenLeaseRatesMatchAircraftFiles)`: a separate airline at schema 15 with one airplane per
      type in the shipped catalog (`data/aircraft/`), migrated to 16. Each airplane's `hourly_lease_cents` equals its
      type's `CatalogType::hourlyLeaseCents`, so the migration's CASE and the files agree at release.
    - `TEST(MoneyReset, DISABLED_DavesAirlineCopy)`: if `BLOCKTIME_RESET_DB` is set, it opens that file with
      `openAirlineDatabase` and prints each flight's id, route and net, and the balance. Run by hand in Step 4.
- [ ] **Step 2: Run them and check they fail:** `ctest --preset x64-debug -R "MoneyReset|AirlineDb"`.
- [ ] **Step 3: Implement** the runner's step, `postFlightLines` (settlement then calls it), `replaceAcceptedLines`
  and `money_reset.cpp`. Add `src/money_reset.cpp` to `blocktime-core` and the test to `blocktime-tests` in
  `CMakeLists.txt`.
- [ ] **Step 4: Run them and check they pass**, then check Dave's airline on a copy:
  `ctest --preset x64-debug -R "MoneyReset|AirlineDb|FlightSettlement|AcceptedBreakdown"`. Then copy
  `%LOCALAPPDATA%\BlockTime\blocktime.db` (read only, never opened in place) to the scratchpad, set
  `BLOCKTIME_RESET_DB` to the copy, and run `blocktime-tests --gtest_also_run_disabled_tests
  --gtest_filter=MoneyReset.DISABLED_DavesAirlineCopy`. Expect every flight within $5 of the table in
  `docs/money.md` step 5 and a balance of about $198,600. Put the printed figures in the progress entry. A flight
  further off is a bug to find before going on.
- [ ] **Step 5: Commit** — "Migration 16's reset: every settled flight priced again with frozen rates, accepted
  breakdowns replaced (D-288)".

### Task 7: Tests that pin the balance

**Files:**
- Create: `tests/money_balance_test.cpp`
- Modify: `CMakeLists.txt`

**Interfaces:**
- Consumes: `loadRates("config/rates.yaml")`, the shipped catalog (`data/aircraft/`), `pricePreview`.
- Produces: a helper `double net(type, cabins, mlwLb, distanceNm, fixedFuelLb, fuelLbPerNm)` in the test. The block
  time comes from `estimatedBlockHours` (no plan), fuel added is `fixed + perNm × distance` with 0 on record, the
  loads are 95% of each cabin (floored), and the lease and rates are shipped. The legs and fuel are the
  brainstorm's model:
  - 737-800: 184 economy seats, MLW 146,300, fuel 2,500 + 12/nm.
  - BBJ2 VIP: 48 seats, MLW 144,000, fuel 2,500 + 12/nm.
  - 777-300ER: 12 first, 42 business and 316 economy seats, MLW 554,000, fuel 7,000 + 38/nm.

- [ ] **Step 1: Write the tests:**
  - `TEST(MoneyBalance, Reference737Leg)`: the 737-800 at 562 nm nets between $10,000 and $17,000 (the model gives
    about $14,900).
  - `TEST(MoneyBalance, Reference777AboutTwice)`: the 777-300ER at 612 nm nets between 1.7× and 2.5× the 737-800's
    reference (the model gives 2.1×).
  - `TEST(MoneyBalance, BbjAbove737Below777)`: the BBJ2 VIP at 562 nm nets more than the 737-800 and less than the
    777-300ER.
  - `TEST(MoneyBalance, ShortLegsPayBestPerHour)` (D-216): for each of the three types, net ÷ (block hours + 1) at
    300 nm > at 1,000 nm > at 2,800 nm.
- [ ] **Step 2: Run them:** `ctest --preset x64-debug -R MoneyBalance`. They pass on Tasks 1–5's rates. If one
  fails, the shipped values disagree with docs/money.md: stop and report, and don't widen a band.
- [ ] **Step 3: Commit** — "Tests pinning the money's balance: reference legs and D-216 with the shipped rates".

### Task 8: Docs, version and the upgrade steps

**Files:**
- Modify: `docs/design.md` (§5 "Leasing" with the hourly rates in place of the monthly table, and "Negative cash"
  says a lease is refused below $0; §6 starts at $0 with no starting cash; §9 the widebody night band; §11 the Lease
  line and free deliveries; §12 the fares, VIP, charter, freighter rates and the bonus), `docs/database.md`
  (migration 16, `airplane.hourly_lease_cents`, the dropped tables, the reset, the categories, the diagram),
  `docs/fleet.md` (Add Aircraft, Return, the character sheet, `airline.yaml`'s keys), `docs/dispatch.md` (the
  board's Lease and Bonus labels), `docs/roadmap.md` (milestone 18 built), `README.md`, `CMakeLists.txt`

- [ ] **Step 1: Update the specs** above so none still describes a monthly lease, a refund, starting cash or a
  delivery fee: `grep -rn "lease_per_month\|monthly lease\|starting_cash\|Delivery fee\|refund" docs/design.md
  docs/database.md docs/fleet.md docs/dispatch.md README.md` returns only historical mentions.
- [ ] **Step 2: README upgrade steps for 0.22.0:**
  - Have no planned flight.
  - Copy the new `config\rates.yaml` over `%LOCALAPPDATA%\BlockTime\rates.yaml`.
  - Delete `starting_cash` from `airline.yaml` (left in, it's ignored).
  - On first open the airline is backed up to `blocktime.before-schema-16.db` and its money is started again from
    $0.
- [ ] **Step 3: Version** `0.22.0` in `CMakeLists.txt`.
- [ ] **Step 4: Commit** — "0.22.0: milestone 18's docs, version and upgrade steps".

### Task 9: Verification, review, release

- [ ] **Step 1: Build and test both presets:** `cmake --build --preset x64-debug && ctest --preset x64-debug`, then
  the same for `x64-release`. No warnings. `blocktime-app_qmllint` reports only ReplayBar's line.
- [ ] **Step 2: App check with `--demo`** (a scratch copy, D-226). Planning a 737-800 leg shows the Lease line
  ("1.9 h × $940" style) on the preview and the board ("LEASE"). A delivery shows only "BONUS +$1,000". Money
  starts with flight 1's bonus. The summaries of flights 9–12 show workings, not "couldn't be rebuilt".
- [ ] **Step 3: Code review:** `requesting-code-review` on the milestone's commits, then `receiving-code-review`;
  fix and commit.
- [ ] **Step 4: Progress entry** in `docs/progress.md`: what was built, Task 6's printed figures for Dave's
  airline, what's unverified (the first real flight on 0.22.0), and the next step (milestone 18b's brainstorm).
- [ ] **Step 5: Push** `main` to `origin` (D-121).

## On Dave's first flight on 0.22.0 (for the reply and the progress entry)

1. Opening BlockTime once makes `blocktime.before-schema-16.db`. Money shows about $198,600, starting with
   flight 1's $1,000 bonus.
2. Flights 9–12's summaries show each line's working. Flights 1–8 say "no working kept".
3. New Flight on a 737-800 shows a Lease line, and the board shows LEASE.
4. Settling a flight that ran longer than planned shows the Lease line's "+$X vs the dispatch report: N minutes
   longer than planned".
5. A 777 departing at night rolls loads of 60–90%.
