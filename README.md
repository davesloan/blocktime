# BlockTime

A personal virtual airline for **Microsoft Flight Simulator 2020** — a lightweight alternative to tools like FlyHub,
built around the parts that make flying feel meaningful and none of the busywork.

You lease aircraft, build rotations, and fly legs yourself while the rest of your fleet keeps flying in the background.
Every flight you fly is recorded automatically, from parking brake release to parking brake set.

> **Status:** early development, version 0.10.0. The app records flights (block out / block in), shows live flight
> data and past flights with the route flown on a dark map, and runs the airline's foundation: your airline and
> leased airplanes, the lease charged per block hour on each flight, and the money ledger. New Flight sets up a leg with
> its loads and money preview, opens a pre-filled SimBrief dispatch page with SayIntentions' runways, and imports
> the plan. Only that planned flight is recorded, and at block in it's settled: money, the airplane's new airport,
> fuel and hours, with a summary. During the flight, Your Flight shows its phases in six stages (pushback to parked, with
> level-offs, markers, the runways and the touchdown rate), and the log collects the ATC exchanges, the ATIS and the
> altimeter settings for the debrief to come. GSX's services (catering, refuelling, boarding, pushback, deboarding)
> show with their times from the gate to the gate, with a shutdown checklist after arrival, and each flight keeps its
> phase and service times. Once SayIntentions has picked its arrival gate, BlockTime keeps it unless the airline prefers
> another spot there or it's too small for the airplane, and then asks SayIntentions for that one; each flight keeps
> the spot it parked at, which the next flight shows as where to load in. Your Flight shows the stages, the live values and the event
> log in three columns. The debrief comes next (`docs/roadmap.md`).

This project is built for one pilot's own use and shared in case others want to tinker. It isn't designed to be easy to
set up, and there's no support — but you're welcome to clone it and play.

## How it works

- **Start small.** $5M in the bank and one aircraft slot. Lease your first plane and take delivery from the factory —
  or pay for instant delivery.
- **Planes stay where they land.** You can only fly from where one of your aircraft is parked. No hubs, no gate leases:
  fly anywhere, as long as the runway is long enough.
- **Rotations run in the background.** Put a plane on a loop of legs (e.g. KSAN–KSLC–KPDX–KOAK–KLAS–KSAN) and it flies
  them on its own, in real time, earning money while you're away.
- **Jump in any time.** Take over a plane's next leg and fly it yourself, or grab an idle plane for a free flight
  anywhere.
- **See the outcome before you commit.** Passenger loads, revenue and costs are shown before you push back.
- **Forgiving by design.** No crew scheduling, no maintenance checks, no surprise penalties.
- **Grow by flying.** New aircraft slots unlock with the hours you fly yourself — the airline can't run on autopilot.
- **SimBrief-native.** Aircraft weights and limits come from your SimBrief airframes; fuel is tracked in pounds, plane
  by plane, between flights.

Supported fleet (hand-picked to match what the author flies): PMDG 737-800, 737-800 BBJ2, 737-800 BCF, 777-200ER,
777-300ER and 777F. Every airplane of a layout (737-800 Premium, 737-800 Economy, 777-300ER Standard…) is a "ship"
that flies the layout's one SimBrief profile and livery.

## Architecture

One native Windows app, `BlockTime.exe`, in **C++20 with Qt 6 and a QML interface** (D-063):

- **The recorder** runs on its own thread inside the app. It connects to MSFS through SimConnect, detects block out and
  block in, and writes every event to a local log **before** anything else, so no flight is lost (`docs/recorder.md`).
- **The airline logic** is plain C++ with unit tests. Data lives in one SQLite file on your PC. There's no hosting and
  no login.
- **The QML interface** only displays: a dark theme, a side menu, and the Your Flight, Flights, Fleet and Money screens.

## Requirements

