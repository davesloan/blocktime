# MSFS 2020 behaviour observed in our own tests

These facts come from BlockTime Recorder logs. Each entry says when and with what it was seen. Add new
observations at the top.

## 2026-12-05: facility data answers at the main menu (Size Test spike, branch `size-test`)

Dave ran the Size Test screen with MSFS sitting at its main menu, no flight loaded: `SimConnect_RequestFacilityData`
for an airport's `TAXI_PARKING` (TYPE, NAME, NUMBER, RADIUS, …) came back in full, and the 777 lists looked right to
him. So an airport's parking can be read while planning, before any flight is loaded (D-342, roadmap milestone 26).

## Unverified until the first flight on 0.21.0: the wind in telemetry (D-267)

BlockTime 0.21.0 adds `AMBIENT WIND DIRECTION` (degrees, true) and `AMBIENT WIND VELOCITY` (knots) to the 1 Hz
telemetry request, logged as `wind_dir_deg` and `wind_kt`. The touchdown's fast definition already read both (its
`wind_dir_deg` / `wind_kt` look right on the logged touchdowns), so the units are expected to match. Check on the first
flight that the telemetry values move with the weather and agree with the touchdown line, then replace this entry.

## 2026-11-29: runway thresholds read, ENABLE is always 0 (0.20.0, D-262, D-266)

Seen on the first flights on 0.20.0 (KSAN → MMSD, KMEM → KTPA, KTPA → MMUN). The `DEF_THRESHOLDS` request in
`sim_connection.cpp` works as assumed: the child syntax `OPEN PRIMARY_THRESHOLD` … `CLOSE PRIMARY_THRESHOLD` is
accepted, and each PAVEMENT record arrives as its own `SIMCONNECT_FACILITY_DATA_PAVEMENT` message after its runway's.

