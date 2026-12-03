# Milestone 20 — Dashboard Redesign v1 (a spike) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a lighter Live: a live map beside a shorter header, the phase pill full width under both, odometer counters
in place of the steam gauges with the lamps in two stacks beside them, and only the readouts Dave kept.

**Architecture:** three new pieces of plain C++ with tests: the counters' wheel positions (`odometer.h`), the live
track and the route's geometry for the map (`live_track.h`), and trimmed readout lists (`inflight_readouts.cpp`). Two
Qt pieces: `OdometerWheels` (a small creatable QML type that turns a value into wheel positions) and `LiveMapModel`
(the route's dots, airports, ticks, the track in altitude bands and the airplane). `InFlightModel` gains the counters'
values and drops ALT STD from its lamps; `DashboardHeader` splits the altitude and speed off the distance line. The QML
is rearranged: `FlightHeader` loses the route line, the collapse and the pill; a new `PhaseBand` holds the pill, marker
and status lines; a new `InstrumentBand` (counters and lamps) sits at the top of both the Pre-Flight and in-flight
panels; a new `LiveMap` draws the map. Nothing collected, logged, fetched or scored changes (D-323).

**Tech Stack:** C++20 (MSVC), GoogleTest, Qt 6 / QML (Basic style), Qt Location (CARTO Dark Matter tiles, D-059).

**Spec:** `docs/dashboard-redesign.md` (approved), mockups `docs/mockups/m20-header-map.html` (the look) and
`docs/mockups/m20-counters.html` (the wheels only); D-322, D-323. Today's Live is `docs/dashboard.md`.

## Findings and Claude's calls (D-324, Proposed)

- **A restart mid-flight never resumes the flight** (D-046: the recorder interrupts it), so the design's "after a
  restart the track is read back from the log" has no case on Live. A **replay opened mid-flight** (`--at cruise`)
  sends every line from the start through the replay's bridge as a burst, samples included, so the live track builds
  itself from the samples. No `readFlownTrack` call is needed.
- **A summary shown at startup** (the flight settled before this run, `LiveFlight::settledBefore`) has no samples.
  The map then draws the stored track the page already reads for the summary (`page.summaryRuns`, banded by the
  flight's highest altitude rather than the plan's cruise: close enough for this one case).
- **The live track is thinned as it grows:** a sample is kept when it is at least `max(0.2 nm, route length / 600)`
  from the last kept point, or its band differs from the last kept point's. A 3,000 nm flight keeps about 600 points;
  `LiveMapModel` signals `trackChanged` only when a point is kept, so QML rebuilds the lines about once a minute in
  cruise, not every second. The airplane marker moves every sample on its own.
- **The route's dots** are placed every `route length / 150` along the route's great circles (`greatCirclePoints`,
  `geo.h`, from 19d), at least 2 per segment of the route; about 150 dots whatever the flight's length.
- **Ticks on the map** are short bars across the route at the share `RouteMarks` gives (`DashboardHeader::routeMarks`),
  placed with the route's bearing there. Labels: `TOC`, `STEP`, `TOD`, beside the bar on its left as you look along
  the route.
- **The counters glide in QML** (`Behavior on value`, linear, 1,000 ms, only while the panel glides as today); the
  wheel positions for each frame come from `OdometerWheels`, which does the carry rule in C++. TIME's value is whole
  minutes and its Behavior lasts 500 ms.
- **IAS, MACH and GS** are always the sample's values (IAS `indicatedAirspeedKt`, MACH `mach`, GS `groundSpeedKt`), on
  the ground too. **ALT** is `RecorderBridge::altitudeFt()` (indicated, what the altitude gauge showed). Negative
  values count as 0. A value above a counter's capacity shows the capacity (9999 kt, 999999 ft).
- **`LiveMap.qml` is its own MapView**, framed on the route; without a tile URL it shows `RouteMap` with the track's
  runs (its existing fallback). The CARTO plugin block moves from `RouteMap.qml` into `DarkMapPlugin.qml`, used by both,
  so the terms (credit line, User-Agent, cache) live in one place.
- **Code that only fed what goes stays** (D-323): `AtcCard`, the atc slots, the gauges' QML files and properties, the
  header's arc and the Pre-Flight clearance properties. Only what's on screen changes.
- **The version is 0.30.0** in the branch's first app commit (Task 1), as the design says.
- **The branch is pushed to `origin`** at the end (`git push -u origin dashboard-redesign-v1`) so the spike is backed
  up and the next session can find it; `main` is not touched.

## Global Constraints

- Work on the branch `dashboard-redesign-v1` only; never commit to `main`; no pull request (D-322).
- Display only: nothing collected, logged, fetched or scored changes; the debrief still scores checks 7 and 9 (D-323).
- Counters, in this order, left column then right: IAS 4 wheels (`0268`, last 1 white), MACH 4 with the second a fixed
  `.` (`0.78`, last 1 white), GS 4 (`0452`, last 1 white) | ALT 6 (`037000`, last 2 white), FUEL 6 (`014210`, last 3
  white), TIME 6 with the fourth a fixed `:` (`002:57` H:MM, last 1 white). Leading zeros fill every wheel. Units shown
  after the wheels: KT, (none), KT, FT, LB, H:MM.
- No value (before the first sample; TIME without a plan's endurance): blank wheels, never zeros.
- Lamps: left stack BEACON, STROBE, LANDING; right stack SEAT BELTS, APU, GEAR DN; each stack bordered `#2A3038`, 1 px,
  radius 6. ALT STD is not shown. Lamp look and flashing unchanged (D-195, D-272).
- Wheel look: about 21 × 38 px; dark wheels `#26282B` with off-white digits; white wheels `#E6E1D3` with dark digits;
  a lighter rim each side; top and bottom shading; 7 px dark gap with a carry pinion's teeth that turn only during a
  carry; set in a dark recessed slot. All in `Theme.qml`.
- Readouts, SOULS first, at most six, one row: Departure RUNWAY, ALTIMETER · Climb CRUISE, TOP OF CLIMB, TOP OF DESCENT,
  LANDING, DEST ALTIMETER (once the destination ATIS is in) · Cruise CRUISE, TOP OF DESCENT, LANDING, FUEL AT LANDING,
  ARR GATE · Arrival ALTIMETER, CONDITION, LANDING RWY, ARR GATE · Short final WIND, RUNWAY, VREF, ARR GATE · Landed
  LANDING, ARR GATE. Each keeps today's content, aside and flags (D-189). No ATC card, no FUEL REMAINING.
- Pre-Flight: the load sheet unchanged; Departure only Gate, ATIS, OAT, Altimeter; no Clearance group.
- Map: CARTO dark tiles with the credit line; framed on the whole route with a margin, reframed only when the flight
  changes or the map is resized; grey dots along the route that never move; the track in `Theme.altitudeColours`
  bands by `bandOf(alt, plan cruise or 35,000)`; airports as ~7 px `Theme.textPrimary` dots with their ICAO code; the
  airplane as the route line's marker (`Theme.arcMarkerSize` 20, `Theme.arcMarkerBorder` 3) from liftoff, gliding
  between samples, at the real position; after block in at the destination.
- Header: everything but the route line; both airport blocks top-aligned; airport names one line, elided with `…`;
  `FL370 · M.78` on its own line under the distance; the journey line where it is. No collapse; a click on the pill
  does nothing.
- The counters and lamps show from Accept to Finish Flight: at the top of the Pre-Flight panel at the gate, at the top
  of the in-flight panel from block out.
- QML only displays; every text from C++ with a test. GPL header, `import BlockTime`, `pragma ComponentBehavior:
  Bound`, `required` properties. Every colour and size in `Theme.qml`. No continuous animation beyond the 1 Hz glides
  and the wrong-lamp flash. 1920 × 1080 maximised (D-248).
- No warnings at `/W4 /permissive- /utf-8`; `x64-debug` and `x64-release` build and pass `ctest`; qmllint reports only
  ReplayBar's old info line. Dave runs the release build.
- Version **0.30.0**.

## Review Focus

1. **A carry across several wheels** (ALT 9,999 → 10,000 while gliding): every wheel from the second to the fifth
   rolls together during the last unit, none rolls before. Test in Task 1 (`Odometer.CarryRollsTheWholeChain`).
2. **TIME across an hour** (1:00 → 0:59): the minutes' tens wheel goes 0 → 5 (radix 6), never shows 6–9. Test in
   Task 1 (`Odometer.TimeTensWheelCountsToFive`).
3. **Leaving the planned route** (vectors, a shortcut): the dots stay, the airplane sits on its real position and the
   track follows it; `RouteProgress`'s share is not used for the airplane. Test in Task 3
   (`LiveMapModel.PlaneAtRealPositionOffRoute`).
4. **A flight without a SimBrief plan** (route of two points, no cruise level): dots along the great circle between the
   airports, bands against 35,000 ft, no ticks, TIME blank. Tests in Task 2 (`LiveTrack.BandsWithoutAPlan`,
   `RouteGeometry.DotsWithoutAPlan`) and Task 3 (`InFlightModel.CountersBlankWithoutEndurance`).
5. **The next flight after Finish Flight** (or an interrupted one, D-108): the track, the airplane and the ticks start
   over. Test in Task 3 (`LiveMapModel.NextFlightStartsOver`).

---

### Task 1: The counters' wheels (core)

**Files:**
- Create: `src/odometer.h`, `src/odometer.cpp`, `tests/odometer_test.cpp`
- Modify: `CMakeLists.txt` (sources, test, `project(blocktime VERSION 0.30.0 ...)`)

**Interfaces:**
- Produces:
  ```cpp
  namespace blocktime {
  enum class CounterKind { Ias, Mach, Gs, Alt, Fuel, Time };

  struct WheelState {
      char fixed = 0;         // '.' or ':' for a fixed wheel (no digits, never turns); 0 otherwise
      int radix = 10;         // digits on the wheel (6 for TIME's minutes' tens)
      double position = 0;    // 0 <= position < radix: the digit showing, with the fraction rolled to the next
      bool white = false;     // a cream wheel
      bool carrying = false;  // this wheel is rolling because of a carry: its pinion turns
  };

  // The wheels left to right for `value` in the counter's unit (kt; Mach × 100; ft; lb; minutes). Negative counts as
  // 0; above capacity shows capacity. Digit wheel k (0 = rightmost) with place value P (the product of the radices to
  // its right): digit = floor(v / P) mod radix, carry = max(0, (v mod P) - (P - 1)), position = digit + carry.
  std::vector<WheelState> counterWheels(CounterKind kind, double value);
  }
  ```

- [ ] **Step 1: Write the failing tests** (`tests/odometer_test.cpp`)
  - `Odometer.Layouts`: wheel counts and fixed wheels: Ias 4, Mach 4 with `[1].fixed == '.'`, Gs 4, Alt 6, Fuel 6,
    Time 6 with `[3].fixed == ':'`; white wheels: Ias/Mach/Gs last 1, Alt last 2, Fuel last 3, Time last 1; Time's
    `[4].radix == 6`.
  - `Odometer.RestsOnDigits`: `counterWheels(Ias, 268)` positions `{0, 2, 6, 8}`, none carrying.
  - `Odometer.LastWheelTurnsWithTheValue`: `Ias, 268.25` → last position 8.25, the others 0, 2, 6.
  - `Odometer.CarryRollsTheWholeChain`: `Alt, 9999.5` → positions `{0, 0.5, 9.5, 9.5, 9.5, 9.5}` with wheels 1–4
    `carrying`; `Alt, 9998.5` → `{0, 0, 9, 9, 9, 8.5}`, none carrying.
  - `Odometer.MachFromHundredths`: `Mach, 78` → digit wheels `{0, 7, 8}` around the fixed `.`.
  - `Odometer.TimeTensWheelCountsToFive`: `Time, 177` (2:57) → digits `0 0 2 : 5 7`; `Time, 59.5` → the tens wheel at
    5.5 of radix 6 and the hour wheel at 0.5, both carrying.
  - `Odometer.ClampsBelowZeroAndAboveCapacity`: `Alt, -11` → all 0; `Ias, 12000` → `{9, 9, 9, 9}`.
- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R Odometer`
  Expected: build error, `counterWheels` undeclared.
- [ ] **Step 3: Implement `counterWheels`** with the formula in the comment; one table of layouts per kind. Set the
  version to 0.30.0.
- [ ] **Step 4: Run them and see them pass, then the whole suite**

  Run: `ctest --preset x64-debug`
  Expected: all tests pass.
- [ ] **Step 5: Commit**

  ```powershell
  git add src/odometer.h src/odometer.cpp tests/odometer_test.cpp CMakeLists.txt
  git commit -m "Odometer wheels for the redesigned Live, 0.30.0 (spike, D-322)"
  ```

### Task 2: The live track, the route's geometry and the trimmed readouts (core)

**Files:**
- Create: `src/live_track.h`, `src/live_track.cpp`, `tests/live_track_test.cpp`
- Modify: `src/inflight_readouts.h`, `src/inflight_readouts.cpp`, `tests/inflight_readouts_test.cpp`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `greatCirclePoints`, `distanceMeters` (`geo.h`); `bandOf`, `AltitudeBand`, `TrackRun` (`track_bands.h`);
  `RoutePoint` (`simbrief.h`).
- Produces:
  ```cpp
  namespace blocktime {
  // The route's length in nm along its great circles; 0 with fewer than two points.
  double routeLengthNm(const std::vector<RoutePoint>& route);
  // Dots every routeLengthNm / count along the route, the ends included, at least 2 per segment.
  std::vector<RoutePoint> routeDots(const std::vector<RoutePoint>& route, int count = 150);
  struct RoutePlace { double lat = 0, lon = 0, bearingDeg = 0; };
  // The point at `share` (0..1, clamped) of the route's length, with the route's true bearing there.
  RoutePlace placeAtShare(const std::vector<RoutePoint>& route, double share);

  class LiveTrack {
  public:
      // A new flight: the band top is cruiseFt (35,000 when 0 or less); spacingNm = max(0.2, routeNm / 600).
      void reset(int cruiseFt, double routeNm);
      // Keeps the point when it's spacingNm or more from the last kept one, or its band differs; the first is always
      // kept. Returns true when kept. Negative altitudes count as the ground.
      bool add(double lat, double lon, double altFt);
      const std::vector<TrackRun>& runs() const;  // each run after the first starts with the last point of the one before
  };
  }
  ```
  `inFlightReadouts` keeps its signature; the lists change to Global Constraints' (no FUEL REMAINING). `emergency()`
  becomes SOULS alone.

- [ ] **Step 1: Write the failing tests**
  - `live_track_test.cpp`:
    - `RouteGeometry.Length`: KSAN (32.73, −117.19) → KSJC (37.36, −121.93) is within 1 nm of
      `distanceMeters(...) / 1852`.
    - `RouteGeometry.DotsWithoutAPlan`: the two airports, `count` 150 → 151 points ±2, first and last the airports,
      neighbours within 10% of the same spacing.
    - `RouteGeometry.DotsKeepShortSegments`: a route whose middle segment is 1 nm still gets 2 dots on it.
    - `RouteGeometry.PlaceAtShare`: share 0 → the origin, 1 → the destination, 0.5 on a two-point route → the great
      circle's midpoint within 0.5 nm; KSAN → KSJC's bearing at 0 is within 2° of 322°.
    - `LiveTrack.KeepsBySpacing`: `reset(37000, 300)` (spacing 0.5 nm); points 0.1 nm apart at FL370 → every fifth
      kept; `add` returns true only for those.
    - `LiveTrack.BandChangeAlwaysKept`: two points 0.01 nm apart at 3,000 and 4,000 ft of a 37,000 ft top (Low → Low)
      → second dropped; then one at 15,000 ft (Middle) 0.01 nm on → kept, a new run starting with the previous point.
    - `LiveTrack.BandsWithoutAPlan`: `reset(0, 300)`; 30,000 ft is `Cruise` (≥ 80% of 35,000), −20 ft is `Ground`.
  - `inflight_readouts_test.cpp`: replace `SoulsAndFuelFirstInEveryPhase` with `SoulsFirstInEveryPhase` (out[0] is
    `souls()`, no title "FUEL REMAINING" anywhere, `size() <= 6` in every phase); change `Departure`, `Cruise`,
    `CruiseBeforeDestAtis`, `Arrival`, `ArrivalBeforeAtcUsesThePlan`, `ShortFinal`, `Landed` to the titles in Global
    Constraints, keeping their value, tag and flag assertions for the readouts that stay. `Climb`,
    `ClimbShowsDestAltimeterOnceIn` and the prediction tests keep their lists minus FUEL REMAINING.
- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "RouteGeometry|LiveTrack|InFlightReadouts"`
  Expected: build error for the new names; the readout tests fail on titles.
- [ ] **Step 3: Implement** `live_track.cpp` and the new lists in `inflight_readouts.cpp` (drop the readouts that go;
  leave helpers that other phases still use; remove helpers left with no caller).
- [ ] **Step 4: Run the whole suite**

  Run: `ctest --preset x64-debug`
  Expected: all pass.
- [ ] **Step 5: Commit**

  ```powershell
  git add src/live_track.h src/live_track.cpp src/inflight_readouts.h src/inflight_readouts.cpp tests/live_track_test.cpp tests/inflight_readouts_test.cpp CMakeLists.txt
  git commit -m "Live track and route geometry for the map; only the readouts Dave kept (spike, D-322)"
  ```

### Task 3: The models: counters, lamps, the header's lines and LiveMapModel (Qt)

**Files:**
- Create: `src/odometer_wheels.h`, `src/odometer_wheels.cpp`, `src/live_map_model.h`, `src/live_map_model.cpp`
- Modify: `src/inflight_model.h`, `src/inflight_model.cpp`, `src/dashboard_header.h`, `src/dashboard_header.cpp`,
  `src/app_main.cpp` and `src/replay_session.cpp` (build a `LiveMapModel` per bridge, pass it to QML as an initial
  property `liveMap`), `CMakeLists.txt`
- Test: `tests/qt_models_test.cpp`

**Interfaces:**
- Consumes: Task 1's `counterWheels`; Task 2's `LiveTrack`, `routeDots`, `placeAtShare`, `routeLengthNm`;
  `DashboardHeader::routeMarks()`; `LiveFlight` (`flight()->route`, `plan->cruiseAltitudeFt`, `airborne()`,
  `blockIn()`, `generation()`, `settledBefore()`).
- Produces:
  ```cpp
  class OdometerWheels : public QObject {  // QML_ELEMENT, creatable
      Q_PROPERTY(QString kind ...)    // "ias", "mach", "gs", "alt", "fuel", "time"
      Q_PROPERTY(double value ...)    // set every frame by the QML glide
      Q_PROPERTY(QVariantList wheels READ wheels NOTIFY wheelsChanged)  // [{fixed, radix, position, white, carrying}]
  };

  // InFlightModel, new (NOTIFY changed):
  Q_PROPERTY(bool hasValues ...)       // the bridge has a sample
  Q_PROPERTY(double iasKt ...) Q_PROPERTY(double gsKt ...)
  Q_PROPERTY(double machHundredths ...)  // sample mach × 100
  Q_PROPERTY(int enduranceMin ...)     // fuelRemainingMinutes(fuel, plan); -1 = none
  // lamps: 6 entries, left stack then right: BEACON, STROBE, LANDING, SEAT BELTS, APU, GEAR DN (no ALT STD)

  // DashboardHeader: distanceText loses " · FL370 · M.78"; new
  Q_PROPERTY(QString altitudeSpeedText ...)  // "FL370 · M.78" from liftoff to touchdown, else ""

  class LiveMapModel : public QObject {  // QML_ELEMENT, uncreatable
  public:
      LiveMapModel(RecorderBridge& bridge, DashboardHeader& header, QObject* parent = nullptr);
      Q_PROPERTY(QVariantList routeDots ... NOTIFY flightChanged)  // QGeoCoordinate
      Q_PROPERTY(QVariantList fitPath ... NOTIFY flightChanged)    // the route's points: what the map frames
      Q_PROPERTY(QVariantList airports ... NOTIFY flightChanged)   // [{code, coordinate}] origin, destination
      Q_PROPERTY(QVariantList runs ... NOTIFY trackChanged)        // [{band: "ground"|"low"|"middle"|"cruise", path}]
      Q_PROPERTY(QVariantList ticks ... NOTIFY ticksChanged)       // [{label, coordinate, bearing, reached}]
      Q_PROPERTY(bool planeVisible ... NOTIFY planeChanged)        // from liftoff; after block in, at the destination
      Q_PROPERTY(QGeoCoordinate plane ... NOTIFY planeChanged)
  };
  ```
  `LiveMapModel` resets on a new `LiveFlight` generation and on `flight_interrupted`; adds samples from block out to
  block in; at block in the plane goes to the destination and stays visible.

- [ ] **Step 1: Write the failing tests** (`qt_models_test.cpp`, using the existing header and in-flight rigs)
  - `OdometerWheels.FollowsTheValue`: kind "alt", value 9999.5 → 6 wheels, `wheels[4].position == 9.5`,
    `wheels[1].carrying`; setting the value emits `wheelsChanged`.
  - `InFlightModel.CountersFromTheSample`: a sample with IAS 268, GS 452, Mach 0.78, fuel 14,210 → `iasKt` 268,
    `gsKt` 452, `machHundredths` 78, `fuelLb` 14210, `hasValues` true; with the KSAN–KSJC plan `enduranceMin` matches
    `fuelRemainingMinutes`.
  - `InFlightModel.CountersBlankWithoutEndurance`: no plan endurance → `enduranceMin == -1`; before any sample
    `hasValues` false.
  - `InFlightModel.SixLampsNoAltStd`: `lamps` has 6 names in the order above.
  - Update the existing lamp test(s) that assume 7 lamps or ALT STD's place.
  - `DashboardHeader.DistanceLineAltitudeAndSpeed` (changed): `distanceText` "127 NM flown · 103 NM to go" and
    `altitudeSpeedText` "FL350 · M.74" in cruise; "" for `altitudeSpeedText` before liftoff and after touchdown.
  - `LiveMapModel.RouteFromThePlan`: the KSAN–KSJC planned view → `airports` codes `KSAN`, `KSJC`; `fitPath` equals the
    route; `routeDots` count 151 ± 2; `planeVisible` false at the gate.
  - `LiveMapModel.TrackAndPlane`: block out, liftoff, samples along the route at FL370 → `runs` non-empty with the
    last band "cruise"; `plane` equals the last sample's position; `trackChanged` fires fewer times than samples.
  - `LiveMapModel.PlaneAtRealPositionOffRoute`: a sample 20 nm left of the route → `plane` is that position, not on the
    route.
  - `LiveMapModel.TicksFromTheMarks`: the plan's TOC and TOD → two ticks labelled `TOC`, `TOD`, `reached` false; after
    the `cruise` phase, TOC `reached` true.
  - `LiveMapModel.NextFlightStartsOver`: after block in, a new planned flight → `runs` empty, `planeVisible` false,
    ticks from the new plan; the same after `flight_interrupted`.
- [ ] **Step 2: Run them and see them fail**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug -R "OdometerWheels|InFlightModel|DashboardHeader|LiveMapModel|QtModels"`
  Expected: build errors for the new names.
- [ ] **Step 3: Implement** the properties and `LiveMapModel`; wire it in `app_main.cpp` and the replay window as
  `liveMap`. ALT STD stays in `LampBoard` (the debrief and tests use it); `InFlightModel` just doesn't list it.
- [ ] **Step 4: Run the whole suite**

  Run: `ctest --preset x64-debug`
  Expected: all pass.
- [ ] **Step 5: Commit**

  ```powershell
  git add src/odometer_wheels.* src/live_map_model.* src/inflight_model.* src/dashboard_header.* src/app_main.cpp src/replay_session.cpp tests/qt_models_test.cpp CMakeLists.txt
  git commit -m "Models for the redesigned Live: counters, six lamps, the map (spike, D-322, D-323)"
  ```

### Task 4: The counters and lamps on screen (QML)

**Files:**
- Create: `qml/Odometer.qml` (one counter: label, slot, wheels, unit), `qml/LampStack.qml` (three lamps in the bordered
  box), `qml/InstrumentBand.qml` (lamps | IAS/MACH/GS | ALT/FUEL/TIME | lamps)
- Modify: `qml/InFlightPanel.qml` (the band replaces the lamp strip and the gauges; the ATC card goes; readouts one
  row of six), `qml/PreFlightPanel.qml` (the band on top; Departure only Gate, ATIS, OAT, Altimeter; no Clearance),
  `qml/YourFlightPage.qml` (passes `inflight` to the Pre-Flight panel), `qml/Theme.qml`, `CMakeLists.txt` (QML files)

**Interfaces:**
- Consumes: Task 3's `OdometerWheels`, `InFlightModel` counter properties and six lamps.
- Produces: `InstrumentBand { required property InFlightModel model; required property bool glide }`.

- [ ] **Step 1: Build the components.** Each wheel is a clipped item holding one column of its digits (0 … radix−1, then
  0 again) drawn once; only its `y` follows `position`. `Odometer` animates `value` with `Behavior on value
  { enabled: glide; NumberAnimation { duration: Theme.counterGlideMs /* 1000 */; easing.type: Easing.Linear } }`
  (TIME: `Theme.counterMinuteRollMs`, 500) and shows blank wheels while `blank`. Theme gets the sizes and colours from
  Global Constraints (`counterWheelWidth` 21, `counterWheelHeight` 38, `counterGap` 7, `counterWheelDark` `#26282B`,
  `counterWheelWhite` `#E6E1D3`, `lampStackBorder` `#2A3038`, `lampStackRadius` 6) and `readoutColumns` 6.
- [ ] **Step 2: Build and lint**

  Run: `cmake --build --preset x64-debug; cmake --build --preset x64-debug --target blocktime-app_qmllint`
  Expected: no warnings; qmllint only ReplayBar's info line.
- [ ] **Step 3: Check by eye** with the debug build: `BlockTime.exe --demo --grab <png>` and
  `BlockTime.exe --replay last --at cruise --grab <png>`, then `--at descent`, `--at block_in`, and an `--at H:MM`
  before block out (the gate). Expected: the band centred with lamps beside the counter rows, wheels on whole digits
  in a still grab, white wheels on the right, units after the wheels, one row of readouts per Global Constraints, the
  Pre-Flight groups under the band at the gate.
- [ ] **Step 4: Watch the glide** with `--replay last --speed 1` (debug, hot reload): wheels roll once a second and stop
  between samples; ALT's carries roll the chain together; TIME rolls once a minute.
- [ ] **Step 5: Commit**

  ```powershell
  git add qml/Odometer.qml qml/LampStack.qml qml/InstrumentBand.qml qml/InFlightPanel.qml qml/PreFlightPanel.qml qml/YourFlightPage.qml qml/Theme.qml CMakeLists.txt
  git commit -m "Odometer counters and lamp stacks replace the gauges; fewer readouts (spike, D-322)"
  ```

### Task 5: The header, the pill and the live map (QML)

**Files:**
- Create: `qml/PhaseBand.qml` (the pill, its marker, the status lines and the checklist, moved out of `FlightHeader`),
  `qml/LiveMap.qml`, `qml/DarkMapPlugin.qml` (the CARTO plugin block from `RouteMap.qml`)
- Modify: `qml/FlightHeader.qml` (no route line, no collapse or QSettings, no pill; airport blocks top-aligned, names
  elided; `altitudeSpeedText` on its own line), `qml/RouteMap.qml` (uses `DarkMapPlugin`), `qml/YourFlightPage.qml`
  (a top row of header and map, half the width each, the map as tall as the header; `PhaseBand` full width under it),
  `qml/ReplayWindow.qml` (passes `liveMap`), `qml/Main.qml` (the `liveMap` initial property), `qml/Theme.qml`,
  `CMakeLists.txt`

**Interfaces:**
- Consumes: Task 3's `LiveMapModel` and `DashboardHeader::altitudeSpeedText`; `page.summaryRuns` (existing).
- Produces: `LiveMap { required property LiveMapModel model; property var fallbackRuns; required property string
  tileUrl; required property string cacheDir; required property string userAgent; property bool glide }`.

- [ ] **Step 1: Build `LiveMap`.** Framed on `model.fitPath` with a margin when `fitPath` changes or the map is resized,
  never otherwise; no pan or zoom by the mouse. Layers bottom to top: route dots (`MapItemView`), the runs
  (`MapPolyline` per run in `Theme.altitudeColours[band]`; `fallbackRuns` when `model.runs` is empty), ticks, airport
  dots with codes, the airplane (`MapQuickItem`, its coordinate gliding with `CoordinateAnimation` over 1,000 ms while
  `glide`). The credit line stays. Without a tile URL: `RouteMap` with `runs` (the existing fallback).
- [ ] **Step 2: Rearrange the page and header** as Files says. The journey line stays under the cities.
- [ ] **Step 3: Build and lint**

  Run: `cmake --build --preset x64-debug; cmake --build --preset x64-debug --target blocktime-app_qmllint`
  Expected: no warnings; qmllint only ReplayBar's info line.
- [ ] **Step 4: Check by eye** (debug, grabs as in Task 4): the gate (dots, airports, no airplane, ticks white), cruise
  (coloured track to the airplane, TOC green), descent, block in (whole track, airplane at the destination), and the
  summary after Finish Flight (map still on top). Compare with `docs/mockups/m20-header-map.html`. Also one replay of a
  flight with vectors off the route (the dots stay, the track leaves them) and `--demo` with the CARTO key removed from
  the dev settings (the fallback).
- [ ] **Step 5: Commit**

  ```powershell
  git add qml/PhaseBand.qml qml/LiveMap.qml qml/DarkMapPlugin.qml qml/FlightHeader.qml qml/RouteMap.qml qml/YourFlightPage.qml qml/ReplayWindow.qml qml/Main.qml qml/Theme.qml CMakeLists.txt
  git commit -m "A live map beside a shorter header; the pill full width (spike, D-322)"
  ```

### Task 6: Release check, docs and push the branch

**Files:**
- Modify: `docs/decisions.md` (D-324 with the calls above and any made while building, Proposed), `docs/progress.md`,
  `README.md` (only if a step changed). `docs/dashboard.md` and `docs/dashboard-redesign.md` stay as they are until
  Dave keeps the spike (D-322).

- [ ] **Step 1: Build both presets and run the tests**

  Run: `cmake --build --preset x64-debug; ctest --preset x64-debug; cmake --build --preset x64-release; ctest --preset x64-release`
  Expected: no warnings; every test passes in both.
- [ ] **Step 2: Release grabs**, by eye: `--demo`, and `--replay last` at the gate, `cruise`, `block_in`. Check the
  release build's memory in Task Manager during a `--speed 1` replay in cruise stays under 100 MB more than `main`'s
  0.29.0 on the same replay, and CPU near today's.
- [ ] **Step 3: Docs.** Progress entry with "On your next flight you should see" (numbered) and how to switch back
  (`git switch main`, rebuild release); D-324 (Proposed). No code review while it's a spike (D-322).
- [ ] **Step 4: Commit and push the branch**

  ```powershell
  git add -A
  git commit -m "0.30.0 spike: dashboard redesign v1 built on its branch (D-322, D-323, D-324)"
  git push -u origin dashboard-redesign-v1
  ```