- Windows 10/11 x64
- Microsoft Flight Simulator 2020
- **MSFS 2020 SDK** (SimConnect). Enable Developer Mode in the sim and use *Help → SDK Installer*. The default location
  is `C:\MSFS SDK\`.
- **Visual Studio 2022 or newer** with the **Desktop development with C++** workload (it includes MSVC, CMake, Ninja
  and vcpkg). Developed on VS 18 / 2026 Community.
- **Qt 6.8 or newer** (developed with 6.12.0) from the official Qt online installer (free Qt account), with the
  **MSVC 2022 64-bit**, **Qt Positioning** and **Qt Location** components.
- An internet connection on the first build (vcpkg downloads `nlohmann-json`, `gtest` and `sqlite3`) and for map
  tiles.
- A free CARTO key for the dark map (see [Keys and IDs](#keys-and-ids)). Without one, tracks are drawn on a plain background.

The build finds the SDKs in this order:

- **SimConnect:** `-DSIMCONNECT_SDK_DIR=<"SimConnect SDK" folder>`, then `%MSFS_SDK%\SimConnect SDK`, then
  `C:\MSFS SDK\SimConnect SDK`.
- **Qt:** `-DBLOCKTIME_QT_DIR=<kit folder>`, then `%BLOCKTIME_QT_DIR%`, then `C:\Qt\6.12.0\msvc2022_64`.

## Build

Open a **Developer PowerShell for VS** (Start menu → "Developer PowerShell for VS"), go to the repo, and run:

```powershell
cmake --preset x64-release
```

```powershell
cmake --build --preset x64-release
```

The app is `build\x64-release\BlockTime.exe`. A post-build step copies Qt's DLLs and plugins next to it, so it runs
from there with nothing else installed (D-056). Use `x64-debug` in place of `x64-release` for a debug build.

To build from a normal PowerShell, load the developer environment first (adjust the path for your Visual Studio
edition or version):

```powershell
$vs = "C:\Program Files\Microsoft Visual Studio\18\Community"; $env:PATH = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$env:PATH"; Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"; Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64"
```

Notes:
- The presets need `VCPKG_ROOT`. The developer shell sets it to Visual Studio's bundled vcpkg.
- `vcpkg.json` pins a `builtin-baseline`, because the vcpkg bundled with VS won't install anything without one.

## Test

```powershell
ctest --preset x64-release
```

Two test programs run: `blocktime-tests` (the plain C++ logic: block detection, the event log, flight history,
settings, the airline database, config files, airport import, money and leasing) and `blocktime-qt-tests` (the Qt
models and the recorder bridge, without a window). Pass
`-DBLOCKTIME_BUILD_TESTS=OFF` to the configure step to skip them.

## Set up your airline

The airline comes from two config files in `%LOCALAPPDATA%\BlockTime\` (D-076). Copy the repo's examples there:

```powershell
New-Item -ItemType Directory -Force "$env:LOCALAPPDATA\BlockTime" | Out-Null; Copy-Item config\airline.example.yaml "$env:LOCALAPPDATA\BlockTime\airline.yaml"; Copy-Item config\rates.yaml "$env:LOCALAPPDATA\BlockTime\rates.yaml"; Copy-Item config\rotations.yaml "$env:LOCALAPPDATA\BlockTime\rotations.yaml"
```

Airplanes are leased in the app (milestone 15b, `docs/fleet.md`): **Fleet → an empty slot → Add Aircraft**, then
drop in (or paste, after Win+Shift+S) a screenshot of the airplane's SimBrief airframe page. Claude reads it with
your `claude_api_key` ([Keys and IDs](#keys-and-ids)); check the values, pick the delivery, and press Lease. Without a
key you can type the values in. **Manage** on a card shows the airplane, takes a new screenshot when you change its
SimBrief airframe, and returns it. Leasing charges nothing: the lease is a line on each flight, by the block hour
(design.md §5), and a new airline starts with $0.

- **`airline.yaml`:** your airline's name, ICAO code and callsign and the day it was founded. **Upgrading to 0.22
  (milestone 18):** delete `starting_cash` (left in, it's ignored).
  **Upgrading to 0.17 (milestone 15b):** its `fleets` and `airplanes` lists are no longer read and can be deleted;
  your airplanes stay in the database as they are (D-242, D-244).
  Optional for the airline: `preferred_gates`, your own spots by airport in short form (`{ KPDX: [D14] }`), asked
  for in place of SayIntentions' gate: gates on passenger and VIP flights, ramps on charters, deliveries and
  freighters (D-155).
- **The supported aircraft** ship with the app in `data\aircraft\` next to `BlockTime.exe`, one YAML file per type
  (D-243): lease rate per block hour, family, role, the sim folder the app matches the loaded aircraft against (D-112), the wingspan
  for parking spots (D-147), the SimBrief base types it accepts, its factory and its
  layouts (seats per class and each hold's share of SimBrief's Max Cargo). Numbers marked `estimate` are
  placeholders. **Upgrading to 0.17:** `%LOCALAPPDATA%\BlockTime\catalog.yaml` is no longer read and can be
  deleted.
- **`rates.yaml`:** the fare and cost rates and the fuel price (design.md §10–12, D-107). It's read whenever New
  Flight opens and when a flight is settled, so an edit applies to the next flight without restarting. A planned
  flight keeps its fuel price. **Upgrading from 0.6:** copy it, then delete `fuel_price_per_100lb` from
  `airline.yaml`:

  ```powershell
  Copy-Item config\rates.yaml "$env:LOCALAPPDATA\BlockTime\rates.yaml"
  ```
- **`rotations.yaml`** (0.31.0, D-338): the rotation dispatcher's numbers (5:30 AM days, the 11 PM curfew, slack,
  spacing), the small variation background legs roll, and the admin fees only they pay. Rotations don't fly without
  it, and a rotation's page says so. Copy it next to `rates.yaml`:

  ```powershell
  Copy-Item config\rotations.yaml "$env:LOCALAPPDATA\BlockTime\rotations.yaml"
  ```
- Then import the airport data ([Airport data](#airport-data)). Until both are in place, the Fleet page says what's
  missing.

Nothing is charged by the calendar: an airplane on the ground costs nothing (D-284). While cash is below zero, Add
Aircraft refuses a new lease until a flight brings it back.

**Upgrading to 0.22.0 (milestone 18, the money):**

1. Settle or cancel any planned flight first (its accepted money was priced at the old rates).
2. Copy the new rates over yours:

   ```powershell
   Copy-Item config\rates.yaml "$env:LOCALAPPDATA\BlockTime\rates.yaml"
   ```
3. Delete `starting_cash` from `%LOCALAPPDATA%\BlockTime\airline.yaml` (left in, it's ignored).
4. Start BlockTime. On first open it copies your airline to `blocktime.before-schema-16.db`, then starts its money
   again from $0: the lease moves to a per-block-hour line, and every settled flight is priced again under the new
   rules (D-288). The Money page then starts with flight 1's $1,000 Self-Delivery Bonus.

**Upgrading to 0.25.0 (milestone 18c, ships):**

1. Start BlockTime. On first open it copies your airline to `blocktime.before-schema-18.db`, then makes ships of your
   airplanes: each keeps its number and flights ("Ship 4 (737-800 Economy)"), and each layout takes its SimBrief
   profile from its newest airplane. Registrations and tail numbers are gone; the 737-800 Two-class is now
   **737-800 Premium**, All-economy **737-800 Economy**, and the 737-600 is gone.
2. In SimBrief, make sure each layout's profile carries its livery's default registration, or SayIntentions will
   rewrite the sim's. Or make a new shared profile and use **New screenshot** on one ship of that layout.
3. A layout with no profile yet asks for its screenshot at its first lease.

**Upgrading to 0.26.0 (milestone 19a, the journeys foundation):** start BlockTime. On first open it copies your
airline to `blocktime.before-schema-19.db` and adds the journey tables; nothing else changes. Journeys sits after
Fleet in the sidebar, so `--page 3` is now Journeys and Money is `--page 4`.

**Upgrading to 0.32.0 (milestone 22, the Flight Board):** nothing to do. The Flight Board sits after Journeys in the
sidebar (greyed until a rotation has a ship), so `--page 4` is now the Flight Board and Money is `--page 5`.

## Run

```powershell
.\build\x64-release\BlockTime.exe
```

- Start it before or after MSFS. The pill in the header goes from "Waiting for sim" to "Sim starting" to "Connected".
  MSFS can take several minutes to answer while it loads.
- **Your Flight** (Live before 0.18.0): the dispatch form and report, then the flight itself. A flight starts at the parking brake release that's
  followed by 10 m of movement, and ends at a brake set held until every engine is off (`docs/recorder.md`). Only
  the planned flight is recorded: the sim must have the planned airplane's type loaded, at the origin, with at least
  its fuel on record less 300 lb. Otherwise a **Not recording** banner says what's wrong, and a brake release opens no
  flight (D-088, D-110, D-112). A flight with no SimBrief plan imported isn't recorded (D-250).
- **Your Flight, during the flight:** the Flight card shows the phase ("Climb — level at 11,000 ft"), and **Flight progress**
  shows the six stages (Pre-Departure, Departure, Climb, Cruise, Descent, Arrival) with their sub-events and times:
  pushback, taxi, takeoff roll, the departure runway, level-offs, 10,000 ft and the transition altitude and level, 200
  nm out, top of descent, final approach, the landing runway and the touchdown rate (design.md §13.5, D-124..D-128).
  With SayIntentions running, the ATC exchanges and the origin's and destination's ATIS go into the event log too
  (D-123).
- **After block in:** the flight is settled (money posted, the airplane moved to where it parked with the fuel left
  at shutdown) and, after **Settle Up**, Your Flight shows its **summary**: times, fuel used, every money line and
  the total, and the route. **At Gate Turnaround** opens the dispatch form for the same airplane; **Done for now** closes the summary. A flight that ended
  while BlockTime was closed is settled at the next start. A flight left for the main menu (or lost to a crash) is
  discarded with a notice, and the planned flight stays for another try (D-072, D-108).
- **The debrief (milestone 10, `docs/debrief.md`):** each flight settled from 0.11.0 on is measured against
  procedure checks (beacon, seat belt sign, taxi speed, altimeters, lights, 250 kt below 10,000 ft, the stable approach,
  strobes, and from 0.11.1 the APU off by the transition altitude and switched on by engine shutdown at the gate) and its landing gets 0–5
  stars. The summary's header shows the score and the stars; **Debrief** shows each
  check with what was measured, the landing, and Claude's written review, asked for once after the flight settles
  (Retry if it failed). The score never touches the money (D-157).
- **Flights:** the settled flights, newest first, each with the same summary and its route on a dark map (D-111), and
  above them the average score and landing stars, all-time and for the last 10 flights.
- **Fleet:** your airplanes, with type, airframe, fleet, location, fuel on board, flights, hours and status (Parked,
  Awaiting delivery, Returned), your hours flown and fleet slots (a new airplane waits for a free slot, D-083), and any
  notices about the setup above them. Click a column header to sort by it, and click it
  again to reverse. Click **Fly** on an airplane's card to dispatch its next leg.
- **Dispatch (Fleet → Fly, `docs/dispatch.md`):** Your Flight opens the form. Type the destination's ICAO code (its
  longest runway must fit the airplane), check the flight number, choose VIP airliner or charter on the BBJ2, fully
  loaded or random loads on a passenger or cargo flight, belly cargo on random loads, and any extra fuel in pounds.
  An airplane awaiting delivery only offers its delivery flight. **Dispatch** gets the active runways from
  SayIntentions, rolls the loads once and shows the **dispatch report**: the money as a ring and a split-flap board
  (click a line or a slice for its working), the load and the plan. **Open SimBrief** opens the dispatch page filled
  in with the flight, its loads and the extra fuel; press Generate there, then **Import from SimBrief** (the app never
  polls SimBrief, D-101). An import whose passengers, cargo or flight number differ is refused and says what to
  regenerate. **Accept flight** locks the money (D-222) and shows the dashboard, with **View Dispatch Report** in the
  header; **Cancel flight** is free until block out.
- **Money:** the cash and every ledger line, newest first: each flight's money lines ("N814SX KBFI–KSAN · Fuel",
  "N814SX KBFI–KSAN · Lease").
- **Closing the window** stops recording cleanly. An open flight is logged as interrupted (`recorder_exit`), then
  `recorder_stopped`.
- Only one copy records at a time (D-037). A second copy shows "Recorder already running" and records nothing.
- `--log-dir <folder>` writes the event log somewhere else.
- **PMDG's data:** the debrief reads the 737's seat belt sign and retractable landing lights and both families' VREF
  and landing flaps from PMDG's SDK broadcast (D-159). That needs the SDK headers from the PMDG install at build time
  (without them those checks show as not checked), and on every 737 and 777 variant `EnableDataBroadcast=1` in the
  `[SDK]` section of its `737_Options.ini` or `777_Options.ini` (paths in `docs/notes/probe-flight.md`; a PMDG
  reinstall or update wipes it):

  ```powershell
  cmake --preset x64-release "-DBLOCKTIME_PMDG_NG3_SDK_DIR=I:/flightsim/community/pmdg-aircraft-738/Documentation/SDK" "-DBLOCKTIME_PMDG_777X_SDK_DIR=I:/flightsim/community/pmdg-aircraft-77w/Documentation/SDK"
  ```
- `--probe` also logs GSX's states, every PMDG switch and the airports' runways and parking spots (D-116,
  `docs/notes/probe-flight.md`).
- `--grab <file.png> [--page <n>]` (pages: 0 Your Flight, 1 Flights, 2 Fleet, 3 Journeys, 4 Flight Board, 5 Money) is a
  developer check of the screens: it saves the window to a PNG after 6 s and
  quits (`docs/notes/qt-setup.md`). Like `--demo`, it records nothing and works on a scratch copy of your data in
  `%TEMP%`, deleted at exit (D-226).
- `--fly <ship number>` (e.g. `--fly 4`) opens the dispatch form for that ship at startup, as Fleet's Fly does: with `--grab`, a
  picture of the form.
- `--new-journey` opens Journeys on New Journey at startup. With `--demo` the form is filled in part-way (five legs from
  KBOS, the loop not closed yet), so `BlockTime.exe --demo --new-journey --grab %TEMP%\nj.png` is a picture of it.
- `--journey <name>` opens Journeys on that journey's page at startup (its name, ignoring case), on its next leg or the
  whole journey; `--leg <n>` selects leg n instead (`--leg 0` the whole journey). With `--demo`,
  `BlockTime.exe --demo --journey "Demo North Atlantic" --leg 2 --grab %TEMP%\jp.png` is a picture of a flown leg.
- `--dev` is developer mode (D-211): Your Flight also shows the old flight tiles (raw sim values) and the event feed under
  the panels. Without it they're hidden. It works with `--demo` and `--replay` too.
- `--demo` shows made-up live values and a made-up departure in Flight progress, and records nothing, to look at the
  UI without the sim. The Flights, Fleet and Money screens show a scratch copy of your data, so nothing it does
  (leases, a settle, Cancel) reaches your airline (D-226).
- `--data-dir <folder>` keeps all the data (database, config files, settings, event log, `errors.log`) in that folder
  instead of `%LOCALAPPDATA%\BlockTime` (D-226).
- **The debug build never uses your airline.** It keeps its data in `%LOCALAPPDATA%\BlockTime-dev`, made on its first
  run as a copy of `%LOCALAPPDATA%\BlockTime` (database, config files, settings and event logs). Delete that folder to
  take a fresh copy.
- Closing the window while a flight is open asks first: the flight would be interrupted and discarded (D-229).
- **Replay** on a Flight Summary (Flights, or Your Flight after block in) opens a second, read-only window that plays the
  flight on Your Flight at 1×, 2×, 3× or 10×, with Pause and Close (D-175, `docs/replay.md`). It works while the flight's
  log file is still on disk (logs are never deleted, D-224), and runs beside a recording copy. From the command line:

  ```powershell
  .\build\x64-release\BlockTime.exe --replay last --speed 10
  ```

  `--replay <log flight id | last>`, `--speed <n>`, `--at <phase | block_out | block_in | H:MM after block out>` (jumps
  there at once), and `--grab <file.png>` (holds at `--at`, saves the window after 6 s and quits). A replay writes
  nothing: the database is opened read-only, and nothing calls SayIntentions, SimBrief or Claude.
- Use the **release** build for flights. The debug build is much heavier.

### The seat-belt announcement probe

`tools\si-setvar.ps1` sends one SayIntentions `setVar` (by default `L:SIAI_SEATBELT_LIGHT`, `-Value 0` or `1`) with the
keys from `settings.json`, and prints only the HTTP status and the answer (D-277). Run it in cruise with a flight loaded:

```powershell
powershell -File tools\si-setvar.ps1 -Value 0
```

### The debrief replay tool

`blocktime-debrief.exe` runs the debrief on a flight in a saved event log, with the app's own code, so the checks and
the scoring can be tuned on real flights without flying (docs/debrief.md section 8). The flight id is the
`flight_id` of its `block_out` line:

```powershell
.\build\x64-release\blocktime-debrief.exe --log-dir "$env:LOCALAPPDATA\BlockTime\events" --flight 2026-11-24T23:53:16.837Z
```

`--prompt` also prints the request Claude would get (no call, no cost); `--claude` sends it with your
`claude_api_key` and prints the review and the tokens used (it costs money). `--diverted` measures it as a
diversion. The tool reads no database, so the review doesn't see earlier flights' misses.

### The rotations tool

`blocktime-rotations.exe` runs a copy of your airline's rotations a few days ahead with the app's own engine and
prints every ship's legs: scheduled and actual times, minutes late and each leg's net. Your airline is copied to
`%TEMP%\BlockTime-rotations` and never written; the copy is deleted when the tool ends (D-338).

```powershell
.\build\x64-release\blocktime-rotations.exe --days 3 --assign "West Coast Hops - Reverse Rotation" 10 --check-steps --lines
```

`--assign "<journey>" <ship>` (repeatable) puts a ship on a complete journey in the copy first. `--check-steps` runs
the same span again in 30-minute steps and says whether both wrote the same rows. `--lines` adds the money by ledger
category and the average loads. `--data-dir <folder>` reads another folder than `%LOCALAPPDATA%\BlockTime`.

### The SimBrief screenshot tool

`blocktime-airframe.exe` sends a screenshot of a SimBrief airframe page to Claude, exactly as Add Aircraft does, and
prints what was read, so the reading can be checked without the app (`docs/fleet.md`). It uses your
`claude_api_key` (a few cents a read) and writes nothing:

```powershell
.\build\x64-release\blocktime-airframe.exe "$env:USERPROFILE\Pictures\Screenshots\simbrief-n814sx.png"
```

### Files it uses

Everything lives in `%LOCALAPPDATA%\BlockTime\`, outside the repo (the debug build uses `BlockTime-dev\` beside it,
D-226):

| Path | What |
|---|---|
| `events\flights\` | The event log, one file per flight (`flight-…-pN.jsonl`, from Start Recording to Done for now or At Gate Turnaround), one JSON object per line (D-237). Event types: `docs/recorder.md` |
| `events\between\` | The lines logged between flights, one file per UTC day |
| `events\events-YYYY-MM-DD.jsonl` | The daily logs from before 0.19.0, kept: never deleted (D-224) |
| `settings.json` | Your keys and IDs ([Keys and IDs](#keys-and-ids)). Never commit it |
| `airline.yaml`, `rates.yaml`, `rotations.yaml` | Your airline, the rates and the rotations' numbers ([Set up your airline](#set-up-your-airline)) |
| `blocktime.db` | The airline database: airplanes, the money ledger, airports (`docs/database.md`). Back it up by copying it while the app is closed. An old Qt test database is renamed `blocktime.test-schema.db` on first start (D-086) |
| `blocktime.before-schema-N.db` | A copy of the database taken automatically before a new BlockTime updated it to schema N (D-226). Safe to delete once the new version works |
| `airport-data\` | The downloaded airport files, kept for the next refresh ([Airport data](#airport-data)) |
| `window.json` | Where the window was when you last closed it, so it reopens there (D-249). Delete it to open centred on the main monitor again |
| `tiles\` | Map tile cache, at most 100 MB. Files older than 30 days are deleted at startup. Safe to delete. Every build and run shares this one |
| `errors.log` | Errors that have nowhere else to go: events that could never be written (`LOST:`, D-049, D-227), event log or SimConnect failures, a flight that settled without its debrief and why. Normally just one "started" line per run, which names the data folder (D-067) |

### Keys and IDs

`settings.json` holds the keys the app uses, read at start. Open it in Notepad (it's created if missing):

```powershell
New-Item -ItemType Directory -Force "$env:LOCALAPPDATA\BlockTime" | Out-Null; notepad "$env:LOCALAPPDATA\BlockTime\settings.json"
```

```json
{
  "carto_key": "...",
  "simbrief_user_id": "...",
  "sayintentions_api_key": "...",
  "sayintentions_developer_key": "...",
  "claude_api_key": "sk-ant-..."
}
```

| Key | What it's for, and where to find it |
|---|---|
| `carto_key` | The map's CARTO Dark Matter tiles (D-059). A free personal key from https://carto.com/basemaps/apikey (no account; the key arrives by email link). Choose non-commercial use and don't restrict it to websites. A wrong key shows grey "API KEY REQUIRED" tiles, which the app can't tell from real ones |
| `simbrief_user_id` | Importing your latest SimBrief plan. Your Pilot ID, on SimBrief's Account Settings page. Not the first part of an airframe's Internal ID (`docs/notes/simbrief-api.md`) |
| `sayintentions_api_key` | The active runways for planning. Your pilot API key, on your SayIntentions portal account page |
| `sayintentions_developer_key` | The same. Request a personal developer key at https://p2.sayintentions.ai/p2/#developer-key (`docs/notes/sayintentions-api.md`) |
| `claude_api_key` | Claude's written review in each flight's debrief (D-156). An API key from the Anthropic Console (https://console.anthropic.com), billed to that account: about $0.05 a flight on Claude Opus 5.5 (`docs/notes/claude-debrief.md`). Without it the checks, score and landing stars still show |

Without the SayIntentions keys, planning still works and SimBrief chooses the runways. The keys are never logged.

### Airport data

The airline needs airports (where planes park, runway lengths, time zones). They come from three public files, which
`blocktime-import.exe` filters and writes into the database (D-079, D-084, D-094). Download them (about 25 MB in all):

```powershell
$d = "$env:LOCALAPPDATA\BlockTime\airport-data"; New-Item -ItemType Directory -Force $d | Out-Null; Invoke-WebRequest https://davidmegginson.github.io/ourairports-data/airports.csv -OutFile "$d\airports.csv"; Invoke-WebRequest https://davidmegginson.github.io/ourairports-data/runways.csv -OutFile "$d\runways.csv"; Invoke-WebRequest https://raw.githubusercontent.com/mwgg/Airports/master/airports.json -OutFile "$d\airports.json"
```

Then import them:

```powershell
.\build\x64-release\blocktime-import.exe "$env:LOCALAPPDATA\BlockTime\airport-data"
```

It prints how many airports it kept and why the rest were left out. To refresh the data later, run both steps again:
airports are updated in place and never deleted. `--db <file>` imports into another database file.

**After updating to 0.13.0, run the import once more** (the files you already downloaded are enough): it fills in
each airport's city for the dashboard's header (D-181).

## Changing the UI

The QML is in `qml/`, and every colour and size is in `qml/Theme.qml`. Run the **debug** build:

```powershell
.\build\x64-debug\BlockTime.exe --demo
```

In debug builds the app reads QML straight from `qml/` and reloads the window about 200 ms after you save a `.qml`
file, with no rebuild (D-055). If the QML has an error, a small error window says so. Fix and save, and the real
window comes back. C++ changes still need a rebuild.

To see QML errors, start it with `QT_FORCE_STDERR_LOGGING` set and stderr captured:

```powershell
$env:QT_FORCE_STDERR_LOGGING = "1"; .\build\x64-debug\BlockTime.exe --demo 2> qml-errors.txt
```

To lint the QML:

```powershell
cmake --build --preset x64-debug --target blocktime-app_qmllint
```

Quirks found while setting this up are in [`docs/notes/qt-setup.md`](docs/notes/qt-setup.md).

## Documentation

| | |
|---|---|
| [`docs/design.md`](docs/design.md) | Full product design: rules, numbers and rationale |
| [`docs/recorder.md`](docs/recorder.md) | Flight recorder spec, milestones and event log format |
| [`docs/debrief.md`](docs/debrief.md) | The debrief: procedure checks, landing stars, the score and Claude's review |
| [`docs/decisions.md`](docs/decisions.md) | Log of design and implementation decisions |
| [`docs/progress.md`](docs/progress.md) | Development progress log |
| [`docs/README.md`](docs/README.md) | Index of all docs, including the how-to notes |

This project is developed with [Claude Code](https://claude.com/claude-code); see [`CLAUDE.md`](CLAUDE.md) for the
working rules it follows.

## Acknowledgements

- [Qt](https://www.qt.io/) — the app's interface (LGPL-3.0).
- [CARTO](https://carto.com/attributions) and [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors —
  map tiles and data.
- [SQLite](https://sqlite.org/) — the airline database (public domain).
- [Little Navmap](https://github.com/albar965/littlenavmap) by Alexander Barthel — a reference for SimConnect handling
  and flight detection edge cases.
- [OurAirports](https://ourairports.com/data/) — public airport and runway data (public domain).
- [mwgg/Airports](https://github.com/mwgg/Airports) — airport time zones (MIT License, Copyright (c) 2014 mwgg).
- [SimBrief](https://www.simbrief.com/) — flight planning and airframe data.

Not affiliated with Microsoft, Asobo, PMDG, Navigraph/SimBrief, FlyHub, CARTO, or any airline.

## License

GPL-3.0 — see [`LICENSE`](LICENSE).