- **`ENABLE` reads 0 on every PAVEMENT record** of all 8 airports logged, including runway ends that are displaced:
  KSAN 27 has `length_m` 551 (the diagram's 1,808 ft) and KSAN 9 has 311, both with `enable` 0.
- **`LENGTH` is right** where checked against the airport diagram, and 0 where there's no displaced threshold.
- So BlockTime uses `LENGTH` alone and ignores `ENABLE` (D-266). The runway's own `LENGTH` includes the displaced part
  (SDK).

## 2026-11-25: PMDG 737-800 BBJ2 N814SX, KSAN → KSJC, milestone 10 sim test (recorder 0.11.0)

- **`GEAR TOTAL PCT EXTENDED` with the "percent" unit reads 0 to 1** (1.0 = down and locked; the probe flights logged
  0.36, 0.63, 0.90… in transit), not 0 to 100. BlockTime 0.11.0 wanted 99.5 or more, so `gear_down` was false the
  whole flight and the stable approach was missed with the gear down. Fixed: down is ≥ 0.995, epsilon 0.01.
- **`PLANE PITCH DEGREES` is negative nose up**, as the SDK documents: a 100 fpm, 1.11 G touchdown logged
  `sim_pitch_deg` -1.9.
- **PMDG's broadcast sends its first block only when a value changes.** On the 777, BlockTime started at 20:40:32 and
  the first PMDG data came at 20:40:59 when Dave switched the landing lights; until then `cockpit` said `pmdg: false`.
  In a normal flow the before-start switches send it long before pushback, and the block-out snapshot records the
  state.
- The cockpit lines followed every switch Dave tapped in the form, 3–4 s before each tap: the landing lights (on/off),
  the seat belt selector (OFF, AUTO, ON) on both families, VREF and landing flaps when entered (129 kt, 40), the
  autopilot. Dave's hardware switch moves the landing and turnoff lights together, so the "turnoff only" step read
  landing lights on; with the switches moved separately the turnoff lights aren't part of `landing_lights`.

## 2026-11-25: PMDG 777-300ER N916SX at KLAS, loaded onto a runway (recorder 0.11.0)

- **The sim put the 777 on a runway instead of the gate Dave chose**, with the engines already running and 179,270 lb of
  fuel (the plan had about 33,900). It's a sim fault on loading, seen once.
- Dave set and released the parking brake and the airplane rolled at 2–13 kt. After 13.5 m that met the block-out rule
  (a release followed by 10 m of movement), and the airplane, airport and fuel all matched the planned flight, so
  BlockTime opened it with no parking spot (`parking: ""`). GSX's warp to a gate then showed as two position jumps
  (about 400 m and 2 km) during Taxi out.
- **Recovery:** close BlockTime (the open flight is logged as interrupted and discarded, the planned flight stays),
  set the fuel to the plan, restart BlockTime at the gate. Flown with that fuel, settling would have charged for
  about 159,000 lb added.
- **No guard for it (D-170):** refusing a block out away from a parking spot would catch this, but Dave rates it too
  rare.

## 2026-11-24: PMDG 737-800 BBJ2 N814SX, KSFO → KLAS → KSAN (recorder 0.10.0)

- **Both flap SimVars follow the PMDG 737 lever.** `FLAPS HANDLE INDEX` steps 0, 1, 2, 3, 4 with the detents (it
  reads the position the lever passes through, so a quick 1 → 5 shows 2 and 3 for a second each).
  `TRAILING EDGE FLAPS LEFT PERCENT` follows the surface: it climbs about 1.4 % a second after flaps 1 and stops at
  22.2 % for flaps 1. One stray 0.43 % sample came 7 s before the lever moved. BlockTime's "flaps out" (above 1 %)
  fired within 1-3 s of the lever both legs.
- **3,000 ft AGL is reached early over mountains.** On the KLAS arrival from the south-west, the ridge put the BBJ2 at
  2,809 ft AGL at 8,076 ft MSL, 16 nm from the field, so Approach started on AGL 82 s before flaps 1.
- **`AIRSPEED MACH`** passed 0.700 at FL229 in the 737's 307 kt climb.
- MSFS's KSAN parking data lists a ramp (Parking 70) that the scenery shows as a construction zone.

## 2026-11-24: PMDG 777-300ER N916SX, KSAN → KSLC with a go-around (recorder 0.8.0)

- **The level detector reads indicated altitude, and the 777 captures a level slowly:** the last 100 ft to FL370 took
  about 30 s at 100–200 fpm. That made the cruise read FL369 until D-133. True altitude (`alt_ft`) sat about 300 ft
  above indicated at FL370 and about 170 ft below it at 8,000 ft at KSLC.
- **Altimeter (D-123), 777 side:**
  - `KOHLSMAN SETTING MB:1` and `:2` followed the baro knob: 1021.7 at KSAN (A30.17), 1028.1 at KSLC (A30.36).
  - `:1` and `:2` were always equal. The 777 has one setting: only the captain's display shows it, and the first
    officer's knob changes the captain's number (Dave). The PMDG 737 also locks both knobs to one value (Dave).
  - **`KOHLSMAN SETTING STD:1/2` stayed 0 all flight.** At the transition altitude the millibars went to 1013.2
    instead. On the 777, "STD" shows as 1013.2 with the STD flag off.
- **The touchdown names were all accepted:** `G FORCE` gave 1.14 g at −172 fpm. `PLANE HEADING DEGREES TRUE` is in
  telemetry. The only `simconnect_exception` was the known `UNRECOGNIZED_ID` on the connect snapshot (ignored).
- **The go-around below 300 ft logged no touchdown.** The one touchdown was the landing on 16R.
- **The 777 matched by folder** `pmdg 777-300er` at block out (D-112), and block out came on the brake release.
- **No `probe_pmdg_777` lines at all:** `777_Options.ini` has no `[SDK]` section, so the 777 doesn't broadcast its
  data (`probe-flight.md`).

## 2026-11-23: PMDG 737-800 BBJ2, KBFI → KPDX → KSFO, probe flights (recorder 0.7.0)

The full results are in `probe-flight.md`. The SimVar quirks:
- **On the PMDG 737, `CABIN SEATBELTS ALERT SWITCH` and `APU SWITCH` never move.** Use the PMDG data
  (`COMM_FastenBeltsSelector`, `APU_Selector`) instead.
- **`LIGHT NAV` is 1 whenever the aircraft has power**, whatever the position switch is set to.
- **`LIGHT TAXI` is on with the taxi light or the runway turnoff lights.**
- **`GEAR HANDLE POSITION` reads 0 while the sim is paused** (the Escape menu), with the gear down. It's back to 1 on
  unpause.
- **The ground roll matches the sim's runway data closely:** within 1° of the runway heading and 5 m of the
  centreline, on all four takeoffs and landings.
- **Matching at block out (D-088, D-112):**
  - The BBJ2 loads from folder `pmdg 737-800bbj2` and the Soxxly 737-800 from `pmdg 737-800`.
  - The release in the Soxxly was refused as `wrong_aircraft_type`.
  - The BBJ2 matched at KBFI, KPDX and KSFO.

## 2026-11-22: PMDG 737-800 at KSAN, Qt UI test 1 app (recorder 0.3.0)

### Scenery-loading freezes (D-058)
- **MSFS froze for 51 s** on the climb out of KSAN runway 9, 57 s after liftoff at about 2,500 ft and 210 kt
  (last sample 21:34:01.9Z, next 21:34:53.6Z). The recorder logged `sim_unresponsive` at 30 s and
  `sim_responsive` (`silent_s` 51) when it came back.
- **Sim time stops too.** Across the gap the aircraft moved about 120 m and 15 ft, about one second of flight. The
  flight carries on from where it stopped; nothing jumps.
- **It isn't a pause.** No `paused` or `sim_stopped` event: to SimConnect it is just a very long frame.
- Dave sees this on most KSAN departures, on runway 27 too, once the aircraft gets near land. He puts it down to
  scenery loading. It always recovers.
- **Seen again on the next KSAN flight** (2026-11-23, Qt UI test 2): 50 s silent from 00:44:35Z, about 6 minutes
  after block out. Logged the same way, with no effect on the flight.

## 2026-11-22: PMDG 737-800 at KOAK, recorder 0.3.0

### Leaving a flight (D-047)
- Both exits to the main menu went Escape menu (flag `8`) → `full` (flag `1`) → `sim_stopped` about 1.3 s after
  the `full` flag. Each interrupted the open flight with reason `sim_stopped`.
- `Sim` state flaps on the way out: `sim_stopped`, `sim_running` about 1 s later, then `sim_stopped` again about
  1.5 s after that. Only the first stop interrupts; the later ones find no flight open.
- The Escape menu (flag `8`, 3 s) and active pause (flag `4`, 5 s) mid-flight logged no `sim_stopped`.
- A flight restart from the Escape menu before any flight was open showed `sim_stopped` → `sim_running` about
  4 s apart, as in the 0.1.1 test.

### Recorder killed mid-flight (D-048)
- `taskkill /F` left the last line a normal telemetry line (no torn line). The restarted recorder logged
  `recorder_started`, then `flight_interrupted` (`recorder_crash`) 25 ms later, before `sim_connected`.
- A second recorder started while one was running wrote nothing to the log (the single-instance check is before
  the log is opened).
- The brake was set when the recorder restarted, so its first sample set a "set" baseline, and the next release
  plus 11 m of taxi opened a new flight (the D-048 gap).

### Other
- `UNRECOGNIZED_ID` (index 3) on the first snapshot right after connecting, again. Ignored, as
  before.

## 2026-11-22: PMDG 737-800 and 777-300ER at KOAK, recorder 0.2.0

### Block detection
- **737 push with GSX:** the push release was confirmed by 10 m of movement 11 s after the release. On the 777 it
  took 15 s.
- **GSX refuelling** raised the 737's fuel from 8,934 lb (at the first brake set) to 15,762 lb before the push.
  This is why block-out fuel is read at the release, not at load or at the first set.
- **Shutdown is quick:** on the 737 the last engine read `false` 2 s after the gate brake set.
- **Brake set within 1 s of a release** (after shutdown at the gate) shows up as two separate samples. A
  release/set pair faster than the 1 s sample period could still be missed.

### 777-300ER engines
- `GENERAL ENG COMBUSTION:n` works on the PMDG 777. Engine 2 started first. On shutdown engine 2 stopped first,
  then engine 1.

### APU fuel burn isn't in fuel flow
- `fuel_flow_pph` is the sum of `ENG FUEL FLOW PPH:n`, so it covers the engines only. On the 777 with the engines
  off and the APU running, fuel flow decayed to about 0 while `FUEL TOTAL QUANTITY WEIGHT` kept dropping about
  4 lb/min (about 230 lb/h). Dave saw the same on the 737.
- **For fuel burn, use the change in tank totals, never fuel flow added up over time.** Block fuel (out − in)
  already includes APU burn, as it does in real operations.

### Force-terminating MSFS
- Killing MSFS (Dave force-terminated it during a flight) logs `sim_stopped`, then the process is gone about 5 s
  later with no SimConnect QUIT. The recorder logs `sim_process_gone`, as designed. A normal quit from the main
  menu sends QUIT (`sim_quit`, seen in the 0.1.1 test).
- Because `sim_stopped` comes first, from 0.3.0 (D-047) an open flight is interrupted with reason `sim_stopped` when
  MSFS is killed, before the session is lost.

## 2026-11-22: PMDG 737-800 and 777-300ER at KSAN, recorder 0.1.1

### Pause_EX1 flags
These values match the list in the SimConnect SDK docs.
- `1`: main menu and loading screens.
- `8`: Escape menu. It also shows for a few seconds right after Ready to Fly is clicked.
- `4`: active pause.
- The flags can change without an unpause in between, e.g. `8` → `1` when exiting to the main menu from the
  Escape menu.

### Main menu
- Long stays at the main menu (22 and 32 minutes) produced no disconnects and no heartbeat warnings. Only
  loading screens go silent (30–55 s).

### PMDG fuel restore is tied to Ready to Fly, not to time since load
- **737:** fuel went 23,031 → 9,001 lb about 5 s after Ready to Fly (49 s after load). This confirms PMDG restores
  the last FMC fuel (9,000 lb) the next time it loads.
- **777-300ER:** the default 179,275 lb became the saved 34,552 lb about 10 s after Ready to Fly, on the load where
  PMDG came up properly.
- **When PMDG fails to load** (no tablet, the aircraft can't be used), fuel stays at the default value. A fuel
  reading taken before PMDG finishes loading is meaningless.

### Engines (`GENERAL ENG COMBUSTION:n`)
- **737:** works on PMDG. Engine 2 started first (`[false,true]`, then `[true,true]`), and shutdown went back to
  `[false,false]`.
  - `fuel_flow_pph` is the sum for all engines, about 952 pph per engine at idle.
  - After combustion stops, flow decays to 0 over about 50 s. Use `eng_running` for "engine off", not fuel flow.
- **777:** both engines started (about 3,200 pph each at idle). Shutdown wasn't tested (exited with engines
  running).

### PMDG 777-300ER parking brake
- `BRAKE PARKING POSITION` was false at load and showed the single set Dave made. A release on the 777 hasn't
  been seen yet.

### Escape → Reload
- Reloading the flight from the Escape menu shows up as `sim_stopped` → `sim_running` about 2 s apart, with no
  trip to the main menu and no 0/0 position. Whether it fires `AircraftLoaded` or `FlightLoaded` is still to be
  checked.

### Ground AGL by aircraft
- 737: about 8.1 ft once flying (15.5 ft before Ready to Fly). 777-300ER: about 13.8 ft.

## 2026-11-22: PMDG 737-800 at KSAN, recorder 0.1.0

### Connecting and loading
- **The connection is accepted long before MSFS answers.** While MSFS is starting, `SimConnect_Open` succeeds, but
  the OPEN reply took about 4 minutes to arrive. The recorder must not treat that gap as a failure (D-028).
- **Loading screens go quiet.** During loading, and after returning to the menu, a `RequestSystemState("Sim")`
  heartbeat got no reply for 30 s or more while MSFS was alive.
- **The `Sim` state is not a reliable "in a flight" signal.** It flips running/stopped several times while a flight
  loads and when going back to the menu.
- **The main menu can report `Sim` = running.** The user aircraft there sits at 0/0. The junk filter catches this
  (`position_0_0`).
- **The Ready-to-Fly screen is running + paused.** Telemetry there is valid.

### Pause
- The `Pause` event fires for both the Escape menu and active pause, and can't tell them apart. We switched to
  `Pause_EX1` to get flags (D-030). The values were confirmed in the 0.1.1 test (see above) and are named in the
  log as of 0.1.2 (D-035).

### PMDG 737-800
- **Parking brake:** `BRAKE PARKING POSITION` reads correctly and follows each toggle within about 1 s.
- **Fuel reads correctly:** `FUEL TOTAL QUANTITY WEIGHT` matched an FMC load of 9,000 lb (8,999.99). The ratio to
  gallons was 6.70 lb/gal.
- **PMDG restores its saved fuel by itself, about 60 s after the flight loads.** Fuel went 23,031 → 8,390 lb with no
  input from the pilot. **Never take fuel at aircraft load.** Block-out fuel is read at the confirmed brake
  release (D-031).
- **Still to confirm:** does PMDG restore the last value set in the FMC (9,000 lb) the next time it loads?
  **Yes** (confirmed with 0.1.1, see above; the restore follows Ready to Fly, not a fixed 60 s).
- **The startup profile may set or leave the parking brake.** It isn't consistent (Dave). This is why block out
  needs the movement check of D-031.

### Values that look odd but are correct
- **`PLANE ALT ABOVE GROUND` is about 8 ft on the ground for the 737.** It is measured from the aircraft's reference
  point, not the wheels. Don't use small AGL thresholds (e.g. Little Navmap's 10 ft) to decide "airborne". Use
  `SIM ON GROUND`.
- **`INDICATED ALTITUDE` follows the altimeter setting.** It drifted from +20 to −89 ft while parked as the
  altimeter settled. Use `PLANE ALTITUDE` for anything logical.
- **Parked aircraft settle slowly.** `VERTICAL SPEED` decays through tiny values (e.g. −4e-15 fpm) after load. The
  CHANGED threshold (10 fpm) hides that.
