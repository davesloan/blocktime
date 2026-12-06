# Decision log

Append-only. Never delete or rewrite an entry; if a decision changes, add a new entry and mark the old one
`Superseded by D-NNN`. Log decisions made by Dave **and** decisions Claude makes on its own while implementing.

## Template

```
## D-NNN — <short title>
- Date: YYYY-MM-DD
- Status: Accepted | Proposed | Superseded by D-NNN
- Decided by: Dave | Claude | Dave + Claude
- Area: recorder | app | design | build | data
- Decision: <what was decided, one or two sentences>
- Why: <the reason>
- Alternatives considered: <what else was on the table, briefly>
```

`Proposed` = Claude made the call without Dave's explicit sign-off; mention it in the end-of-task summary.

---

## D-001 — Two programs: native recorder + local web app
- Date: 2026-11-21
- Status: Superseded by D-063 (Qt won the UI test)
- Decided by: Dave
- Area: design
- Decision: A native Windows recorder (C++, SimConnect SDK) runs as its own process; a Node.js/TypeScript web app runs
  locally and owns all airline logic and visuals.
- Why: The recorder keeps working even if the web app restarts; native code keeps resource use minimal next to MSFS.
- Alternatives considered: node-simconnect inside the Node app (one language, but recorder dies with the app).

## D-002 — Recorder in C++
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: Write the recorder in C++ (MSVC, CMake).
- Why: Smallest footprint, no runtime; can borrow from Little Navmap's C++ SimConnect code (GPL-3.0 is acceptable since
  this project is open source).
- Alternatives considered: C# with Microsoft's managed SimConnect wrapper (faster to write, larger runtime).

## D-003 — Build the recorder first
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: Implement and verify the recorder before the web app.
- Why: Everything else depends on reliable flight data.

## D-004 — Runs locally, no hosting or login
- Date: 2026-11-21
- Status: Superseded by D-063 (Qt won the UI test)
- Decided by: Dave
- Area: app
- Decision: The web app runs on Dave's PC (localhost). Single SQLite file for all data.
- Why: Personal use; no need for accounts or hosting; backup by copying a file.
- Alternatives considered: AWS-hosted backend (original idea).

## D-005 — Flight boundaries are parking brake release/set
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: A flight starts at parking brake release at the gate and ends at parking brake set at the destination.
  Block time is measured between these.
- Why: Matches how Dave defines block time for rotations.
- Refined by D-031 (which release counts) and D-032 (which set counts).

## D-006 — Plan-aware, forward-only phase detection
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: recorder
- Decision: Climb ends only near the SimBrief planned cruise altitude; phases don't go backwards (except go-around);
  level-offs are sub-states; transitions are debounced. Details in `recorder.md`.
- Why: Avoid FlyHub's misleading climb→cruise→climb flip-flopping during SID level-offs.

## D-007 — Visuals live in the web app
- Date: 2026-11-21
- Status: Superseded by D-063 (Qt won the UI test)
- Decided by: Dave
- Area: recorder
- Decision: The recorder has only a tray icon/status; it detects phases and streams events; the web app shows phases,
  loading and progress.
- Why: Keep the recorder tiny; Dave runs the web app during flights anyway.

## D-008 — Write events locally first
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: recorder
- Decision: Every event is appended to a local log file before any delivery to the web app; the app catches up from the
  log if it missed anything.
- Why: Never lose a flight because the app wasn't running.

## D-009 — Sim crash handling
- Date: 2026-11-21
- Status: Superseded by D-072
- Decided by: Dave
- Area: recorder, app
- Decision: An interrupted flight can only be **discarded** (as if it never happened, plane back at origin) or
  **completed** (treated as a background flight, plane moved to destination).
- Why: Simple, forgiving, no partial-flight accounting.

## D-010 — Airline runs on real time with catch-up
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: Background flights run in real time; the app replays each plane's schedule from its last known point when
  opened and every minute while open. No separate "active mode".
- Why: No always-on server needed; one piece of logic powers catch-up, live boards and future departures.

## D-011 — Rotations are timetable-free loops, one rotation many planes
- Date: 2026-11-21
- Status: Superseded by D-329 (daily schedules made by a dispatcher; still many ships per rotation, at most legs − 1)
- Decided by: Dave + Claude
- Area: design
- Decision: Rotations are reusable loops tied to one aircraft type; planes fly legs back to back with fixed turnaround
  (737 35 min, 777 60 min); planes join at whatever rotation airport they're parked at.
- Why: Fixed departure times created early/late/sync problems; loops remove them.

## D-012 — Wet leases only, paid monthly in advance
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Aircraft are wet-leased monthly in advance, returnable any time with prorated refund. No purchases or loans.
- Why: The app won't run for years; leasing keeps fleet changes painless. Wet lease explains crew costs.

## D-013 — Fleet growth gated by hours Dave flies
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Start with one aircraft slot; each further slot needs 10 more hours of Dave's own flying than the last.
- Why: Prevents leasing many planes and letting the airline run itself; makes Dave's flying the progression system.

## D-014 — No empty flights except factory delivery
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Every flight between airports carries a paying load. The only empty flight is factory delivery, which can be
  flown by Dave or bought as instant delivery.
- Why: Free flights and one-off background flights already move planes while earning money.

## D-015 — No hubs, no airport leases, fixed fees
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: No hubs or gate leases. Airport-related fees are fixed rates by aircraft size, the same everywhere.
- Why: Avoid FlyHub-style complexity; real small airlines use common-use gates anyway.

## D-016 — Economic numbers (initial)
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: Starting cash $5M; fares, cargo rate, costs, leases and loads as listed in `design.md` §5, §9, §11, §12.
- Why: Tuned so full daytime flights earn well, light night flights roughly break even, VIP never loses, and leases take
  about half of a busy plane's monthly profit. Values live in config for tuning.

## D-017 — Reference data
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: data
- Decision: Airports from OurAirports; time zones derived from coordinates; fare distance = great-circle distance.
- Note: the time zone part is superseded by D-084 (zones from an airport dataset joined on ICAO).
- Why: Free public data; distance can't be gamed by routing.

## D-018 — Project name: BlockTime
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: The project is called **BlockTime**; the Windows app is "BlockTime Recorder".
- Why: The whole design is built on block time (parking brake release to parking brake set).
- Alternatives considered: Tailbook, Loopline.

## D-019 — Link SimConnect statically; use the DLL C runtime
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: build
- Decision: Link `lib\static\SimConnect.lib`, so no `SimConnect.dll` ships next to the exe. Build with `/MD` and the
  vcpkg triplet `x64-windows-static-md`.
- Why: A single exe is simpler. The SDK's static lib is built with `/MD`, so `/MT` fails with LNK2038. The VC++
  runtime is always installed alongside MSFS.
- Alternatives considered: Dynamic `SimConnect.lib` + copying the DLL; a fully static CRT (impossible with this lib).

## D-020 — Event log: JSON Lines, one file per UTC day, in %LOCALAPPDATA%
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: recorder, data
- Decision: Events are appended to `%LOCALAPPDATA%\BlockTime\events\events-YYYY-MM-DD.jsonl`, one JSON object per
  line, `{"ts": UTC ISO-8601 ms, "type", "data"}`, and flushed after every line. `--log-dir` overrides the folder.
- Why: Append-only, easy for the web app to read, still readable if a line is torn in a crash. Daily files keep
  each file small. Outside the repo, so rebuilds and `git clean` can't touch it.
- Alternatives considered: SQLite in the recorder (heavier, and the app owns the DB); one ever-growing file; a
  binary format.

## D-021 — nlohmann-json for JSON
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: build
- Decision: Use `nlohmann-json` from vcpkg. `vcpkg.json` pins a `builtin-baseline`.
- Why: Header-only, widely used, MIT license. The VS-bundled vcpkg requires a baseline.
- Alternatives considered: Writing JSON by hand; RapidJSON; Glaze.

## D-022 — Console app first, tray icon later
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision: Milestone 1 is a console program that prints a short form of each event. The tray icon (D-007) comes
  later.
- Why: Easier to see and debug while sim behaviour is still being verified.

## D-023 — Telemetry: once a second, only on change, single thread
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21); the plan to read `ZULU TIME` at block events is dropped by D-042
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision: One data definition on the user aircraft, requested with `SIMCONNECT_PERIOD_SECOND` +
  `DATA_REQUEST_FLAG_CHANGED`. The thresholds are: lat/lon 0.00001°, altitudes 1 ft, VS 10 fpm, speeds 0.5 kt,
  fuel 1 lb / 0.1 gal. A one-off `PERIOD_ONCE` snapshot is requested on sim running, aircraft loaded and unpause,
  so a parked aircraft still produces a sample. The main loop drains `GetNextDispatch` and then sleeps 100 ms,
  on one thread. `ZULU TIME` is left out of the definition, because it changes every second and would defeat the
  CHANGED flag. It will be read on demand at block events (milestone 2).
- Why: The lightest load on the sim that still gives about 1 Hz live data while moving. Simpler than Little
  Navmap's 500 ms one-shot polling thread, which is built for AI traffic and live maps.
- Alternatives considered: Little Navmap-style polling; `PERIOD_SIM_FRAME` (only near touchdown, milestone 5).

## D-024 — Reconnect and connection-loss rules
- Date: 2026-11-21
- Status: Superseded by D-028
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision: Try `SimConnect_Open` every 10 s, then every 20 s after 30 min of waiting and every 40 s after 60 min.
  The session counts as lost on `QUIT`, after 10 SimConnect calls fail in a row, or when nothing at all arrives for
  30 s despite a `RequestSystemState("Sim")` heartbeat every 5 s. After a loss it closes and goes back to retrying;
  it never stops for good.
- Why: The back-off copies Little Navmap's workaround for leaked SimConnect handles (its issue #891). A crashed sim
  sends no QUIT, so a heartbeat is needed.
- Alternatives considered: A fixed 5 s retry; stopping after 10 errors (as Little Navmap does).

## D-025 — Junk-data filter for telemetry
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision: Reject samples unless the sim is running, the title is a valid non-empty string, altitude is within
  −2,000…200,000 ft and finite, and the aircraft isn't at 0/0 (±0.1°) below 5 kt. Log `telemetry_invalid` only
  when the reason changes. Details are in `docs/notes/msfs-junk-data.md`.
- Why: MSFS sends junk while loading. Later block-out detection must never fire on it. Thresholds from Little Navmap.

## D-026 — Little Navmap used as a reference only
- Date: 2026-11-21
- Status: Accepted
- Decided by: Dave + Claude
- Area: recorder
- Decision: We studied atools `simconnecthandler.cpp` / `datareaderthread.cpp` and littlenavmap `mapwidget.cpp`
  for ideas and thresholds. No code was copied. Notes are in `docs/notes/little-navmap-reference.md`.
- Why: Dave asked for the plan to be checked against Little Navmap. Copying wasn't needed for milestone 1.

## D-027 — Build with Visual Studio's bundled CMake/Ninja/vcpkg
- Date: 2026-11-21
- Status: Accepted (approved by Dave 2026-11-21)
- Decided by: Claude, approved by Dave
- Area: build
- Decision: `CMakePresets.json` (`x64-debug`, `x64-release`) uses Ninja and `$env:VCPKG_ROOT`, run from a VS
  Developer PowerShell. VS 2022 or newer is supported. Development is on VS 18 (2026), so CLAUDE.md now says
  "2022 or newer".
- Why: Nothing extra to install. Presets give copy-pasteable commands.

## D-028 — Connection lifecycle: handshake first, watch the process, silence only warns
- Date: 2026-11-22
- Status: Accepted (approved by Dave in the fix plan, 2026-11-22)
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision:
  - **Retry interval:** unchanged from D-024 (10 s, then 20 s after 30 min, then 40 s after 60 min).
  - **Handshake:** a session only counts as connected when SimConnect's OPEN reply arrives. Only then is
    `sim_connected` logged. Before that, the recorder waits without timing out.
  - **Process watch:** at open, the recorder finds `FlightSimulator.exe` and checks every loop whether it has
    exited. If it has, the session is lost with reason `sim_process_gone`.
  - **Other ways a session ends:** `QUIT`, or 10 failed calls in a row.
  - **Silence:** 30 s with no messages logs `sim_unresponsive`, and `sim_responsive` when messages return. Silence
    never ends a session.
  - **Exe not found:** if `FlightSimulator.exe` can't be found, a `warning` is logged, and the handshake wait is
    capped at 5 min.
  - **Log pairing:** `sim_disconnected` is logged only if `sim_connected` was.
- Why: In the first sim test, MSFS accepted the connection minutes before answering. It also didn't answer the
  heartbeat during loading screens. The 30 s silence timeout of D-024 caused 6 false disconnects, and some
  `sim_disconnected` lines had no matching `sim_connected`. A process check finds a crash right away, without
  guessing from silence.
- Alternatives considered: A longer silence timeout (still guesswork, and slow to notice a crash).

## D-029 — Less log noise: skip duplicate telemetry; aircraft_loaded only on change
- Date: 2026-11-22
- Status: Accepted (approved by Dave in the fix plan, 2026-11-22)
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision:
  - **Duplicate telemetry:** a valid sample that is byte-identical to the last one logged is skipped. The first
    good sample after an invalid stretch, or after a reconnect, is always logged.
  - **`aircraft_loaded`:** empty paths are skipped. Otherwise it is logged only when the normalized path changes.
    The path is normalized by lower-casing it and keeping only the part from `simobjects\` on. The raw path is
    kept in the log.
- Why: In the first test, the snapshot request and the periodic request produced identical lines. The same
  aircraft was also reported in two path formats, sometimes with an empty path.

## D-030 — Pause via Pause_EX1, raw flags logged
- Date: 2026-11-22
- Status: Accepted (approved by Dave in the fix plan, 2026-11-22)
- Decided by: Claude, approved by Dave
- Area: recorder
- Decision: Subscribe to `Pause_EX1` instead of `Pause`. Log `paused` with `"flags"` set to the raw value, again
  whenever the non-zero value changes, and log `unpaused` when it returns to 0. The bits will be named in code
  once a sim test has confirmed them. From memory of the MSFS docs: 1 = full pause, 4 = active pause, 8 = sim
  paused.
- Why: `Pause` fired for both the Escape menu and active pause, with no way to tell them apart.

## D-031 — Block out: the brake release that leads to movement
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision:
  - **Candidates:** before a flight is open, every parking brake release on the ground is a candidate.
  - **Confirmation:** a candidate counts once the aircraft has moved **≥ 10 m** from where the brake was released,
    with the brake still off.
  - **Dropped candidates:** if the brake is set again first, the candidate is dropped.
  - **Block-out time:** the time of the confirmed release, like ACARS OUT.
  - **After block out:** once the flight is open, further sets and releases don't matter. That covers after
    pushback, during taxi and at hold short.
- Why: The brake is toggled several times at the gate. The PMDG startup profile may set it, Dave sets it for GSX,
  GSX asks for it again after pushback, and he may set it at hold short. Only the release that leads to the
  aircraft actually leaving the gate is block out.
- Alternatives considered: First movement, ignoring the brake. Timing block out from the start of movement rather
  than from the release.
- Implemented in milestone 2. The 10 m threshold may be tuned.

## D-032 — Block in: brake set, then engines shut down
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision:
  - **Rule:** after a landing, block in is a parking brake set while stopped that **stays set until all engines are
    shut down**.
  - **Block-in time:** the time of that set.
  - **Ignored sets:** a set that is released again while an engine is still running is ignored, e.g. at hold
    short or while waiting for a gate.
- Why: Brake sets during taxi-in must not end the flight. Shutdown at the gate is the clear end of a flight.
- Alternatives considered: Brake set plus stopped for 2 minutes or more. That doesn't need engine data, but a long
  wait could end the flight early.
- Depends on `GENERAL ENG COMBUSTION:n`, now recorded in telemetry (`eng_running`), which still has to be verified
  on PMDG. Implemented in milestone 2.

## D-033 — Which Superpowers skills to use
- Date: 2026-11-22
- Status: Accepted; the branch and pull request part is superseded by D-038
- Decided by: Dave + Claude
- Area: build
- Decision: Use systematic-debugging now, for the milestone 1 sim-test fixes. From milestone 2 on, also use
  writing-plans, executing-plans, test-driven-development and verification-before-completion. Every milestone,
  starting with milestone 1, is built on its own branch and merged to `main` by pull request after
  requesting-code-review and finishing-a-development-branch. Use brainstorming only sometimes. Skip the
  worktree and multi-agent skills. The list is in `CLAUDE.md`.
- Why: Claude can't run MSFS, so logic that can be tested without the sim should have tests, and work done
  across sessions needs written plans. A reviewed pull request per milestone gives `main` a clean history of
  milestones. The worktree and agent skills add overhead to a one-person project.
- Alternatives considered: Following the plugin's default rule of invoking any skill that might apply. Not
  using the plugin at all.

## D-034 — Flight reloads are not tracked
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: Escape → Reload of the same aircraft isn't detected or logged. The `aircraft_loaded` dedup of D-029
  stays as it is.
- Why: Dave only reloads at the gate, when PMDG fails to load, so it's always before block out. Block out
  (D-031) needs a brake release plus movement, so a reload at the gate can't start or split a flight.
- Alternatives considered: A probe to log raw `AircraftLoaded` and `FlightLoaded` events on reload, then a
  `flight_loaded` event. Not worth the effort for a rare case at the gate.

## D-035 — Pause_EX1 bits named in the log
- Date: 2026-11-22
- Status: Accepted (approved by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: `paused` keeps the raw `flags` and adds `kinds`, a list of names for the bits that are set:
  1 = `full` (main menu, loading screens), 2 = `legacy`, 4 = `active` (active pause), 8 = `sim` (Escape menu).
  Unknown bits are logged as `bit_<value>`. Recorder version 0.1.2.
- Why: The 0.1.1 sim test confirmed 1, 4 and 8, which match the SDK's list (D-030 said to name them once
  confirmed). Keeping `flags` means old and new log lines can be read the same way. A list allows for several
  bits being set at once.
- Alternatives considered: Replacing `flags` with a single name. That would lose information if two bits were
  ever set together.

## D-036 — Repair a torn last line when opening the log
- Date: 2026-11-22
- Status: Accepted (approved by Dave, 2026-11-22)
- Decided by: Claude (from the milestone 1 code review)
- Area: recorder
- Decision: When the recorder opens a day's log file and the file doesn't end in `\n`, it writes a `\n` first.
  The torn fragment stays as one bad line, and the readers skip lines they can't parse (D-020). Lines are still
  flushed only to the OS cache, not forced to disk with `FlushFileBuffers`.
- Why: After an OS crash or power loss, the next `recorder_started` would otherwise be glued onto the fragment,
  and that's the line crash recovery relies on. A recorder crash on its own doesn't lose data, because the OS
  cache survives it.
- Alternatives considered: `FlushFileBuffers` after every line. That costs a disk write a second and only helps
  with OS crashes; it can be added for key events (block out and block in) later.

## D-037 — Only one recorder at a time
- Date: 2026-11-22
- Status: Accepted (approved by Dave, 2026-11-22)
- Decided by: Claude (from the milestone 1 code review)
- Area: recorder
- Decision: At startup, the recorder creates the named mutex `Local\BlockTimeRecorder`. If it already exists, the
  recorder prints a message and exits with code 3, before writing anything to the log.
- Why: Two recorders would append every event to the same file twice, which would give two block outs in
  milestone 2.
- Alternatives considered: A lock file next to the log. It can go stale after a crash; a mutex is released by
  Windows when the process exits.

## D-038 — No pull requests; work goes straight to main
- Date: 2026-11-22
- Status: Accepted (amended by D-051: test builds get their own branch)
- Decided by: Dave
- Area: build
- Decision: There are no pull requests and no feature branches. Work is committed to `main` and pushed. A code
  review (requesting-code-review / receiving-code-review) still runs before each milestone's final commit.
  `finishing-a-development-branch` is no longer used. This supersedes the branch and pull request part of D-033.
- Why: It's a one-person project; pull requests added steps without adding review that the review subagent
  doesn't already give.
- Alternatives considered: One branch and pull request per milestone (D-033), used once, for milestone 1.

## D-039 — Only the PMDG 737 and 777 on MSFS 2020 are supported
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: The recorder is built and tested only for the PMDG 737 and 777 families on MSFS 2020. All 737
  variants use the same variables, and so do all 777 variants, so one of each is enough to test. Default and other
  add-on aircraft aren't tested or supported. MSFS 2024 is out of scope.
- Why: These are the only aircraft the airline flies (design.md section 1). Testing others is wasted effort.
- Alternatives considered: Also testing a default aircraft, which earlier test checklists asked for. Dropped.

## D-040 — End-of-flight analysis and 0–100 score by Claude
- Date: 2026-11-22
- Status: Accepted; the score part superseded by D-156 (BlockTime's code scores, Claude explains)
- Decided by: Dave
- Area: app, recorder
- Decision: When a flight ends, the web app sends Claude, through the Claude API:
  - the recorder's events for the flight,
  - the SayIntentions ATC log,
  - the ATIS for the origin and destination airports.

  Claude returns a written analysis and a 0–100 score. Examples of what it checks: configured and stable by
  1,000 ft, beacon on before pushback, landing lights below 10,000 ft, seatbelt signs below 18,000 ft, and
  altimeter settings. The recorder gets a new milestone 7, procedure capture, which logs this cockpit state as
  facts; delivery to the app moves to milestone 8.
- Why: Dave wants feedback on how well each flight was flown. Keeping the recorder to facts and the judging in the
  app follows the recorder ground rules.
- Alternatives considered: None yet. The full list of checks, how they're scored, whether the score affects the
  airline, and how SayIntentions data is fetched will be brainstormed when milestone 7 starts.

## D-041 — GoogleTest and a core library for unit tests
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave (GoogleTest), Claude (layout)
- Area: build
- Decision: Unit tests use GoogleTest from vcpkg (`gtest`). Code that doesn't touch SimConnect or `windows.h`
  (event log, junk filter, geometry, block detection) builds as the static library `blocktime-core`. Both
  `blocktime-recorder.exe` and `blocktime-tests.exe` link it. `ctest --preset x64-release` runs the tests.
  `/external:W0` keeps third-party headers out of the `/W4` no-warnings rule. `BLOCKTIME_BUILD_TESTS=OFF` skips
  the tests.
- Why: Claude can't run the sim, so the flight logic has to be testable without it (D-033). GoogleTest is the most
  widely used framework and shows up in Visual Studio's Test Explorer.
- Alternatives considered: doctest (lighter, single header) and Catch2 v3.

## D-042 — Block detection details
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: These details fill in D-031 and D-032:
  - **Release / set:** a change in the brake between two valid samples. The first sample after start or after a
    lost session only sets the baseline, so a brake that is already off is never a release.
  - **Block-out candidate:** only a release on the ground counts. Movement is the haversine distance from the
    release point; it is confirmed at ≥ 10 m with the brake off and on the ground.
  - **Airborne:** `SIM ON GROUND` false **and** `PLANE ALT ABOVE GROUND` ≥ 100 ft. **Landed:** on the ground
    after being airborne.
  - **Block-in candidate:** only a set on the ground after landing counts. Speed isn't checked: a brake held
    through engine shutdown on the ground only happens when stopped, and a speed check could leave a flight
    stuck open.
  - **Engines off:** no `GENERAL ENG COMBUSTION:n` true for n up to `NUMBER OF ENGINES` (fuel flow decays for
    about 50 s after shutdown, so it isn't used).
  - **Times:** real-world UTC when the sample arrives, so they can be up to about 1 s late. Sim `ZULU TIME` isn't
    read. The airline runs on real time (design.md), so this drops D-023's plan to read it at block events.
- Why: The 100 ft AGL check means a one-sample `on_ground` flicker during taxi can't count as a flight; PMDG
  reads 8–14 ft on the ground. Needing a transition stops a recorder started mid-taxi from inventing a block
  out.
- Alternatives considered: Treating a brake that is off on the first sample as a release. A gate speed check for
  block in. Reading sim time.
- Known gap: a return to the gate without taking off leaves the flight open. This is rare, and milestone 3 can
  revisit it.

## D-043 — Block event fields
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder, data
- Decision:
  - `block_out`: `flight_id, time, lat, lon, fuel_lb, fuel_gal, moved_m, atc_id, title`. Position and fuel are
    taken at the release.
  - `block_in`: `flight_id, time, lat, lon, fuel_lb, fuel_gal, shutdown_time, shutdown_fuel_lb, block_time_s`.
    Position and fuel are taken at the set, and `shutdown_*` when the last engine stopped.
  - `flight_interrupted`: `flight_id, reason`.
  - `flight_id` is the block-out time (`2026-11-22T14:00:05.000Z`).
  - Times in `data` are the moment of the brake change; the line's `ts` is when it was written.
  - The airport isn't resolved; the app finds it from lat/lon (OurAirports, D-017). That also covers diversions.
- Why: Fuel at the set is the block-in fact. Fuel after shutdown is what is left in the tanks for the next
  flight's fuel check (recorder.md, "Fuel tracking"). Giving both lets the app choose. One flight is open at a
  time, so its start time is a unique ID.
- Alternatives considered: A GUID flight ID. Fuel at block in only. Looking up the nearest airport in the recorder.

## D-044 — Lost session ends the open flight as interrupted (until milestone 3)
- Date: 2026-11-22
- Status: Superseded by D-046 (the rule stays, and is now permanent; there will be no resume)
- Decided by: Claude
- Area: recorder
- Decision: When the sim session ends (`sim_quit`, `sim_process_gone`, `too_many_errors`, `handshake_timeout`) or
  the recorder exits (`recorder_exit`) with a flight open, `flight_interrupted` is logged after
  `sim_disconnected`. The detector then forgets everything: the flight, any candidate, the brake baseline and the
  landed state. There is no resume yet.
- Why: State is in memory only in milestone 2. Keeping stale state across a reconnect could turn a new session's
  first samples into a false block out or block in. D-009 wants interrupted flights kept and resolved in the app,
  and the recorder may resume them. Milestone 3 adds persistence and decides the resume rules.
- Alternatives considered: Keeping the flight open across a reconnect with no persistence. It would be lost
  anyway if the recorder restarted.

## D-045 — Ground flicker and invalid stretches in block detection
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22) (its "Open flights" bullet is answered by D-046)
- Decided by: Claude (from the milestone 2 code review)
- Area: recorder
- Decision:
  - **Dropping candidates:** a block-out candidate is dropped only by a brake set, and a block-in candidate only
    by a release. A sample with `SIM ON GROUND` false doesn't drop either one. Block out is still only confirmed
    on a sample that is on the ground.
  - **Invalid stretches:** when the junk filter rejects a sample (main menu, loading screen) and no flight is
    open, the detector forgets the brake baseline and any block-out candidate. So the next valid sample, e.g. a
    newly loaded flight with the brake off, is not a release. That stops it from becoming a block out at the
    load time with PMDG's default fuel.
  - **Open flights:** an invalid stretch doesn't change an open flight. What should happen to an open flight when
    Dave goes to the main menu or loads another flight is open, and is a question for Dave.
- Why: The review found that one flicker sample between the push release and 10 m would lose the whole flight. A
  flicker between the gate set and engine shutdown would leave it open. It also found that brake state survived
  a trip to the main menu.
- Alternatives considered: Re-baselining an open flight too. That could miss a brake set made during the gap and
  leave the flight stuck open.

## D-046 — The recorder never resumes a flight; the main menu ends it
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: recorder, app
- Decision:
  - The recorder never picks up an old flight. A flight that ends without block in is logged as
    `flight_interrupted`, and that is final. Dave then discards it or completes it in the web app (D-009).
  - This applies when the sim session is lost (quit, crash, kill), when the recorder exits, **and when Dave exits
    to the main menu** with a flight open. Dave only goes to the main menu to change aircraft, restart a flight or
    quit, so a flight is always over by then.
  - Turnarounds happen in the sim: after block in, Dave either exits to the main menu, or deboards, refuels,
    boards, restarts the engines and flies the next flight from the same gate. Several flights are often chained
    in one sim session.
- Why: Resuming adds rules and persisted state for a case that never happens in Dave's flying, and the web app
  can already handle an incomplete flight.
- Alternatives considered: Persisting the open flight and resuming it after a recorder restart or sim reconnect
  (the old milestone 3 plan). Ending an open flight only if the position jumps when the next flight loads.
- Replaces: D-044's "until milestone 3", D-045's open question about open flights, and the resume wording in
  `docs/recorder.md`.

## D-047 — Leaving the flight is detected from the Sim stopped state
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: When the sim's `Sim` system state changes to stopped and a flight is open, log `flight_interrupted`
  with reason `sim_stopped` and reset the detector as for a lost session (D-044). This covers exiting to the main
  menu, restarting a flight and Escape → Quit. A stop with no flight open also resets the detector.
- Why: D-046 says leaving the flight ends it. In the 2026-11-22 logs every exit to the main menu logged
  `sim_stopped` within about 1 s. It never appeared while flying, in the Escape menu (pause flag 8) or in active
  pause (flag 4). The first junk sample sometimes came about 60 s after the exit.
- Side effect: force-terminating MSFS also logged `sim_stopped`, about 5 s before the process was gone. So a sim
  kill (and maybe a crash to desktop, not yet seen) is reported as `sim_stopped`, not `sim_process_gone`. Both are
  interrupted flights that Dave resolves the same way (D-009), so the reason isn't used to tell them apart.
- Alternatives considered: The first junk sample (`onInvalidSample`), which is late and could be a one-off glitch
  at the gate. `Pause_EX1` flag 1 (`full`), which arrives at the same moment but is a pause flag rather than the
  flight state.

## D-048 — A flight left open by a killed recorder is closed on the next start
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: At startup, after the single-instance check (D-037) and `recorder_started`, scan up to 7 daily log
  files (`events-YYYY-MM-DD.jsonl`), newest first. In the newest file with any `block_out`, `block_in` or
  `flight_interrupted` line, the last one decides: a `block_out` means the flight was left open, so log
  `flight_interrupted` with its `flight_id` and reason `recorder_crash`, and say so on the console. Lines that
  don't parse are skipped.
- Why: A killed recorder or a power cut writes no `flight_interrupted`, and CLAUDE.md says a flight must never be
  silently dropped. Doing it after the mutex means a second copy can't close a running copy's flight. Seven files
  covers a long flight across UTC midnight and a restart days later, without reading years of logs.
- Alternatives considered: Leaving it to the web app to treat an unended `block_out` as interrupted. Persisting
  the open flight in a state file.
- Known gap: if the sim is still in that flight after the restart, the next brake release followed by 10 m of
  taxi opens a new flight there. That needs the brake to be set at some point: either already set when the
  recorder restarts, or set later (e.g. a stop on the taxiway). The main menu or the session end then interrupts
  it. Only possible after a recorder crash, so it's accepted. Seen in the 0.3.0 sim test, where the brake was set
  before the kill.

## D-049 — Block events whose write failed are held and retried
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: `block_out`, `block_in` and `flight_interrupted` go through an `EventOutbox`. A failed write is held,
  with a console warning showing the event's JSON, and retried about every 5 s (at each reconnect try, 10–40 s,
  while waiting for the sim), oldest first; a new event waits behind held ones. At exit the outbox is flushed once more, and anything still held is printed to stderr as `LOST:`.
  The line's `ts` is when it was finally written; the event's own times are in `data` (D-043). Telemetry and
  connection events are not retried.
- Why: "Nothing may be lost" (CLAUDE.md), and the milestone 2 review deferred this. Block events exist only in
  memory, so a failed write lost the flight with only a stderr line.
- Alternatives considered: A console warning only. A separate fallback file.

## D-050 — Qt UI test builds between recorder milestones 3 and 4
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: Before milestone 4, build two throwaway Qt 6 + QML test builds to decide whether BlockTime becomes one
  native Windows app instead of the recorder plus a local web app (D-001). Test 1: a Qt shell running the recorder
  core on its own thread, a dark-only theme and a live flight panel. Test 2: a post-flight route map (live position
  is a bonus), a fleet list from SQLite and a side menu. Afterwards Dave decides, and milestones 4–8 are adjusted. Qt comes from
  the official installer, not vcpkg. D-001 and D-004 stay in force until then. Full context:
  `docs/qt-ui-test-context.md`.
- Why: Dave wants the lightest possible app next to the sim and a polished, FlyHub / Sim Toolkit Pro style
  dark-only UI. Qt is the lightest option but means slower UI work and less fluent help from Claude, so a real build
  answers the question better than a guess.
- Alternatives considered: Rails + React + Postgres (dropped: needs WSL2, and Dave won't run a VM while flying);
  C# + .NET (heavier, recorder rewrite); a native shell with WebView2 + React (Chromium-level memory); deciding
  without a test.

## D-051 — Test builds get their own branch
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: build
- Decision: Amends D-038. Milestone work still goes straight to `main`. A test build that exists to evaluate an
  option gets its own branch (the Qt UI test is `spike/qt-ui`). If it's kept, it gets the missing tests and a code
  review on the branch, then is merged. If not, the branch is deleted. Either way, what was learned goes into the
  decision log. Merge `main` into the branch now and then while it's open.
- Why: Trying something out and then merging or pruning it is exactly what branches are for, and it keeps
  throwaway code off `main`.
- Alternatives considered: A `spikes/` folder on `main` (throwaway code on `main` while it's being judged).
- Note (2026-11-22): Dave named the branch `qt-ui-spike` instead (D-052).

## D-052 — The Qt test app is built inside the recorder project
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: build
- Decision: On the branch `qt-ui-spike`, the Qt app is one more target (`blocktime-app`) in `recorder/CMakeLists.txt`.
  Its C++ is in `recorder/src/`, its QML in `recorder/qml/`, and the existing presets build it, so Qt is a normal
  requirement of the one build. Qt comes from the installer kit through the cache variable `BLOCKTIME_QT_DIR`
  (default `C:/Qt/6.12.0/msvc2022_64`, or `%BLOCKTIME_QT_DIR%`). The console recorder stays as a second target
  during the test. Dave also named the branch `qt-ui-spike` (D-051 said `spike/qt-ui`).
- Why: If Qt wins there is one app and one build, so the test is built that way from the start and can be merged as
  it is.
- Alternatives considered: An `app/` subfolder with an on/off option and its own presets (Claude's first plan). A
  top-level `app/` with its own build.

## D-053 — The recorder loop is a library with an observer
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: recorder
- Decision: The loop that was in `main.cpp` is now `Recorder::run()` (`recorder/src/recorder.{h,cpp}`). It reports
  everything through a `RecorderObserver` (`onStarted`, `onLine`, `onConnection`, `onTelemetry`, `onBlockEvent`).
  With `sim_connection.cpp` and the single-instance mutex (`single_instance.{h,cpp}`), it forms the static library
  `blocktime-sim`. The console recorder and the Qt app both use it. The app runs it on a `std::jthread`, and its
  observer only posts copies to the GUI thread with queued calls. Closing the window stops and joins the thread,
  so the clean exit (an open flight is interrupted with `recorder_exit`, then `recorder_stopped`) still happens.
- Why: One copy of the loop, so the app's log is exactly the recorder's log, and the logic stays plain C++ with no
  Qt in it (the context doc's rule: QML only displays).
- Alternatives considered: Copying the loop into the app. Making the loop a QObject.

## D-054 — QML look: Basic style, one Theme singleton, Segoe UI Variable, dark only
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: app
- Decision: Qt Quick Controls' **Basic** style, the one meant to be fully re-skinned. Every colour, size and font is
  in the `Theme` singleton (`recorder/qml/Theme.qml`); components never hard-code them. The font is Segoe UI
  Variable (Windows 11's system font, nothing to bundle) with tabular figures for numbers.
  `QStyleHints::setColorScheme(Dark)` also makes the Windows title bar dark. No continuous animations; the only
  timer is the 1 s block clock while a flight is open.
- Why: Dave wants a polished, FlyHub / Sim Toolkit Pro style and dark only, at the lowest CPU cost.
- Alternatives considered: The Material or Fusion styles (harder to make look like our own). Bundling Inter.

## D-055 — QML hot reload in debug builds
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: app
- Decision: In debug builds, a URL interceptor maps the module's `qrc:/qt/qml/BlockTime/<name>.qml` to
  `recorder/qml/<name>.qml`. A file watcher reloads the window about 200 ms after a `.qml` file is saved. The
  reload clears the singletons, so Theme changes show too. The recorder thread and the event feed keep running.
  Each QML file has an explicit `import BlockTime`, because a file loaded from the source folder can't otherwise
  see the module's C++ types. A failed reload shows a small error window, so the app can still be closed (and the
  recorder still stops cleanly). Release builds only use the QML compiled into the exe.
- Why: The change → see-it loop is a pass criterion. Without a rebuild, a QML change shows in about 1.5 s.
- Alternatives considered: Qt Creator's QML Preview (ties UI work to Qt Creator). Rebuilding for every change.

## D-056 — windeployqt after every app build
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: build
- Decision: A POST_BUILD step runs `windeployqt` (`--qmldir recorder/qml --no-translations --no-system-d3d-compiler
  --no-opengl-sw --no-compiler-runtime`) on `blocktime-app.exe`. The exe then runs from `build\x64-*\` without Qt on
  PATH.
- Why: Dave starts the app from PowerShell or Explorer; it has to find Qt's DLLs and QML plugins next to it.
- Alternatives considered: Putting the Qt `bin` folder on PATH. An install step.

## D-057 — The app has a --demo mode
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-22)
- Decided by: Claude
- Area: app
- Decision: `blocktime-app.exe --demo` fills the panel with made-up cruise values and an open flight. It doesn't
  start the recorder and writes no log.
- Why: UI work shouldn't need a 20-minute MSFS load to see a filled-in screen. It also gives Dave a screen to react
  to before flying.
- Alternatives considered: Replaying a recorded log into the panel (more work, and better left until a later UI
  test needs it).

## D-058 — Sim freezes don't count toward phase-detection holds
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave + Claude
- Area: recorder
- Decision: Phase detection (milestone 4) times its debounce holds and other timers only while the sim is
  sending messages. Any silence from the sim (no messages at all, as tracked for `sim_unresponsive`) adds
  nothing, however short. The recorder itself keeps logging freezes as facts (`sim_unresponsive` /
  `sim_responsive`, D-028) and does nothing else about them; the debrief can report them from the log.
- Why: On Dave's KSAN departure (2026-11-22, Qt UI test 1) MSFS froze for 51 s at 2,500 ft while loading scenery,
  with sim time stopped (the aircraft moved about 1 s worth across the gap). Dave sees this regularly near KSAN.
  Timing a 30–60 s hold by the clock would let a freeze after a level-off fake a sustained level-off.
- Alternatives considered: Timing holds by the wall clock (a freeze fakes a hold). Counting samples (telemetry
  is sent on change, so a sample count isn't a steady clock). Using a sim-time SimVar (not checked yet; the
  silence the recorder already measures is enough).

## D-059 — Map tiles: CARTO Dark Matter through Qt Location, key in a local settings file
- Date: 2026-11-22
- Status: Accepted for the provider (Dave chose CARTO Dark Matter, 2026-11-22); the details below are approved by Dave on 2026-11-28
- Decided by: Dave + Claude
- Area: app
- Decision: The route map (UI test 2) is Qt Location's `osm` plugin with CARTO Dark Matter raster tiles,
  `https://basemaps.cartocdn.com/rastertiles/dark_all/%z/%x/%y.png?key=<key>`, passed as
  `osm.mapping.custom.host`. The key is `carto_key` in `%LOCALAPPDATA%\BlockTime\settings.json`, never in the repo,
  never printed. Tiles are cached in `%LOCALAPPDATA%\BlockTime\tiles\<hash of the URL>\`, capped at 100 MB on
  disk (16 MB memory, 32 MB texture cache), and files older than 30 days are deleted at startup. Qt's own
  copyright box is hidden and CARTO's credit line is drawn in the theme's colours. The plugin is told not to fetch
  Qt's provider list. Without a key, the track is drawn on the plain dark background.
- Why: Dark tiles match the dark-only UI, and CARTO's free non-commercial tier (5 million tiles a month, key by
  email link, no account) is far more than this app needs. The 30-day limit, the visible credit line and our own
  User-Agent are CARTO's terms. A per-URL cache folder stops a wrong key's "API KEY REQUIRED" tiles (served with
  HTTP 200) from outliving a fixed key, since Qt's cache file names don't include the URL.
- Alternatives considered: Stadia Smooth Dark (smaller free tier, needs an account); no tiles; MapLibre Native Qt
  (more polished, heavy dependency); a local provider file for the osm plugin (works, but not needed).

## D-060 — The Flights screen reads flights back from the event log
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23); the tracks superseded by D-301 (stored in the database)
- Decided by: Claude
- Area: app
- Decision: `loadFlightHistory` rebuilds flights and their tracks from the last 30 daily log files, read oldest to
  newest as one stream, every time the list loads (at startup and after every block event). There's no flight
  database in this test. Tracks drop samples within 25 m of the last kept point and are evenly thinned to at most
  2,000 points; distance and highest altitude use every sample first. A block_out while a flight is open closes it
  as interrupted with reason `unclosed`.
- Why: The log is already the record of every flight (D-008), so this needs no new storage format. A day of
  flying loads in 35–41 ms, fast enough for the GUI thread.
- Alternatives considered: A flights table in SQLite (the real app's job if Qt wins).

## D-061 — UI test 2's data layer: SQLite through vcpkg sqlite3, in plain C++
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: app
- Decision: `FleetStore` (in `blocktime-core`) uses the sqlite3 C API from vcpkg (3.54.1, static), not Qt SQL.
  The database is `%LOCALAPPDATA%\BlockTime\blocktime.db` with a **test schema** (`user_version` 1, one
  `airframes` table), seeded on first run with N818SX, N916SX and six made-up airframes covering `design.md` §3's
  types. The Fleet screen adds each tail's flights and block hours from the flight history. `--demo` opens it too.
- Why: Airline data in plain C++, tested with GoogleTest, survives a UI change if QML ever disappoints. SQLite was
  already the plan for the app's database (D-004).
- Alternatives considered: Qt SQL's built-in `QSQLITE` driver (no new dependency, but ties the data layer to Qt).
- Note (2026-11-22, from the merge review): the Fleet screen's flights and block hours count only the last 30 daily
  log files, so they can go down as old files drop out. A real "hours flown" needs a stored total. And
  `blocktime.db` (user_version 1, made-up airframes) is already on Dave's disk: the real airline schema must
  recognise user_version 1 and discard or migrate it, so the made-up tails never mix with real data.

## D-062 — Side menu: Live, Flights, Fleet
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: app
- Decision: A 200 px sidebar runs the full window height with the brand mark at its top and one entry per page
  (Live, Flights, Fleet), the selected one marked by an accent bar. The header above the page shows the page name,
  the connection pill and Open log folder. Icons are Segoe Fluent Icons glyphs (SpeedHigh EC4A, History E81C,
  Airplane E709), a Windows 11 system font. The window opens at 1300 × 760 (minimum 1100 × 600) so the Live page
  keeps test 1's width.
- Why: A side menu between screens is part of what makes it feel like FlyHub / Sim Toolkit Pro. A system icon
  font means nothing to bundle or license.
- Alternatives considered: Tabs along the top; bundled SVG icons.

## D-063 — BlockTime is one native Qt app
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: BlockTime becomes **one native Windows app** in C++20 with Qt 6 and a QML interface. The recorder runs
  on its own thread inside it (D-053), and the app runs the airline too. Supersedes D-001 (two programs), D-004
  (local web app with SQLite) and D-007 (visuals in the web app). What carries over:
  - It runs only on Dave's PC, with no hosting and no login.
  - Airline data lives in one SQLite file, reached through the sqlite3 C API in plain C++ (D-061).
  - Airline logic lives in plain C++ libraries tested with GoogleTest. QML only displays.
  - The event log is still written first and stays the record of every flight (D-008). The app reads it back
    (D-060).
  - The Node/TypeScript web app (`/webapp`) is dropped. Where older decisions say "the web app", read "the app".
- Why: both Qt UI tests passed every criterion (`docs/qt-ui-test-context.md`):
  - **In flight:** at most about 70 MB and 0.3% CPU with the map opened, against limits of 100 MB and 1%.
  - **The look:** Dave: "beautiful and exactly what I was looking for".
  - **Change loop:** working QML screens with about four one-pass fixes per test, and a 1.5 s hot-reload loop.
  - **The route map:** Qt draws a dark post-flight route map.
- Alternatives considered: the recorder plus a local Node/TypeScript web app in a browser (D-001, the previous
  plan); C# + .NET; a native shell with WebView2 + React.
- Still to settle before the merge (D-051): the repo layout for one app, whether the console recorder stays,
  tests and a code review on the branch, and reworking milestones 4–8.

## D-064 — One app, one build, at the repo root
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: build
- Decision: Before `qt-ui-spike` is merged, the project moves from `recorder/` to the repo root: `CMakeLists.txt`,
  `CMakePresets.json`, `vcpkg.json`, `src/`, `qml/` and `tests/` sit next to `docs/`. The empty `webapp/`
  placeholder is removed. The build runs `cmake --preset ...` from the root. The move uses `git mv`, so each file
  keeps its history.
- Why: with one app (D-063) there's one build. A folder named `recorder/` holding the whole app would mislead, and
  moving before the merge means `main` gets the final layout in one step.
- Alternatives considered: merging with `recorder/` and moving later.

## D-065 — The console recorder is dropped
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: `blocktime-recorder.exe` (the console front end, `main.cpp`) is removed. The Qt app is the only program.
  The recording code itself stays as the `Recorder` library (D-053), and the single-instance lock (D-037) stays so
  two copies of the app can't both record.
- Why: one program to maintain. The app already records exactly as the console recorder did (D-053), and it
  passed two sim flights.
- Alternatives considered: keeping it as a fallback and smoke-test tool.

## D-066 — The app is BlockTime.exe, version 0.4.0
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: build
- Decision: With the move to the root (D-064), the CMake project is `blocktime` 0.4.0 (also in `vcpkg.json`). The app
  target stays `blocktime-app`, but its file is `BlockTime.exe` (`OUTPUT_NAME`). The window title is "BlockTime",
  the sidebar shows "v0.4.0", and the map's User-Agent is `BlockTime/0.4.0 (open source)`. `recorder_started`
  events now say `"version": "0.4.0"`. The SimConnect client name stays "BlockTime Recorder", since the recorder is
  still the part that talks to the sim.
- Why: the first release of the one app (D-063) deserves its own version and a plain name. 0.3.0 was the last
  console recorder.
- Alternatives considered: keeping 0.3.0 until a feature milestone; renaming the target as well (more churn in
  CMake, for the same file name).

## D-067 — Last-resort errors go to errors.log
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: app
- Decision: The app sends `std::cerr` to `%LOCALAPPDATA%\BlockTime\errors.log`, or `%TEMP%\BlockTime-errors.log` if
  that can't be opened (`ErrorLog`, append-only, flushed after every write, one `--- BlockTime <version> started
  <UTC>` line per run). `BridgeObserver` writes every error line (`LOST:` events, D-049) there at once on the
  recorder thread, as well as posting it to the event feed. The errors `EventLog` and `SimConnection` print land
  there too. Qt messages pass through a handler that replaces the CARTO key with `<key>`.
- Why: the merge review found that a windowed app has no console. `LOST:` lines are made while the app shuts down,
  after the event loop ends, so they were never shown, and D-049's last resort left no trace. With the console
  recorder dropped (D-065), stderr needed a home.
- Alternatives considered: returning held events from `Recorder::run` to show before exit (the window is already
  closing); `OutputDebugString` only (invisible without a debugger).

## D-068 — The Flights list loads on a worker thread
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: app
- Decision: Amends D-060. `FlightListModel::reload()` runs `loadFlightHistory` on a `std::jthread` and swaps the
  result in on the GUI thread. A reload asked for mid-load runs again when it ends, so the newest block event is
  always included. Destroying the model stops a running load at once (`loadFlightHistory` takes a `std::stop_token`).
  The Flights page says "Loading flights..." until the first load ends. `reloadBlocking()` keeps a synchronous path
  for tests.
- Why: D-060 judged the GUI thread fast enough from one day of log (35–41 ms). The merge review pointed out that 30
  days of 1 Hz telemetry is far more; a synthetic 30 days of 4-hour flights (450,000 lines, 218 MB) took 4.8 s,
  which would freeze the window at startup and after every block event.
- Alternatives considered: caching parsed results for closed daily files (complex, since a flight can span files and
  thinning needs every sample; still worth doing later if the CPU burst matters); a faster telemetry parser.

## D-069 — Milestones work toward the complete flight flow
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: From here on, every milestone works toward the complete flight flow in `design.md` section 13: New
  Flight, planning, the matching check, the live dashboard, the arrival gate, the summary and the turnaround. The
  MVP is that flow working end to end.
- Why: "That's the core of this app and everything else depends on that. If we get that right the rest of it falls
  into place." (Dave)
- Alternatives considered: finishing recorder milestones 4–7 first, then the airline.

## D-070 — Plans come from a pre-filled SimBrief dispatch page, with SayIntentions runways
- Date: 2026-11-22
- Status: Accepted (the polling is superseded by D-101: a button imports the plan)
- Decided by: Dave
- Area: app
- Decision: Before planning, the app fetches both airports' ATIS from SayIntentions (`getWX`) for the active
  runways. It then opens SimBrief's dispatch page pre-filled (origin, destination, airframe, `origrwy`, `destrwy`,
  loads). Dave edits the route if he wants and presses Generate. The app polls the latest OFP and takes the first
  one generated after the page opened that matches origin and destination.
- Why: Dave prefers the dispatch page so he can enter his own route. It needs no SimBrief API key (the popup API
  FlyHub uses needs one, and its key is meant to stay on a server). SayIntentions' runways keep the plan in line with
  what ATC will use.
- Alternatives considered: SimBrief's API popup (needs an approved key); fetching whatever plan Dave last made.

## D-071 — A flight is only recorded when the sim matches the planned flight
- Date: 2026-11-22
- Status: Superseded by D-088 (the registration check became an aircraft type check; the mechanism stays)
- Decided by: Dave (rule), Claude (mechanism)
- Area: recorder, app
- Decision: The aircraft's registration must be the planned airframe's and it must be at the planned origin,
  otherwise the brake release doesn't open a flight and the dashboard shows "Not recording" with the reason.
  Mechanism (Proposed): the app gives the recorder the planned flight; without one, or on a mismatch, the recorder
  logs `block_out_refused` with the reason instead of `block_out`. Origin radius starts at 3 km.
- Why: Dave: "It should absolutely check I am in the correct aircraft type by registration and am loaded at the
  origin airport."
- Alternatives considered: recording every flight and letting the app reject it later (a rejected flight would
  still show up in the log as a flight).

## D-072 — Interrupted flights are discarded
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: Supersedes D-009's "complete" option. A flight that ends without block in is deleted as if it never
  happened: no resume (D-046), no completing it in the background. The aircraft stays where it was, and the flight
  earns no money and adds no fuel, hours or leg-template data. Its GSX services are dropped too. The app shows a
  short notice that it was discarded. The recorder still logs `flight_interrupted`.
- Why: Dave: resuming in the sim is "a horrible experience I simply won't bother to do", and completing it in the
  background would credit flying that didn't happen.
- Alternatives considered: D-009 (discard or complete, user's choice).

## D-073 — GSX service events
- Date: 2026-11-22
- Status: Accepted; the "Turnaround and Boarding" line superseded by D-136, the checklist refined by D-135. State
  values confirmed by the probe flights
- Decided by: Dave + Claude
- Area: recorder, app
- Decision: The recorder reads GSX Pro's service states (catering, refuelling, boarding, deboarding, departure /
  pushback, passenger counts) from L:vars through SimConnect, from the first valid sample in a flight whether or
  not a flight is open, and logs each change as `gsx_service`. Read only. The app shows each used service with
  start and end times; if none was completed before pushback, one "Turnaround and Boarding" line appears before
  "Pushback initiated". "Ready for Shutdown or Turnaround" shows on deboarding complete, with an informational
  checklist (engines, brake, deboarding, beacon/strobe/seatbelt, APU).
- Why: Dave wants start and stop times for each service in the flight log and on the live dashboard.
- Alternatives considered: writing loads to GSX (not needed; loads go through SimBrief).
- To verify: the state values (1 available … 6 completed, from community tools) and which PMDG switches are readable,
  in probe flights.

## D-074 — The app assigns the arrival gate through SayIntentions
- Date: 2026-11-22
- Status: Accepted (fallbacks confirmed by Dave, 2026-11-22); timing and runway source superseded by D-141; the
  closest-to-runway pick superseded by D-155
- Decided by: Dave (rule), Claude (fallbacks)
- Area: app
- Decision: Mid-flight the app picks a gate and asks SayIntentions to assign it (`assignGate`). Order: preferred
  gates for the airport from config; otherwise the right size and type closest to the arrival runway. Passenger
  flights use gates; freighters and charters use ramps. Parking spots come from the sim's facility data.
  Proposed: if no ramp fits, any ramp that fits, then a gate; size is the spot radius against the family's wingspan.
- Why: Dave wants gates assigned for him, and "freighters and charters shouldn't be parked at gates".
- Alternatives considered: a random gate that fits; letting SayIntentions choose.

## D-075 — Rotations are unlocked by flying their legs
- Date: 2026-11-22
- Status: Superseded by D-307 (a rotation is a complete journey; its legs' numbers are that journey's). Was: Accepted (fuel scaling confirmed by Dave, 2026-11-22)
- Decided by: Dave (rule, family), Claude (template details)
- Area: design
- Decision: A rotation can be assigned for background flying only after Dave has flown every leg in it, in that
  direction, in the same family (any 737 or any 777). Only completed flights count. Each leg's template comes from
  Dave's flights (first flight sets it, later ones refine it, a little random variation in the background). Times
  carry across the family. Proposed: fuel uses the configuration's learned burn, corrected by Dave's actual-versus-
  plan burn on that leg.
- Why: Dave: "so that you don't build a rotation that you aren't willing to fly yourself and also so that data can
  be collected and used as a template for simulating the background flights on that rotation."
- Alternatives considered: unlocking whole rotations by flying them in order (could mean 40+ hours before
  assigning a long 777 loop); matching by exact configuration or variant (Dave chose family).
- Note: Claude earlier suggested scaling fuel from "that airframe's own SimBrief plan", but background legs have no
  SimBrief plan (plans need Dave to press Generate), so that was replaced by the configuration's learned burn.

## D-076 — MVP setup comes from config files
- Date: 2026-11-22
- Status: Partly superseded by D-242 and D-244 (airplanes and fleets leave `airline.yaml`; the airline identity stays)
- Decided by: Dave
- Area: app
- Decision: For the MVP, the airline identity, fleets and leased airframes are set in hand-edited config files. A
  settings screen comes later.
- Why: "That makes more sense for an MVP." (Dave)
- Alternatives considered: first-time setup screens in the MVP.

## D-077 — Thin slice first: milestones 4–10 to the MVP
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Milestones 4–6 make the whole flight flow work in a plain form (airline foundation; New Flight and plan;
  record the planned flight with a plain summary). Milestones 7–10 deepen it (phases and stages; GSX; gates;
  procedure capture and Claude's debrief). The MVP is done after milestone 10. Money, including the monthly lease
  charge, works from milestone 4. Details in `docs/roadmap.md`; replaces the old recorder milestones 4–7.
- Why: "Like in real life it's better to have working software fast than complete software slow." (Dave) It also
  leaves room for new ideas during the deepening. "The money has to work in the MVP." (Dave)
- Alternatives considered: finishing the recorder first; building each step of the flow completely in order.

## D-078 — Database design rules
- Date: 2026-11-22
- Status: Accepted (the time representation is left to milestone 4's plan)
- Decided by: Dave (principles), Claude (SQLite specifics)
- Area: data
- Decision: The airline database follows proper relational design: normalised with atomic columns, primary keys,
  `UNIQUE` natural keys, foreign keys with explicit delete rules (and `PRAGMA foreign_keys = ON`), no
  code-enforced polymorphism, `STRICT` tables with `NOT NULL` and `CHECK` constraints, indexes on foreign keys and
  queried columns, integer cents for money, write-once history, one transaction per multi-table change, and
  numbered migrations. The full list is in `CLAUDE.md` ("Database"); the schema is documented in
  `docs/database.md`.
- Why: Dave: "proper sql database design is important to me. Proper indexing, keys, relations, atomic fields,
  avoiding anti-patterns such as polymorphism that is enforced by code and not by the db."
- Alternatives considered: a looser schema with JSON columns; letting code enforce relations.

## D-079 — Airport data is imported once, filtered
- Date: 2026-11-22
- Status: Accepted
- Decided by: Claude, agreed by Dave
- Area: data
- Decision: OurAirports' airports and runways are imported once into the database, filtered to airports with a
  runway the fleet could plausibly use, and refreshed manually now and then. The app queries them as needed.
  Parking spots and runway layout come from the sim just in time (D-074).
- Why: OurAirports only publishes whole-world CSV files (about 15 MB); filtered, it's a couple of MB on disk and
  nothing in memory. New Flight needs the destination's runways and distance before the sim is involved.
- Alternatives considered: fetching airports just in time (no per-airport source exists).

## D-080 — Money lines are rounded to the nearest $5 when posted
- Date: 2026-11-22
- Status: Accepted (passenger fares rounded per passenger instead: D-257)
- Decided by: Dave + Claude
- Area: data, app
- Decision: Every money line (each income and cost line of a flight, each lease charge, each ledger entry) is
  rounded to the nearest $5 when it's created, and the rounded amount is what's stored (integer cents, always a
  multiple of 500, D-078). Rounding applies to the line, not the unit (150 fares of $127.50 make one line, then
  rounded). Halves round up ($2.50 → $5). Totals are sums of the stored lines, so what's shown always adds up.
  Display: summary tiles and the cash figure use short forms ($1.4M, $382.5k, $12.48M); the ledger and summary
  lines show full amounts.
- Why: Dave wants a cleaner interface as numbers grow. Rounding when posted, not only on screen, keeps "the money
  has to work" true: lines always add up to their totals. Nearest, not always up, keeps the books neutral.
- Alternatives considered: rounding only for display (lines wouldn't add up); always rounding up (small upward
  drift on every line).


## D-081 — Database times are ISO 8601 text in UTC
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: data
- Decision: UTC instants are stored as `TEXT` `YYYY-MM-DDTHH:MM:SSZ` (whole seconds), calendar dates as
  `YYYY-MM-DD`, each with a `CHECK` on the shape. This settles the time representation D-078 left open.
- Why: Readable in a database browser, the same shape as the event log, and sorts correctly as text.
- Alternatives considered: integer Unix seconds (compact, unreadable without converting).

## D-082 — The catalog is a template; the database is the source of truth
- Date: 2026-11-22
- Status: Accepted (the identity exception is approved by Dave on 2026-11-28); the copy at lease superseded by D-304 for everything but the lease rate (the layout owns seats, holds, weights and limits)
- Decided by: Dave (rule), Claude (details)
- Area: data, app
- Decision: When an airframe is leased (from `airline.yaml`, D-076), its type's and configuration's values from the
  catalog are copied into the database with it. (Refined by D-093: types are refreshed from the catalog; the lease's
  rate, seats and holds are what's copied. By D-091 a leased plane is an airplane.) From then on the database owns the airframe: location, fuel and
  status change only through the airline's own processes, and catalog or config edits never change an airframe
  already leased (editing or removing it in config logs a warning to `errors.log`). Proposed: the airline's name,
  ICAO code and callsign follow the config on every start, since they have no history behind them; starting cash
  is posted once.
- Why: Dave: "the config serves as a template for that airframe ... the db remains the source of truth, the
  airframe config just provides initial data."
- Alternatives considered: config owns the airframes and removing one returns its lease; removal ignored but
  config re-read for other fields.

## D-083 — Lease affordability now, fleet slots in milestone 6
- Date: 2026-11-22
- Status: Accepted; the monthly lease charges superseded by D-284 (the month and catch-up details were approved by Dave on 2026-11-28)
- Decided by: Dave (scope), Claude (details)
- Area: app
- Decision: Milestone 4 enforces design.md §5: an airframe whose first month costs more than the cash on hand isn't
  leased (tried again at the next start), and a month that can't be paid returns the airframe (`airframe_return`,
  reason `unpaid`) instead of charging it. Slots (§6) wait for milestone 6, when hours are stored. Proposed: a lease
  month starts on the `leased_on` day each month, or the month's last day if shorter; due months are charged in
  date order across all airframes, each posted at its due date; `UNIQUE (airframe_id, period_start)` makes a
  double charge impossible.
- Why: "The money has to work in the MVP." Slots need stored hours, which milestone 6 adds.
- Alternatives considered: slots now (one airframe until hours exist); both rules after the MVP.

## D-084 — Airport time zones from an airport dataset, joined on ICAO
- Date: 2026-11-22
- Status: Accepted (the dataset and the filter are approved by Dave on 2026-11-28)
- Decided by: Dave (approach), Claude (dataset, filter)
- Area: data
- Decision: Supersedes the time zone part of D-017. Each airport's IANA time zone comes from mwgg/Airports
  (`airports.json`, about 29k airports keyed by ICAO, with a `tz` field), joined to OurAirports on the ICAO code.
  Airports without a zone aren't imported. Local times use the C++ standard library's time zone support (MSVC
  reads Windows' own time zone data), so no extra library. Proposed import filter: `large_airport` or
  `medium_airport`, not closed, a 4-character ICAO code, an open paved runway of at least 4,000 ft, and a zone.
- Why: Loads (milestone 5) and the curfew depend on local departure time. A lookup by ICAO is small; deriving zones
  from coordinates needs timezone-boundary-builder's polygons (about 100 MB to process).
- Alternatives considered: boundary polygons; estimating from longitude (wrong across most borders).
- Note: the repository shows an MIT licence at the top level; the import task checks the LICENSE text covers
  `airports.json` before the data is used. OurAirports' terms are checked in the same task.

## D-085 — Schema patterns for the airline database
- Date: 2026-11-22
- Status: Superseded by D-090
- Decided by: Claude
- Area: data
- Decision: Subtypes are exclusive by schema: the supertype has `kind` with a `CHECK` and `UNIQUE (id, kind)`, each
  subtype a fixed `kind` and a composite foreign key to it (airframes: passenger/freighter; ledger lines: opening
  cash/lease charge, later flight lines). Cash is the sum of the ledger, never stored. One airframe row is one lease
  (re-leasing a returned registration isn't in the MVP). Connections use `foreign_keys = ON`, `journal_mode = WAL`
  and `synchronous = FULL`. Full detail in `docs/database.md`.
- Why: D-078 asks for polymorphism the database enforces; a stored balance could disagree with its lines.
- Alternatives considered: triggers to enforce subtypes (harder to read); a balance column updated with each line.

## D-086 — The Qt test's database is set aside, and real migrations start at 2
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: data
- Decision: A `blocktime.db` with `user_version` 1 (D-061's test schema) is renamed to `blocktime.test-schema.db`
  and a new database is built. The real schema's first migration is number 2.
- Why: The made-up tails must never mix with real data (D-061 note); renaming keeps the file in case anything in it
  is wanted, and numbering from 2 means a version can't mean two different schemas.
- Alternatives considered: deleting the file; migrating its rows (they're made up).

## D-087 — Registration and SimBrief airframe are entered per airframe
- Date: 2026-11-22
- Status: Partly superseded by D-242 (the registration and SimBrief ID come from a screenshot, not `airline.yaml`), then superseded by D-304 (one SimBrief profile per layout, not per airplane)
- Decided by: Dave
- Area: data, app
- Decision: Dave enters each airframe's registration in `airline.yaml` when leasing it, and sets the same
  registration in a custom SimBrief airframe made for it. That SimBrief airframe's ID is entered per airframe too;
  it isn't part of the catalog's configuration template.
- Why: The sim's registration (ATC ID) comes from the livery, and Dave can't make a livery for every registration.
- Alternatives considered: one livery per registration (too much work); one SimBrief airframe per configuration
  (the OFP would carry the wrong registration).
- Note: D-071's registration check couldn't work with shared liveries; D-088 replaces it with an aircraft type check.

## D-088 — The matching check compares aircraft type and origin
- Date: 2026-11-22
- Status: Accepted (how the sim's type is read is open until the probe)
- Decided by: Dave
- Area: recorder, app
- Decision: Supersedes D-071. A flight is only recorded when the sim's aircraft is the planned airframe's **type**
  (737-600, 737-800, 737-800 BBJ2, 777-300ER…) and it's at the planned origin. The registration isn't checked.
  D-071's mechanism stays: the app gives the recorder the planned flight, and a mismatch logs `block_out_refused`
  (reasons `no_planned_flight`, `wrong_aircraft_type`, `wrong_airport`) and shows "Not recording" with the reason.
  Origin radius starts at 3 km.
- Why: The sim's registration comes from the livery, and Dave can't make a livery for every registration (D-087).
  The type check still catches loading into the wrong aircraft.
- Alternatives considered: origin only (nothing would stop a 777 flight being recorded against the BBJ2).
- Open: which SimVar tells the PMDG variants apart (`TITLE`, `ATC MODEL`, `ATC TYPE`, or something else) isn't
  known. A probe logs them on Dave's next flights, at the latest in milestone 6's sim tests, before the check is
  built. The value to match then goes on `aircraft_type` (`database.md`).

## D-089 — Belly cargo is chosen per flight and per rotation
- Date: 2026-11-22
- Status: Accepted (the preview details are approved by Dave on 2026-11-28)
- Decided by: Dave (rule), Claude (preview details)
- Area: design
- Decision: Spare belly cargo on passenger flights isn't a fixed property of the configuration. Dave chooses it on
  each free flight in New Flight, and each rotation has its own belly cargo setting for its background legs. A
  configuration only says whether it **can** carry belly cargo; the BBJ2 can't. Built in milestone 5 with the loads.
  Proposed: the cargo is rolled once when the flight is set up, and the option only adds or removes it in the
  preview, so switching it can't re-roll the passengers. The option starts on. A rotation leg Dave flies himself
  uses the rotation's setting.
- Why: Dave: "carrying belly cargo should be an option tied to the rotation for bg flights and as an option when
  creating a free flight." The BBJ2 carries no belly cargo.
- Alternatives considered: a fixed sells-belly-cargo flag per configuration (design.md §3 before this).

## D-090 — Database rules are applied for what they protect
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave (principle), Claude (the schema changes)
- Area: data
- Decision: Supersedes D-085. The database rules (D-078) are applied for their intent: stopping real bugs such as
  relations the database can't check, ambiguous NULLs, contradictory rows and money counted twice. Structure added
  only to satisfy a rule's wording is dropped. In the schema this means: passenger and freighter airframes share one
  `airframe` table, with no subtype tables or composite keys; whether a plane flies passengers, VIP/charter or cargo
  is the `role` of its **type** (`airliner`, `executive`, `freighter`), which also decides belly cargo (D-089);
  cabins hang off `airframe`, and only the lease code and its test keep freighters without them. In the ledger, a
  `lease_charge` is its own fact pointing at its `ledger_line`, with `UNIQUE (airframe_id, period_start)` kept
  because a double charge is a real money bug; categories are a lookup table, since the list grows and SQLite can't
  alter a `CHECK`. Cash is still the sum of the ledger, and the connection settings stay (`foreign_keys`, WAL,
  `synchronous = FULL`). The principle is written into `CLAUDE.md`.
- Why: Dave: the earlier design was "too complicated and designing around a rule rather than questioning the rules
  intent." The flags that differ between passenger planes and freighters are a plain "no" for the other kind, not
  NULLs, and they belong to the type anyway.
- Alternatives considered: D-085's exclusive subtypes (enforces "no cabins on a freighter" in the schema, at the cost
  of three tables and composite keys against a bug one code path can't realistically make).

## D-091 — Airframes are templates; leased planes are airplanes
- Date: 2026-11-22
- Status: Accepted
- Decided by: Dave
- Area: design, data
- Decision: An **airframe** is a template in the catalog: a type in one configuration (737-800 two-class). An
  **airplane** is one leased plane made from an airframe, with its own registration, SimBrief airframe, location and
  fuel. The database's tables are `airplane`, `airplane_cabin`, `airplane_hold` and `airplane_return`, and an
  airplane stores the `airframe_name` it was made from. "SimBrief airframe" keeps SimBrief's own meaning (a saved
  aircraft profile; each airplane has one, D-087). Earlier entries that say "airframe" for a leased plane mean an
  airplane; the specs are updated, and the code's names change when milestone 4 replaces the Qt test's
  `FleetStore`.
- Why: Dave: "They are like a class and the airplane is the object, if talking in software terms."
- Alternatives considered: "airframe" for the leased plane (design.md §3 before this).

## D-092 — Airframes will be managed in the app after the MVP
- Date: 2026-11-22
- Status: Partly superseded by D-243 (the catalog becomes shipped data files rather than moving into the database)
- Decided by: Dave
- Area: app
- Decision: The settings screen that follows the MVP (D-076) also manages the catalog: aircraft types and airframes
  are created and edited in the app rather than in YAML. The catalog then moves into the database; airplanes already
  leased keep the values copied when they were leased (D-082). Until then the catalog stays a hand-edited YAML file.
- Why: Dave: "at some point I will want to be able to manage airframes in the app, not through a config file."
- Alternatives considered: building it before the MVP (the roadmap keeps settings after the flight flow, D-077).

## D-093 — Schema review: four simplifications
- Date: 2026-11-22
- Status: Accepted
- Decided by: Claude, agreed by Dave
- Area: data
- Decision: Applying D-090 to the whole draft: (1) no `airline` table; name, ICAO code and callsign are read from
  `airline.yaml` on every start until the settings screen (D-092), and starting cash is still an `opening_cash`
  ledger line. (2) No `runway` table; `airport.longest_runway_ft` holds the longest open, paved runway, the only
  value the runway check needs. (3) Airports don't point at the import that wrote them; `airport_import` is just a log
  of when imports ran. (4) `aircraft_type` is reference data refreshed from the catalog at every start, instead of
  copied once at the first lease, so a second airplane of an edited type doesn't get stale values. Lease rate, seats
  and holds are still copied onto each airplane (D-082). Also folded in: a lease's end is `returned_on` and
  `return_reason` on `airplane`, not a separate table.
- Why: Each removed piece stopped no bug the code could realistically make; the copy-once types caused one.
- Alternatives considered: keeping runways for later milestones (the sim provides runway layouts there).

## D-094 — Airports come in through a console tool, from files Dave downloads
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: data, build
- Decision: `blocktime-import.exe <folder>` reads OurAirports' `airports.csv` and `runways.csv` and mwgg/Airports'
  `airports.json` from a folder, filters them (D-084) and upserts them into the airline database. Dave downloads
  the files with the README's PowerShell line and runs the tool again to refresh. Columns are found by header name;
  the ICAO code is `icao_code` when the file has it, else `gps_code`. An ICAO code that appears twice keeps the
  airport with the longest runway.
- Why: The app needs no network code or progress screen for a once-in-a-while job, and a console shows the counts.
  The parsing lives in `blocktime-core` with tests.
- Alternatives considered: the app downloading the files itself on first start (Qt Network, an async state on
  screen); bundling filtered data in the repo (stale, and a few MB of data in git).

## D-095 — yaml-cpp reads the config files
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: build
- Decision: `catalog.yaml` and `airline.yaml` are read with yaml-cpp (0.9.0, MIT, from vcpkg) into plain structs in
  `blocktime-core`, validated there. Errors name the file and line ("airline.yaml line 12: ..."); one shared helper
  (`config_yaml`) does that for both readers. Money in the files is in whole dollars, multiples of $5.
- Why: Mature, simple API, and it reports line numbers, which matters for hand-edited files (Review Focus 1 of the
  milestone 4 plan).
- Alternatives considered: rapidyaml (faster, but speed doesn't matter for two small files); JSON config (no
  comments, harder to edit by hand).

## D-096 — Lease settlement details
- Date: 2026-11-22
- Status: Superseded by D-284 (no monthly lease charges)
- Decided by: Claude
- Area: app, data
- Decision: `founded_on` in `airline.yaml` dates the opening cash, and no lease may start before it. A new
  airplane's first month is a lease event like any other month, so one pass settles everything in date order
  (ties by registration), one transaction per month. Affordability is the cash as of the month's date (lines
  posted at or before it). Config airplanes whose `leased_on` is still ahead are leased when the day comes, even
  while the app is open. A month that can't be paid returns the airplane on that date, and it's never charged
  again. Rare back-dated cases (adding an airplane leased before lines already posted) aren't rechecked.
- Why: Charging missed months on their real dates keeps the books true when the app was closed (design.md §8's
  rule for money events), and "cash as of the date" is what the airline actually had then.
- Alternatives considered: charging missed months on the day the app opens (books dated wrong); checking
  affordability against today's cash (a later income could pay for an earlier month).

## D-097 — The Fleet table drops its flight and hour counts until milestone 6
- Date: 2026-11-22
- Status: Superseded by D-241 (the table goes)
- Decided by: Claude
- Area: app
- Decision: The Fleet table shows registration, type, airframe, fleet, location, fuel and status. The flights and
  block hours that D-061 counted from the event log are gone, along with the Qt test's `FleetStore`.
- Why: The count matched the sim's registration (ATC ID) to the airplane's, which no longer holds (D-087), and
  counting the last 30 days of log made totals drop over time (D-061 note). Milestone 6 stores hours per flight.
- Alternatives considered: keeping the counts until milestone 6 (they'd show 0 for every real airplane).

## D-098 — Review fixes: database robustness for milestone 4
- Date: 2026-11-22
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude (from the milestone 4 code review)
- Area: data, app
- Decision:
  - Every connection sets a 5 s busy timeout, so the app's minute tick and `blocktime-import` wait for each other
    instead of failing. A transaction whose `BEGIN` fails writes nothing; the caller reports the error.
  - A `blocktime.db` at `user_version` 1 that has an `airplane` table is a real airline whose version an older
    BlockTime (0.4 and older, D-061's `FleetStore`) overwrote: the version is put back to 2 and a notice says so. Only
    a version-1 file without that table is the Qt test's database and is set aside (D-086).
  - One new airplane that can't be leased (its SimBrief airframe already belongs to a leased airplane, or the insert
    fails) is a notice for that airplane only; every other lease still settles.
  - The minute tick resets the Fleet and Money models only when it changed something, so the views don't jump back
    to the top every minute.
  - The "Can't afford" notice says to set a later `leased_on`, since affordability is the cash as of that date (D-096).
- Why: The review found that a stale older build could hide the real airline, that one bad airplane stopped all
  lease charges, and that a failed `BEGIN` let a lease month be written without its `lease_charge` row (which would
  charge it again).
- Alternatives considered: refusing to open a version-1 file with airline tables (safer, but needs a manual fix);
  retrying a busy transaction in a loop (the busy timeout already waits).

## D-099 — MVP code is for Dave, not production
- Date: 2026-11-23
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Until the MVP is done, BlockTime only has to work for Dave. Code that reads the hand-edited config files
  (`airline.yaml`, `catalog.yaml`) gets the happy path only: no drift warnings, no extra validation, no edge-case
  fixes. Dave keeps the files correct. Tests and error handling go to what can go wrong in a real flight (the sim,
  network calls, money). Written into `CLAUDE.md`.
- Why: Dave: "there's little point in putting a lot of error handling and edge case fixes for stuff that is just a
  placeholder until later editions." The config files give way to screens after the MVP (D-076, D-092). "It does not
  have to be 'production ready' and 'safe for use by everyone' during the MVP stage."
- Alternatives considered: milestone 4's approach (line-numbered errors, drift warnings). Already built, so it stays,
  but it isn't extended.

## D-100 — Airplane limits: airframe defaults, overridable per airplane
- Date: 2026-11-23
- Status: Superseded by D-242 (every limit comes from the airplane's SimBrief screenshot)
- Decided by: Dave
- Area: data, app
- Decision: The values New Flight needs before any SimBrief plan exists are stored with each catalog airframe as
  defaults: minimum runway, MLW, passenger weight, bag weight and max payload (MZFW − empty weight). An airplane in
  `airline.yaml` may override any of them. They're copied onto the airplane when it's leased, like seats and holds
  (D-082). An airplane leased before milestone 5 gets its airframe's defaults at the next start. Later edits in
  `airline.yaml` are ignored (D-099: no warning). For the settings screen (D-092): leasing pre-fills the airframe's
  defaults, and changing any of them blanks the SimBrief airframe ID, because the SimBrief airframe has to match;
  Dave makes a new one in SimBrief and pastes its ID in.
- Why: Dave: "default values should be stored with the airframe. when leasing, the fields are pre-filled but I have
  the ability to override them specifically for the airframe." SimBrief has no airframe API, and the OFP's weights
  come too late for the preview and the runway check.
- Alternatives considered: typing them per airplane only (retyped for every plane of a configuration); taking them
  from the first OFP (too late for the runway check and the first preview).
- Note: Claude first said passenger weight wasn't needed; it is, to cap cargo at max payload.

## D-101 — The plan comes in with an "Import Active SimBrief Plan" button
- Date: 2026-11-23
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: Supersedes D-070's polling. After pressing Generate on SimBrief, Dave clicks **Import Active SimBrief
  Plan**. The app fetches the latest OFP once per click and stores it if it belongs to the planned flight. The
  dashboard shows "Waiting for plan" until then.
- Why: SimBrief asks apps to fetch the OFP only in response to a user action and may block apps that poll
  (`docs/notes/simbrief-api.md`). Dave: "just have a button I can click."
- Alternatives considered: fetching when the app window regains focus (still automatic, and could fire many times);
  polling on a timer (against SimBrief's rules).

## D-102 — The flight number is typed for each flight
- Date: 2026-11-23
- Status: Superseded by D-106 (a default number per airplane)
- Decided by: Dave
- Area: app
- Decision: New Flight has a flight number field (1–4 digits), empty each time, which Dave fills in. The dispatch
  page gets `airline` (the airline's ICAO code) and `fltnum`; SimBrief builds the callsign from them.
- Why: Dave's choice.
- Alternatives considered: an editable suggested next number; automatic numbers only.

## D-103 — The planned flight is current state in the database
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: data
- Decision: Planning writes a `planned_flight` row with its rolled loads (passengers per cabin class and a cargo
  total), the locked fuel price, the runways from the ATIS, and later its imported SimBrief plan (`simbrief_plan`,
  with the OFP's JSON kept verbatim). Bags and the weight per hold aren't stored: they follow from passengers × bag
  weight and the airplane's holds. One planned flight at a time: New Flight is disabled while one exists, and
  **Cancel flight** deletes it (free, design rule 2). It isn't history; milestone 6 turns a flown one into a `flight`.
  Importing again replaces the stored plan.
- Why: The plan must survive an app restart between planning and flying. Deleting an unflown plan loses no fact.
- Alternatives considered: one planned flight per airplane (the dashboard would have to choose which to show).

## D-104 — Preview and pricing details
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23), except the rates as code constants, superseded by D-107: they go
  in a config file; and the fuel line's en-route burn, superseded by D-223
- Decided by: Claude
- Area: app
- Decision:
  - The cost and fare rates of design.md §10–12 are constants in one place in the code (`pricing.h`). The fuel price
    is `fuel_price_per_100lb` in `airline.yaml` (optional, default $41), read at start and locked on the planned
    flight.
  - Before a plan exists, the preview uses the great-circle distance and an estimated block time (distance ÷ the
    type's cruise speed + 30 min) and shows "+ fuel". Once a plan is imported, the dashboard's estimate uses
    SimBrief's block time and en-route burn instead. Distances stay great-circle for fares and ATC.
  - Day or night loads go by the origin's local time when New Flight opens (7:00–18:59 is day).
  - An executive type (the BBJ2) always pays VIP crew and catering rates. A delivery flight pays fuel, landing fee,
    ATC, pilots and maintenance: no gate, handling, flight attendants or catering.
  - Each money line is computed in cents and rounded to $5 (D-080); totals add the rounded lines.
  - Landing weight near MLW: the dashboard warns when the plan's estimated landing weight is 95% of MLW or more.
- Why: The rates are tuned rarely, and a config section for them would be placeholder code (D-099). The rest fills
  gaps the design leaves open.
- Alternatives considered: rates in a config file (design.md's long-term wish; it can come with the settings screen).

## D-105 — ATIS runways and the import check
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23). The runway choice (the first of SI's list) is superseded by D-270.
- Decided by: Claude
- Area: app
- Decision:
  - One `getWX` call for both airports, when Dave presses Plan flight. The origin runway is the first of
    `active_runways_departing`, and the destination's the first of `active_runways_arriving`. Either falls back to
    `active_runway`, and then to none (SimBrief chooses). A single-digit runway gets a leading zero (9R → 09R).
    Without keys, or after an error or an 8-second timeout, planning continues without runways and says so.
  - An imported OFP is accepted only if its origin, destination and airframe (`aircraft.internal_id`) are the
    planned flight's, its units are pounds, and it was generated after Plan flight was pressed (with 5 minutes'
    allowance for clock differences). Otherwise nothing is stored and the dashboard says why ("The latest SimBrief
    plan is KBFI–KSEA; this flight is KBFI–KSAN").
- Why: The live getWX answer has these fields while the documented `active_runway` is missing
  (`docs/notes/sayintentions-api.md`). The import check catches forgetting to press Generate, which would otherwise
  import yesterday's plan for the same route.
- Alternatives considered: comparing the OFP's passenger count with the rolled loads (the app's loads count anyway).
- Note (Dave, 2026-11-23): an airport whose ATIS text is empty still gets SayIntentions' computed runways. That
  guess is likely what its ATC will use, so it's kept rather than leaving the runway to SimBrief.

## D-106 — Each airplane has a default flight number for free flights
- Date: 2026-11-23
- Status: Accepted (storage confirmed by Dave, 2026-11-23)
- Decided by: Dave (rule), Claude (storage)
- Area: app, data
- Decision: Supersedes D-102. Each airplane has a **default flight number** for its free flights, unique across the
  airline, and New Flight pre-fills it (still editable). Rotation legs (after the MVP) each carry their own flight
  number, so KSAN–KSLC on a rotation is always XLY1414, and no airplane default or rotation leg shares a number.
  Proposed storage: `flight_number` per airplane in `airline.yaml`, set into `airplane.free_flight_number` (1–4
  digits, a unique index) at every start rather than copied once, since it's only a default and each planned flight
  keeps its own number. Uniqueness against rotation legs is enforced when rotations are built.
- Why: Dave: "whenever I'm flying the BBJ2 in-sim I know that my flight number will always be, for example, 8,
  unless I'm flying a leg of a rotation."
- Alternatives considered: typing it every time (D-102); copying it once at lease time like the limits (changing it
  would then need the settings screen).

## D-107 — Fare and cost rates live in a config file
- Date: 2026-11-23
- Status: Accepted (layout confirmed by Dave, 2026-11-23; built in milestone 6)
- Decided by: Dave (rule), Claude (layout)
- Area: app
- Decision: Supersedes D-104's "rates are constants in the code". The fare and cost rates of design.md §10–12 (fares,
  cargo rate, charter rate and minimum, landing, gate, handling, GA services, ATC, catering bands, cargo handling,
  crew and maintenance per hour, the VIP multipliers) live in a config file, so Dave can tune them without
  rebuilding. A settings screen may edit them later. Proposed layout: a `rates.yaml` in `%LOCALAPPDATA%\BlockTime\`
  with a commented example in `config/`, holding the fuel price too (moved from `airline.yaml`), and read whenever
  New Flight opens, so a change applies to the next flight without restarting. A planned flight keeps the fuel price
  it was planned with.
- Why: Dave: "I want to be able to fiddle with them without having to rebuild the app every time."
- Alternatives considered: constants in `pricing.cpp` (D-104); a section in `airline.yaml` (mixes the game's prices
  with the airline's identity and fleet).

## D-108 — An interrupted flight keeps its planned flight
- Date: 2026-11-23
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: When a flight is interrupted and discarded (D-072), the planned flight stays: same loads, same SimBrief
  plan. Live goes back to "Waiting for sim" with a notice ("KBFI–KSAN interrupted and discarded"), so Dave can
  reload and fly it again, or Cancel flight.
- Why: Dave's choice. Being forgiving (design rule 2): a crash doesn't cost the planning work.
- Alternatives considered: deleting the planned flight too, so New Flight starts again with new loads.

## D-109 — Settled money: actual block time and fuel added; the rest as previewed
- Date: 2026-11-23
- Status: Accepted; "rates as they are at settlement" superseded by D-222 for accepted flights
- Decided by: Dave
- Area: app
- Decision: At settlement, pilots (and their count), flight attendants and maintenance use the real block time.
  Fuel is the fuel added (block-out fuel − fuel on record, never below 0) at the planned flight's locked price.
  Fares, cargo, charter, landing fee, ATC, gate, handling, GA services and catering are as previewed: the planned
  distance and the plan's block time, even after a diversion. Rates come from `rates.yaml` as it is at settlement
  (D-107).
- Why: Dave's choice. The preview stays honest (design rule 1), and the costs that depend on how the flight went
  follow what happened.
- Alternatives considered: every line locked to the preview except fuel.

## D-110 — The fuel check: 300 lb of slack, at the brake release
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Dave + Claude
- Area: recorder, app
- Decision: A release is refused (`fuel_below_record`) when the sim's fuel is below the airplane's fuel on record
  minus **300 lb**. The fuel on record after a flight is the block-in event's `shutdown_fuel_lb` (when the last engine
  stopped), not the fuel at the brake set. A delivery (0 on record) is never refused.
- Why: design.md §11 says fuel can't be removed. 300 lb covers about an hour of APU at the gate and rounding when
  loading fuel through the PMDG CDU or EFB (Dave). The shutdown fuel is what's actually left in the tanks.
- Alternatives considered: 100 lb (a long turnaround on the APU would be refused); 1,000 lb; checking at block-out
  confirmation instead of at the release.

## D-111 — The Flights screen lists the database's settled flights
- Date: 2026-11-23
- Status: Accepted (supersedes D-060 for the list; the tracks still come from the log); the tracks superseded by D-301
- Decided by: Dave
- Area: app
- Decision: Flights lists the settled flights from the `flight` table, newest first. Each opens the same summary
  as Live shows after block in: money lines, total and route map. The track is still rebuilt from the event log by
  `flight_id`. Interrupted flights don't appear.
- Why: Dave's choice. Discarded means "as if it never happened" (D-072), and the money belongs with the flight.
- Alternatives considered: leaving the log-based list until later.

## D-112 — The aircraft type is matched by its sim folder
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23; BBJ2 still to see in the sim)
- Decided by: Claude
- Area: recorder, data
- Decision: Resolves D-088's open question. Each catalog type has a `sim_folder` (`PMDG 737-800BBJ2`), copied to
  `aircraft_type.sim_folder`. The sim's aircraft is the folder that holds the loaded `aircraft.cfg` (the
  `AircraftLoaded` path). A type matches if the folder equals its `sim_folder` or starts with it plus a space,
  ignoring case. So `PMDG 777-200ER GE` is a 777-200ER, and `PMDG 737-800BBJ2` is not a 737-800.
- Why: In Dave's Community folder, each PMDG variant has its own SimObjects folder (`PMDG 737-600`, `PMDG 737-800`,
  `PMDG 737-800BBJ2`, `PMDG 737-800BCF`, `PMDG 777-200ER` and its GE/PW/RR folders, `PMDG 777-300ER`, `PMDG 777F`).
  Every Soxxly livery has a `base_container` pointing at its variant's folder. The 2026-11-22 logs show MSFS reporting
  the base folder's `aircraft.cfg` for the Soxxly 737-800 livery. `TITLE` comes from the livery, and `ATC MODEL` is
  `B738` for the BBJ2 too, so neither tells the variants apart. Still to confirm in the sim: the same holds for the
  BBJ2 (the first milestone 6 test).
- Alternatives considered: `TITLE` patterns (livery-dependent); `ATC MODEL` (same for the 737-800 and the BBJ2);
  a list of folders per type (a table for what one prefix rule covers).

## D-113 — Settling reads the flown flight back from the log
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: app, recorder
- Decision:
  - `block_out` carries the `planned_flight_id` it was matched against.
  - The app settles the planned flight when the log has a `block_out` with that id, logged after the flight was
    planned, followed by its `block_in`. It checks on every block event and once at startup.
  - `flight.log_flight_id` is `UNIQUE`, and pairs already settled are skipped, so a flight is never settled twice.
  - The arrival airport is the imported airport nearest the block-in position, at any distance.
- Why: The log is written first and is the record (D-008, D-060). Reading it back means a crash between block in and
  settling loses nothing. The "after it was planned" rule matters because SQLite can reuse a deleted planned flight's
  row id. Diversions to an airport outside the import are rare (4,265 airports kept), so a radius would only add a
  failure case.
- Alternatives considered: settling from the observer's in-memory event (lost if the app dies before settling);
  a radius around the airport with an error when none is found.

## D-114 — Hours are counted from the flights; slots are enforced
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: data, app
- Decision: Dave's hours are the sum of block times over the `flight` table; no stored total. The sketch's
  `pilot_hours` (and D-061's note about stored totals) meant "stored in the database, not counted from 30 days of
  log". Flights are kept forever, so the sum is that. Every flight is Dave's until background flying exists. Fleet
  slots (D-083) are enforced at lease time from these hours: a new airplane waits, with a notice, while the fleet
  (airplanes not returned) fills every slot.
- Why: A stored total would be derived data that could disagree with the flights (D-078).
- Alternatives considered: a `pilot_hours` running total updated at each settlement.

## D-115 — Milestone 6's flight tables
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: data
- Decision: Schema 4 adds:
  - `flight`: one settled flight, written once. It holds the planned and arrival airports, the block times, three
    fuel figures (on record, out, in) and the locked fuel price.
  - `flight_cabin`: passengers per class.
  - `flight_plan`: a copy of the imported `simbrief_plan` row.
  - `flight_money_line`: each line points at its `ledger_line`, like `lease_charge`.
  - 17 new `ledger_category` rows.

  The planned flight is deleted in the same transaction. Block time and fuel added aren't stored; they follow from
  the columns.
- Why: The planned flight is current state (D-103) and the flight is history. Copying the plan keeps each table
  simple. One shared plan table pointed at by both would need either nullable keys or a manual delete on Cancel.
- Alternatives considered: a `simbrief_plan` row referenced by both `planned_flight` and `flight`; storing block
  seconds.

## D-116 — A --probe mode for milestone 6's test flights
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude
- Area: recorder
- Decision: Started with `--probe`, the recorder also logs:
  - GSX's L:vars (`probe_gsx`);
  - PMDG SDK data for the switches in `docs/notes/pmdg-variables-from-spad.md` (`probe_pmdg_737`, `probe_pmdg_777`),
    and the matching SimVars (`probe_simvars`). This needs `BLOCKTIME_PMDG_NG3_SDK_DIR` and
    `BLOCKTIME_PMDG_777X_SDK_DIR` at build time, pointing at the headers in each PMDG package (never committed); each
    half is a stub without its header. The two headers are compiled in separate files, since both define the same
    macros;
  - the origin's and destination's runways and parking spots from the sim's facility data (`probe_facility`).

  Without the flag nothing extra is requested.
- Why: The roadmap puts the probe in milestone 6's sim tests. A flag keeps it off Dave's normal flights (the
  resource budget) and can come out once milestones 8–10 read what they need.
- Alternatives considered: a separate probe build; logging the PMDG data block as raw bytes to decode later.

## D-117 — Review fixes for milestone 6
- Date: 2026-11-23
- Status: Accepted (confirmed by Dave, 2026-11-23)
- Decided by: Claude (from the milestone 6 code review)
- Area: app
- Decision:
  - A brake release refused before the sim matched leaves "Not recording yet: set the parking brake, then release
    it" on Live until the brake is set again, since only a new release can open the flight.
  - A flight isn't settled while `rates.yaml` can't be read. Live says why, and the flight settles at the next block
    event or start once the file is fixed. (The Live estimate still falls back to the built-in rates.)
  - Cancel flight is hidden, and refused, while a flight is being recorded.
  - "No flight is planned" isn't shown over a flight's summary.
- Why: The review found that the first could lose a whole flight with no warning, the second could post permanent
  money at the wrong rates, the third could drop a flight in progress silently, and the fourth showed a warning after
  every good landing.
- Alternatives considered: the recorder reporting whether a release is armed (more plumbing for the same answer);
  settling at the built-in rates with a notice (the lines could never be corrected).

## D-118 — A pre-departure view on Live, after the MVP
- Date: 2026-11-23
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: After the MVP, Live gets a view before block out showing everything needed to set up the FMC and get
  ready for pushback, taken from the SimBrief plan and SayIntentions, and changes to the in-flight view at block
  out. Takeoff performance comes from the PMDG EFB; BlockTime shows its inputs but has no performance calculator.
  The ATIS is polled (around every 5 minutes) so the weather isn't the plan's. Charts stay in Navigraph. The view's
  name and contents are settled in a brainstorm when it is built.
- Why: Today FMC setup needs a laptop with SimBrief and Navigraph beside the sim; most of what's read off it is
  already in the plan or SayIntentions. A calculator would need Boeing performance data that isn't public, and the
  EFB already does it for the airplane being flown. Pulling charts in goes against keeping the app simple.
- Alternatives considered: reproducing SimBrief's takeoff calculator (needs unpublished data, weeks of tuning); reading
  the takeoff report from the plan (fixed at planning time, so stale when conditions change); showing charts.

## D-119 — Fuel burn estimate per airframe: entered, or learned from 3 flights
- Date: 2026-11-23
- Status: Accepted (the 10% padding, averaging all qualifying flights and counting delivery flights are Claude's,
  approved by Dave on 2026-11-28)
- Decided by: Dave + Claude
- Area: design
- Decision: Each catalog airframe has an optional fuel burn in lb per great-circle NM, entered by Dave (catalog,
  later the settings screen). BlockTime also learns one: the average burn (block-out fuel − shutdown fuel) per
  great-circle NM over all completed flights longer than 200 NM on airplanes of that airframe, delivery flights
  included, once there are at least 3. The entered value is used unless it's empty or 0; then the learned one; with
  neither, the preview shows "+ fuel cost". The settings screen shows the learned value next to the field. The
  estimate is padded 10%. Previews only: once a plan is imported, SimBrief's burn is used.
- Why: New Flight can't preview fuel cost before a plan exists. Per airframe (not per airplane), so an airplane Dave
  never flies still gets an estimate from its siblings or the entered value, and Dave doesn't have to fly every
  airframe to get one. Great-circle NM because that's the distance a preview has. 200 NM keeps out short legs,
  where taxi and climb dominate. It's only an estimate, so lb/NM plus padding is enough.
- Alternatives considered: per airplane (more to enter; a never-flown plane only gets the entered value); a fixed
  amount per flight plus lb/NM (more accurate on short legs, more machinery than a preview needs); learned only, as
  design.md section 3 first said (no estimate until 3 flights).

## D-120 — Flight predictions on Live, after the MVP
- Date: 2026-11-23
- Status: Accepted; the method refined by D-192 (now plus the plan's time from the current position)
- Decided by: Dave (idea), Claude (approach)
- Area: design
- Decision: After the MVP, Live predicts what's ahead (top of climb, top of descent, landing, gate arrival) from the
  SimBrief navlog and the recorder's position, shifting the plan's remaining times by how far ahead or behind plan
  the flight is at each waypoint passed. Taxi-in comes from the leg template. Reading the PMDG FMC's own predictions
  is checked in a probe flight first.
- Why: Dave wants to know roughly when descent starts and when he'll be at the gate. The plan and the recorder
  already have what's needed; the ahead/behind method is how airline ops does it and copes with winds.
- Alternatives considered: computing descent from altitude and distance (the 3:1 rule), which ignores the planned
  route and winds; relying on the PMDG FMC (better, if readable; unknown).

## D-121 — One Claude Code session per milestone, pushed to main at its end
- Date: 2026-11-23
- Status: Accepted
- Decided by: Dave
- Area: process
- Decision: Each milestone gets its own Claude Code session. That session plans, builds, gets Dave's sim checks and
  closes the milestone. Closing it includes pushing `main` to `origin`. The next milestone starts in a fresh session
  from the latest `docs/progress.md` entry. Work still goes straight to `main` (D-038).
- Why: When Dave questions a decision later, he can find the conversation that made it by milestone.
- Alternatives considered: one long session across milestones, which runs through several context compactions and
  is hard to search; pushing after every commit, which publishes half-finished milestones.

## D-122 — Runway and gate positions name things; they never score
- Date: 2026-11-23
- Status: Accepted (including the 40 m gate tolerance: Dave, 2026-11-23)
- Decided by: Dave (rule), Claude (gate tolerance, confirmed by Dave)
- Area: design
- Decision:
  - **Runways:** BlockTime uses the sim's runway geometry only to *name* the departure and arrival runway. It may
    log how far the roll was from the centreline, off the runway heading, or how far down the runway the touchdown
    was. That stays information for the logs and the summary. It never counts toward the flight score (D-040),
    Claude's evaluation, or anything in the airline.
  - **Gates:** the gate Dave parked at is the nearest parking spot to the block-in position, accepted up to 40 m
    away. Beyond that the summary says no gate was matched.
  - **Precision:** neither uses tight tolerances.
- Why:
  - **The sim's positions often don't match the scenery Dave sees.** An ILS CAT III autoland puts the aircraft on the
    sim's centreline, but on many airports that's visibly left or right of the painted one. A visual landing on the
    painted centreline then reads several metres off.
  - **The same applies to parking spots against the gate textures.** FlyHub penalises these deviations and gets them
    wrong, which Dave finds irritating.
  - **Naming has wide margins.** On the first probe flights the next-best runway was at least 115 m off, and parking
    spots were about 45 m apart (`docs/notes/probe-flight.md`).
- Alternatives considered:
  - scoring centreline and touchdown-zone accuracy, as FlyHub does: rejected, because it penalises flying that looks
    right in the sim;
  - a 5–10 m gate tolerance, which a scenery offset would break.

## D-123 — Milestone 7 starts logging the ATC log, the ATIS and the altimeter settings
- Date: 2026-11-23
- Status: Accepted. Dave chose what to log. Claude proposed the fetch timing and the dedupe method, and Dave confirmed
  them on 2026-11-23.
- Decided by: Dave + Claude
- Area: recorder, design
- Decision: From milestone 7 on, every recorded flight collects what milestone 10's analysis (D-040) needs, so real
  flights build up material for it.
  - **The ATC log.** SayIntentions' `getCommsHistory` serves only the current flight, so it's polled while the
    flight is open: about once a minute, and once more at block in.
    - Each call fetches the whole current flight and logs only exchanges not logged yet, because a reply can be
      written a few seconds late (`docs/notes/sayintentions-api.md`).
    - A failed call is retried at the next poll and never blocks the flight.
  - **The ATIS for the origin and the destination,** from `getWX`, during the phases where a pilot uses it, logged
    whenever it changes:
    - the origin's every 10 minutes from block out to takeoff;
    - the destination's every 10 minutes from top of descent to landing.
  - **The altimeter settings,** change-based: the captain's and first officer's setting and whether each is on STD.
    - PMDG's SDK has no baro value (only the hPa/inHg selector, and the 777's STD button), so they come from the
      sim's `KOHLSMAN SETTING MB:n` and `KOHLSMAN SETTING STD:n`.
    - Whether PMDG drives those isn't known yet. The probe logs them (`probe_altimeter`) from 2026-11-23, and
      milestone 7's first sim check confirms they follow the knob and the STD button.
  - **Scoring:** a wrong altimeter setting in the wrong phase counts in the score (design.md §14). Unlike runway
    geometry (D-122), the setting is read from the cockpit itself, not compared against the scenery.
- Why: the analysis checks the altimeter against the ATIS and the transition altitude and level, and reads the
  ATC exchanges. None of it can be fetched after the flight, so it has to be logged from the start.
- Alternatives considered: waiting for milestone 10, which would leave its analysis with no real flights to build
  and test on.

## D-124 — The phase rules' numbers, tuned on two real flights
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: recorder
- Decision: recorder.md's phase rules get these starting values (constants in `phase_detector.h`):
  - **Pushback → Taxi out:** the brake set after block out (the push's end), then 3 kt with the brake off; or 6 kt at
    any time, for a departure without a push. GSX pushes ran at about 4 kt and taxiing at up to 23 kt.
  - **Takeoff** is confirmed at 40 kt on the ground, so a fast taxi never counts. It's timed from where the
    acceleration began: walk back from the 40 kt sample while each earlier sample is at least 0.5 kt slower than
    the next. The sim has no takeoff-roll signal, and on Dave's rolling takeoffs 40 kt came 7-8 s after the roll
    began (Dave asked, 2026-11-23).
  - **Climb** once airborne at 1,000 ft AGL.
  - **Level:** indicated altitude within ±100 ft for 20 s of active time (D-058). It's reported at the nearest
    100 ft of the samples' mean, and ends more than 200 ft away.
  - **Cruise:** a level within 1,000 ft of the plan's cruise altitude. With no plan, a level above 10,000 ft held
    5 minutes.
  - **Top of descent:** VS of −500 fpm or less for 60 s, within 2 × the 3:1 distance (3 nm per 1,000 ft) of the
    destination. A descent farther out is a step down and stays Cruise. A sustained descent during Climb is Descent.
  - **Approach:** within 30 nm and below 10,000 ft, or below 3,000 ft AGL (which covers a diversion).
  - **Go-around:** +500 fpm for 10 s, 200 ft above the approach's lowest point. The next level-off returns it to
    Approach. It's logged as `phase_changed` to `go_around`.
  - **Landing** at the first sample on the ground; **Taxi in** below 30 kt.
  - **Indicated altitude** everywhere: it's what the pilot flies, and ATC's levels show as round numbers in it.
- Why: Replayed on Dave's KBFI→KPDX and KPDX→KSFO flights of 2026-11-23 (the fixtures in `tests/data`), these give
  every phase and level-off he flew. The KBFI leg's cruise at FL200 lasted only about 75 s, and an ATC level-off at
  11,000 ft lasted about 25 s, so recorder.md's suggested 30–60 s hold would miss both. 20 s gave no false
  level-offs on either flight.
- Alternatives considered: a 30 s hold (misses the 11,000 ft level-off); a vertical-speed threshold for level (noisier
  than an altitude band); true or pressure altitude (needs a new SimVar; true altitude was 300–800 ft off the
  levels flown).

## D-125 — Touchdown from sim-frame samples near the ground
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: recorder
- Decision: A second small data definition (vertical speed, on ground, AGL, G force, IAS, position) is requested
  every sim frame, only from 300 ft AGL on the way down until the touchdown is captured, or above 500 ft after a
  go-around. The touchdown rate is the vertical speed of the last airborne frame. The g is the peak in the second
  after contact. A bounce isn't a second touchdown.
- Why: The once-a-second telemetry read −118 and −182 fpm on the probe flights, but that was the last sample before
  contact, up to a second early. Sim-frame sampling for about 20 s per flight is the "fast only briefly" that
  recorder.md asks for.
- Alternatives considered: `PLANE TOUCHDOWN NORMAL VELOCITY`, not yet seen working in MSFS 2020 with the PMDG, and an
  unknown name would drop the whole request; the 1 Hz sample (too coarse).

## D-126 — The recorder names the runways, from the sim's facility data
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: recorder
- Decision:
  - **The data:** the recorder requests the runways of the planned origin and destination at connect, and when the
    planned flight changes. That's a runway-only facility request in the normal build. It logs them as
    `airport_runways`.
  - **The naming:** it names the takeoff runway at liftoff (`liftoff`) and the landing runway at Taxi in
    (`landing_runway`). The roll is the samples on the ground at 40 kt or more. A runway end fits when the roll's
    track is within 20° of its heading and its mean distance from the centreline is 75 m or less. The nearest fit
    wins; with none, the runway is `""`.
  - **The offsets** are logged as information and never scored (D-122).
  - **This replaces recorder.md's line** that matching positions to runways is the app's job. Gates stay open for
    milestone 9.
- Why: On the probe flights the four rolls were named right, 1–4 m off the sim's centreline. The next-best runway was
  at least 115 m away, so 75 m can't pick a parallel. Naming in the recorder puts the answer in the log next to the
  roll, so the analysis and the stages read one file.
- Alternatives considered: OurAirports runway ends from the database (not the sim's geometry); the app naming from
  logged runways (a second place that has to know the roll).

## D-127 — The app's web results reach the log through the recorder thread
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: app, recorder
- Decision:
  - **One writer:** the GUI thread pushes `atis` and `atc_exchange` events onto an `AppEventQueue`, and the recorder
    thread drains it into the event log on each loop, so the log keeps one writer.
  - **The events:** both carry the recorder's `flight_id`. `atc_exchange` holds SayIntentions' entry verbatim, plus
    `si_flight_id`.
  - **The dedupe:** an exchange is keyed by its `id`. It's logged when new, and again when its content has changed (a
    reply written late, D-123). A reader keeps the last line per `id`. ATIS lines are logged when the letter or the
    text changes.
- Why: Two `std::ofstream`s appending to one file from two threads can interleave lines. The queue is a few lines and
  keeps D-008's "the log first" for the web results too. Logging the entry verbatim keeps fields BlockTime doesn't use
  yet, such as `ident` and `is_acars`.
- Alternatives considered: a mutex inside `EventLog` shared by both threads; a second log file for web results (two
  files for the analysis to join); `since_id` polling (skips late replies).

## D-128 — The six stages are built from the log's events
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: app
- Decision: `FlightStages` (plain C++) builds design.md §13.5's six stages from the recorder's events. Live shows them
  in a Flight progress card while a flight is open. The phase with its sub-state ("Climb — level at 11,000 ft") is
  shown in the Flight card.
  - Altitudes read as flight levels from the plan's transition altitude (climb and cruise) or transition level
    (descent).
  - "Landed" carries the runway and the touchdown rate.
  - Pre-Departure stays empty until milestone 8's GSX services, and Arrival shows "Parked" until milestone 9's gate.
  - The summary is unchanged in this milestone.
- Why: Building from the same events the log holds means Live and a later debrief or summary read the same thing.
- Alternatives considered: a separate stage model fed by the observer (a second interpretation of the same facts).

## D-129 — Telemetry logs the true heading, for later milestones
- Date: 2026-11-23
- Status: Accepted (Dave; true rather than magnetic confirmed 2026-11-24)
- Decided by: Dave + Claude
- Area: recorder
- Decision: From milestone 7, the `telemetry` event includes `heading_true_deg`, the sim's `PLANE HEADING DEGREES TRUE`,
  with a 0.5° change threshold. It's logged only; nothing uses it in milestone 7.
- Why: Dave wants sample data in hand before the milestones that need heading. Milestone 9 could compare how he parked
  with the parking spot's heading, and milestone 10's analysis could see crab angle and pushback direction. The track
  from positions can't give these: it differs from heading in a crosswind and during pushback, and doesn't exist
  while stopped.
  - **True, not magnetic:** the sim's runway and parking headings are true, so they compare directly.
  - **No extra log lines in flight:** a sample is already written every second while the position changes.
- Alternatives considered: waiting until a milestone needs it (no real data to design with); magnetic heading (needs
  the variation to compare with the facility data).

## D-130 — Milestone 7's execution calls
- Date: 2026-11-23
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: recorder, app
- Decision: Calls made while building milestone 7 that change what Dave sees or what's logged:
  - **Approach can start from Cruise** as well as Descent. Otherwise a flight whose descent never held −500 fpm for
    60 s would go from Cruise to Landing with no Approach. The destination ATIS then starts at Approach too.
  - **Go-around:** a level confirmed during a go-around returns the phase to Approach and is shown as a level-off.
  - **Level-offs:** a level-off line on Live closes at any phase change except Descent → Approach, which is the same
    stage. The detector drops a level without an end event on a go-around or a landing.
  - **After a step climb,** a new "Cruising at FL410" line starts, so the Cruise stage always shows the current level.
  - **"Landed"** appears at the landing phase. The touchdown rate and the runway fill it in when they arrive, which
    can be a second later, or never if the fast samples are refused.
  - **A pause adds nothing to phase holds (refines D-058).** The sim keeps answering the 5 s heartbeat while paused.
    Counting those replies would let a long pause mid-climb confirm a level-off, or an early cruise, that never
    happened.
  - **The altimeter settings are two SimConnect requests** (millibars and STD), as in the probe, so a refused STD
    name can't take the millibar values with it.
  - **The Live card is `FlightProgress.qml`.** The plan's name, `FlightStages`, is already the C++ class.
- Why: each came up while building or in the whole-milestone review. They're recorded so Dave can confirm or change
  them, and so nobody undoes them by accident.
- Alternatives considered: following the plan to the letter on each point, with the gaps described above.

## D-131 — Start with two fleet slots
- Date: 2026-11-23
- Status: Superseded by D-240 (2 to start, +1 per 10 h, at most 20)
- Decided by: Dave
- Area: design
- Decision: The airline starts with two aircraft slots instead of one. The first earned slot still comes at 10 hours
  flown, and each one after costs 10 more hours than the last: slot 3 at 10 h, slot 4 at 30 h, slot 5 at 60 h, and so
  on (design.md §6). Supersedes the "start with 1 slot" part of D-083's slot rule; the rest stands.
- Why: Dave wants a second airplane, a 777-300ER, for test flights now, at about 2.6 hours flown. The game shouldn't
  make him fly 10 hours in one airplane before he can try the other family.
- Alternatives considered: an `extra_slots` line in airline.yaml (a config exception rather than a rule change);
  waiting until 10 hours.

## D-132 — Lease rates cut to about a sixth
- Date: 2026-11-23
- Status: Superseded by D-284 (the lease per block hour)
- Decided by: Dave (lower the leases), Claude (the values)
- Area: design
- Decision: Every type's monthly lease is cut to about a sixth (design.md §5): 737-600 $125k, BBJ2 $150k, 737-800
  $235k, 777-200ER $315k, 777-300ER $385k, 737-800 BCF $85k, 777F $500k. The aim is that a plane Dave flies about 15
  legs a month roughly covers its lease.
  - **N814SX** is already leased at $900k, and catalog edits never change a leased airplane (D-082). So its stored rate
    is set to $150k once, by hand, from its next month on. The lease months already charged stay in the ledger:
    history is facts.
  - The starting cash stays $5M.
- Why:
  - The first rates were set before fleet slots existed. They assumed background flights earning from the start:
    "a lease takes roughly half of a busy plane's monthly flight profit".
  - In the MVP only Dave's own legs earn. A BBJ2 VIP leg made about $10.6k (KPDX→KSFO). A 777-300ER leg is estimated
    at about $23.5k (750 nm, 70% full). At the old rates those took about 85 and 98 legs a month to cover.
- Alternatives considered: raising the starting cash (only buys time, about 8 months at $25M with both planes); both.

## D-133 — A level close to a thousand is that thousand
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave (round it when it's really close; within 90 ft), Claude (the rule)
- Area: recorder
- Decision: A level-off's altitude, the cruise level included, is its samples' mean snapped to the nearest 1,000 ft
  when within 90 ft of it (`kLevelSnapFt`), else rounded to the nearest 100 ft as before (refines D-124). The snapped
  value is also the reference the level is left from (200 ft away).
- Why: N916SX's cruise read "Cruising at FL369" while the altimeter showed 36,994 and then 37,001. The 777 crept up
  the last 100 ft at about 150 fpm, and the 20 s window's mean (36,926) held that creep. The same rule makes the KSFO
  replay's approach level 3,000 (it read 3,100 while ending at 3,000).
  - **Why 90 ft, not 150:** Claude first proposed 150 ft. On the same flight ATC assigned 8,100 ft for KSLC's missed
    approach, and Dave held it; the window's mean was 8,095. At 150 ft that would have read 8,000.
- Alternatives considered: 150 ft (turns real 100-ft levels into thousands); the window's last sample instead of its
  mean (fixed FL369 but read the 4,500 ft level as 4,600); snapping to 500s; the plan's cruise altitude when near it
  (cruise only, not ATC levels).

## D-134 — The Flight progress card spans the gate
- Date: 2026-11-24
- Status: Accepted; superseded in part by D-152, D-154 and D-180 (milestone 12: the header's pill and status lines replace the card on Live)
- Decided by: Dave
- Area: app
- Decision: Live's Flight progress card no longer shows only between block out and block in. Before block out it
  shows the next leg (Pre-Departure current, GSX services as they start) whenever a flight is planned or a service has
  run. After block in it stays under the summary with the flight's Arrival stage: Parked, Deboarding, and "Ready for
  shutdown or turnaround". It switches to the next leg at At Gate Turnaround, Done for now, or a new plan.
- Why: GSX's catering, refuelling and boarding happen before block out and deboarding after block in, when the card
  was hidden.
- Alternatives considered: the Arrival lines and checklist inside the summary card.

## D-135 — The shutdown checklist reads plain SimVars only
- Date: 2026-11-24
- Status: Accepted; superseded in part by D-154 and D-182 (milestone 12: "Ready for next flight" in the status lines, the checklist under them; the trigger is unchanged)
- Decided by: Dave
- Area: app, recorder
- Decision: "Ready for shutdown or turnaround" lists engines off, parking brake set, deboarding complete (only when GSX
  deboarding was used), beacon off and strobes off. No seat belts and no APU on either family. Beacon and strobe come
  from `LIGHT BEACON` and `LIGHT STROBE`, added to the main telemetry. Refines D-073's checklist.
- Why: The probe flights showed both SimVars follow the 737's and the 777's switches. The 737's seat belt sign and APU
  are only in PMDG's SDK data, and the 777's APU is unknown; Dave chose not to depend on PMDG's SDK for this.
- Alternatives considered: reading PMDG's SDK broadcast in normal running for seat belts and APU (milestone 10 may
  still need it for procedure capture).

## D-136 — No "Turnaround and Boarding" line
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: If no GSX service was completed before pushback, Pre-Departure simply shows as done with no lines.
  Supersedes D-073's "Turnaround and Boarding" line (design.md §13.5).
- Why: Dave: "Simply mark pre-departure complete, no other lines needed."
- Alternatives considered: the line with the gate time as its start and end; the line with no times.

## D-137 — Each flight stores its phase and GSX service times
- Date: 2026-11-24
- Status: Accepted (tables approved by Dave on 2026-11-28); the log is not deleted after 30 days, see D-224
- Decided by: Dave (store them now), Claude (the tables)
- Area: data
- Decision: Migration 5 adds `flight_phase` (each phase's start, in order) and `flight_service` (each completed GSX
  catering, refuelling, boarding and deboarding, with start and end). Phases and pre-departure services are written
  when the flight is settled. Deboarding comes after block in, so its row is added when it completes (and at startup
  if the app missed it). Flights settled before 0.9.0 get none.
- Why: Leg templates (D-075) need taxi and GSX turnaround times, and the event log is deleted after 30 days. Taxi out
  and in follow from the phases (taxi_out → takeoff, taxi_in → arrived).
- Alternatives considered: deferring with a note in the roadmap; keeping the event logs forever. Columns for taxi
  times on `flight` (would leave the other phases for a later migration). Backfilling old flights from the log
  (only one flight, N916SX's, has phase events).

## D-138 — Milestone 8's GSX rules
- Date: 2026-11-24
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude, confirmed by Dave
- Area: recorder, app
- Decision:
  - **The recorder** reads the five GSX states and the boarding and deboarding passenger totals always (not only with
    `--probe`), once a second on change. It logs `gsx_service` (`service`: catering, refuelling, boarding, deboarding,
    pushback; `state`: available, not_available, bypassed, requested, performing, completed; `time`; `passengers` for
    boarding and deboarding) on each state change. A 0 (GSX not running) is ignored, and so is a service's first
    state when it is "available".
  - **A service** starts when it reaches performing (5) and is complete when it then goes to completed (6) or back to
    available (1): boarding and pushback skip 6. Bypassed (3) or not available (2) while performing abandons it: it
    isn't shown or stored. Requested alone is not a line, and a performing service that goes back to requested stays
    running (never seen).
  - **Which leg:** catering, refuelling and boarding belong to the next block out, if they started after the later of
    the last block in and the last `sim_stopped`/`sim_disconnected`. BlockTime's own exit (`sim_disconnected`
    `recorder_exit`) doesn't count: the sim session carries on, so a restart between legs keeps the services done. Deboarding belongs to the last block in, until
    the next block out. An interrupted flight drops its services (D-072).
  - **Pushback:** the Departure line reads "Pushback (GSX)" when GSX's pushback was requested or performing at block
    out. It isn't stored as a service: the phases already time it.
  - **Ready after a late deboarding:** if GSX deboarding starts after the shutdown checks passed (the beacon goes off
    before Dave calls GSX), Ready disappears while it runs and comes back when it completes (design.md §13.5).
  - **The `arrived` phase** is stored at the block-in time: the recorder logs it just after `block_in`, which
    settling runs on.
  - **Passenger counts** are logged, not shown or stored: GSX's count is its own (285 on N916SX, which SimBrief loaded
    with 370).
- Why: Matches what the probe flights showed (`docs/notes/probe-flight.md`). Logging each state keeps the log the one
  record; the app derives spans the same way for Live and for settling.
- Alternatives considered: the requested time as the start (catering sat at requested for minutes waiting for its
  truck); logging every passenger count change (boarding logs one line every few seconds).

## D-139 — Live in three columns
- Date: 2026-11-24
- Status: Accepted; superseded in part by D-180 (milestone 12: the stages column goes; the tiles and the feed stay under the header)
- Decided by: Dave
- Area: app
- Decision: In milestone 9, the Flight progress card moves out of the full width into Live's row, so the row has
  three columns: Flight progress on the left, the flight panel in the middle, the running event log on the right.
  The planned flight header stays full width above it; the flight summary is unchanged.
- Why: The progress card only ran full width because milestone 8 put it under the header (D-134); nothing needs it
  that wide, and side by side the stages, the live data and the log all fit on screen during a flight.
- Alternatives considered: today's layout (progress full width under the header, then data and log in a row).

## D-140 — Live's flight panel: fewer cards, status tiles, Mach at altitude
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: In milestone 9, Live's flight panel changes:
  - the Aircraft card (title and registration) and the Position tile (GROUND / AIR) go;
  - Parking brake becomes a status tile: green when set, grey when released;
  - "Engines running" becomes one tile per engine, 1 on the left and 2 on the right: green when running, grey when
    not;
  - the airspeed tile switches to Mach (the sim's `AIRSPEED MACH`, shown as M.78) once Mach reaches 0.70, and back
    to knots once it drops below 0.66. The gap stops it flicking at the line in turbulence. At a 290-300 kt climb
    0.70 comes around FL220, between a 0.65 line (about FL200) and the airplane's own speed window (about FL280).
- Why: Ideas from Dave's first 0.9.0 test flight (KSLC to KLAS, in cruise): the dropped cards repeat what's shown
  elsewhere, and status reads faster as colour than as text.
- Alternatives considered: keeping today's text tiles ("SET" / "OFF", "2 / 2"). For Mach: following PMDG's MCP
  speed window (`MCP_IASMach`; ties the tile to PMDG's broadcast), a single 0.65 line (flickers at the line), 0.65
  with a gap to 0.63 (Dave chose 0.70 / 0.66 as a middle point).

## D-141 — Ask for the gate after SayIntentions picks its own
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: Supersedes D-074's timing and runway source. BlockTime waits until SayIntentions has chosen its own
  arrival gate (`assigned_gate` appears in the local flightJSON, usually in cruise). By then SayIntentions has also
  set the landing runway (`flight_plan_arriving_runway`, `atc.approach.runway`) and the runway transition, so
  BlockTime picks its gate with D-074's rules against that runway, sends it with `assignGate`, and reads the result
  back (`getParking` or flightJSON `assigned_gate`). If SayIntentions already chose the same gate, nothing is sent.
- Why: SayIntentions decides the gate, runway and transition together, well before top of descent, and only says
  the gate on the ground. Waiting for that decision gives the runway ATC will actually use. Since the gate hasn't
  been broadcast yet, Dave expects `assignGate` simply to replace it; he'll confirm on SayIntentions' status screen
  in milestone 9's sim test.
- Alternatives considered: D-074's "around top of descent or 200 nm out" with the runway from a fresh ATIS or the
  plan (the runway could differ from SayIntentions' own choice, and SayIntentions has already picked by then).

## D-142 — Approach starts at the first flap extension
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: In milestone 9, Cruise/Descent → Approach becomes the first flap extension below 10,000 ft, with
  "below 3,000 ft AGL" kept as the fallback. The "within 30 nm and below 10,000 ft" rule goes. Which flap value to
  read is checked first with a probe: whether the sim's flap SimVars (for example `FLAPS HANDLE INDEX`,
  `TRAILING EDGE FLAPS LEFT PERCENT`) follow the PMDG 737 and 777 flap levers.
- Why: On 2026-11-24's KSLC-KLAS flight, Approach started at 17:49Z, 30.2 nm from KLAS in a straight line and just
  under 10,000 ft, while Dave was still flying the arrival, not the approach. (Correction, same day: the FMC also
  showed 30 nm to go then, so the route wasn't much longer than the straight line; the trouble is that 30 nm and
  10,000 ft is a distance, not the start of the approach.) The first flap setting is when the approach actually
  starts, on any route, without PMDG's data.
- Alternatives considered: the FMC's distance to destination along the route (PMDG's `FMC_DistanceToDest_nm`; ties
  the phase to PMDG's broadcast); keeping the 30 nm rule with a smaller distance.

## D-143 — "Final approach" when lined up with the runway
- Date: 2026-11-24
- Status: Accepted (limits accepted by Dave, 2026-11-24); runway source superseded by D-145, the 1,000 ft line by D-146
- Decided by: Dave (the line), Claude (limits, accepted)
- Area: recorder, app
- Decision: In milestone 9, Live's "Final approach" line under Approach comes when the aircraft is lined up with
  the landing runway, not at 1,000 ft AGL. Proposed limits, to tune in the plan: within 10 nm of the runway
  threshold, track within 10 degrees of the runway's heading, and within 0.5 nm of its extended centreline, held
  for 10 seconds. The runway is SayIntentions' landing runway (D-141), else the plan's; its threshold and heading
  come from the airport data. Proposed: the 1,000 ft AGL `final_approach` marker stays in the log (the stabilised
  approach gate) but no longer adds a Live line, so there is one "Final approach" line, not two.
- Why: Dave wants Live to show when he's on final, which is well before 1,000 ft (about 3,000 ft AGL at 10 nm).
- Alternatives considered: keeping only the 1,000 ft line; the localizer capture (PMDG's annunciators, and RNAV
  approaches have none).

## D-144 — Flight Board and Journeys, after the MVP
- Date: 2026-11-24
- Status: Accepted (marked parts approved by Dave on 2026-11-28); the journeys' planning form and one-way legs superseded by D-298; the rest of its Journeys part superseded by D-307 (the Flight Board part stands); the board refined by D-336 and taking over adjusted by D-335
- Decided by: Dave + Claude
- Area: design
- Decision:
  - A split-flap style **Flight Board** lists background flights in the air, planes in a turnaround and each
    journey's next leg; greyed out when there's nothing. It replaces section 8's two boards.
  - Clicking a flight takes it over: a parked plane's next leg; in the air, **reset** (back to origin, Dave flies that
    leg) only more than 40 nm from the destination, or **claim**. After an At Gate Turnaround the rotation's next leg
    is queued for Dave.
  - **Journeys:** a one-way sequence of legs only Dave flies. An inactive airplane at the first origin starts it and is
    locked to it. **Pausing** keeps the journey's place and returns the airplane to Inactive; **any** airplane parked
    at that airport, of any type, resumes it. As many journeys as there are airplanes for them.
  - A planning form (Origin, Destination, Direct distance; five rows, "Add more legs..."), and a journey page with a
    map: actual tracks for flown legs, dotted great-circle lines for the rest.
  - Proposed (Claude): the airplane's state is "On journey"; each row's origin is the previous destination; airport
    names, a total, row removal and range/runway warnings on the form; rows flip only on change and never while
    recording; journey legs count toward leg templates and rotation unlocks; the unlock rule and curfew don't apply.
- Why: Dave wants to see the airline at work and step into any flight, and to fly long multi-leg trips that need
  aircraft positioned along the way (a 737 across America, a 777 over the Atlantic). Planning leg lengths in
  Navigraph is slow; the airport import already has the coordinates.
- Alternatives considered: reset only, without claim; a journey tied to one airplane or one type (any airplane makes
  positioning part of the trip); leaving the journey airplane Inactive between legs (could be put on a rotation and
  lose its place).

## D-145 — "Final approach" names whichever destination runway Dave is lined up with
- Date: 2026-11-24
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Dave + Claude
- Area: recorder
- Decision: Supersedes D-143's runway source. The recorder checks every runway end at the destination (the sim's
  runways, which it already loads for D-126) against D-143's limits and names the one Dave is lined up with: "Final
  approach, runway 26L". Close parallels go to the nearer centreline. SayIntentions' and the plan's runway aren't
  used for this.
- Why: Dave asked whether to use SayIntentions' runway (else the plan's), then check which runway he's lined up
  with, and go with that one when they differ. In every case the lined-up runway wins, and when he's lined up with
  none there is no line either way, so the expected runway never changes the answer. Checking every runway gives
  the same result with one input fewer, and it's right when ATC changes the runway late. SayIntentions' runway is
  still used where it decides something: picking the gate (D-141).
- Alternatives considered: D-143's SayIntentions-or-plan runway only (no line after a late runway change); the
  expected runway first with the lined-up one as an override (same answer, more inputs).

## D-146 — Keep a Live line at 1,000 ft
- Date: 2026-11-24
- Status: Accepted; the text superseded by D-149
- Decided by: Dave (keep it), Claude (the text, proposed)
- Area: app
- Decision: Replaces D-143's proposal to drop it. The 1,000 ft AGL `final_approach` marker keeps its Live line under
  Descent, renamed "1,000 ft above ground", next to D-143's "Final approach, runway 26L".
- Why: Dave wants both. The old text "Final approach" now belongs to the lined-up line; "stabilised gate" would be
  confusing in a milestone about parking gates.
- Alternatives considered: dropping the line (D-143's proposal); "Stabilised approach gate".

## D-147 — Milestone 9's gate rules
- Date: 2026-11-24
- Status: Accepted (Dave, 2026-11-24); kinds, preferred gates and closest to the runway superseded by D-155
- Decided by: Claude
- Area: app, recorder
- Decision:
  - **Names.** MSFS's parking name codes: 0 none, 1 Parking, 2–9 N/NE/E/SE/S/SW/W/NW Parking, 10 Gate, 11 Dock,
    12–37 Gate A–Z. Shown as "Gate E7", "Gate 46", "Parking 70". Sent to SayIntentions in short form, letters and
    digits only: "E7", "46", "70". The suffix is ignored (always 0 at KLAS and almost everywhere else).
  - **Size.** A spot fits when twice its radius is at least the type's wingspan. The wingspan is a per-type
    `wingspan_m` in catalog.yaml, not per family (a 777-300ER is 4 m wider than a 777-200ER). The BBJ2 parked at
    KSFO's D14, radius 18 m, with a 35.8 m wingspan.
  - **Kinds.** Passenger and VIP flights use gates (types 8–10). Charters and deliveries use GA ramps (2–4),
    freighters cargo ramps (5); then any ramp (2–5), then a gate. Military spots (6–7) are never picked.
  - **Preferred gates** (`preferred_gates` in airline.yaml, by ICAO, short names) apply only to gate flights, so a
    charter never lands on the airline's gates.
  - **Closest to the runway** means the shortest distance to SayIntentions' landing runway as a line from end to end;
    with no such runway, to the airport's reference point.
  - **SayIntentions' own gate** is matched to an MSFS spot by position (within 40 m, like the parked spot). If it's
    the picked spot, nothing is sent.
  - **One try per flight.** If `assignGate` answers "Unknown gate" or fails, SayIntentions keeps its own gate and
    Live says so. SayIntentions' names aren't always MSFS's: its KLAS "Terminal 3 Gate E7A" is MSFS's Gate E7, 16.6 m
    away. Milestone 9's first sim leg shows whether "E7" is accepted there.
  - **The spot list isn't logged.** It's the scenery's static data (250+ spots); the picked spot and the parked spot
    are logged. The recorder passes the list to the app through its observer.
- Why: D-074 and D-141 set the order; these are the details the plan needs, from the probe flights' spot data.
- Alternatives considered: wingspan per family (the 777s differ too much); preferred gates for every kind;
  retrying `assignGate` with SayIntentions' own spelling (no endpoint lists its names: `getAirport`'s answer is
  undocumented, so milestone 9's probe logs it once).

## D-148 — Milestone 9's recorder calls
- Date: 2026-11-24
- Status: Accepted (Dave, 2026-11-24)
- Decided by: Claude
- Area: recorder
- Decision:
  - **Flaps (D-142).** "Flaps out" is `TRAILING EDGE FLAPS LEFT PERCENT` above 1% (flaps 1 is 2.5% on the 737).
    `FLAPS HANDLE INDEX` is logged too, so the sim flights show whether either follows PMDG's lever. Telemetry also
    gains `AIRSPEED MACH` for D-140.
  - **The parked spot is a fact of the block event.** `block_out` and `block_in` carry `parking` ("Gate E7"): the
    nearest spot of the loaded airports within 40 m, or "" (D-122). The flight table stores both, NULL for "".
  - **The lined-up check (D-143, D-145)** uses the track over the ground from positions at least 150 m apart, not
    the heading, so a crab in a crosswind doesn't stop it. It runs in Descent and Approach, airborne, and once per
    approach: a go-around lets it fire again.
- Why: Each is the simplest rule the existing data supports; the sim flights check them.
- Alternatives considered: `FLAPS HANDLE INDEX` as the rule (unknown on PMDG); the parked spot worked out later from
  the block position (the app doesn't keep the spot list); the true heading for the lined-up check (off by the crab
  angle, up to 10°).

## D-149 — "Final approach" becomes "Short final" at 1,000 ft
- Date: 2026-11-24
- Status: Accepted (the form accepted by Dave, 2026-11-24)
- Decided by: Dave (the idea), Claude (the form)
- Area: app
- Decision: Supersedes D-146's text. Under Descent, "Final approach, runway 26L" runs from the lined-up check (D-143,
  D-145) until the 1,000 ft AGL `final_approach` marker, which ends it and starts "Short final", ending at touchdown.
  Without a lined-up check, "Short final" still starts at 1,000 ft. A go-around closes both. Each approach gets its own
  pair: a go-around re-arms the 1,000 ft marker and the lined-up check (fixed after the milestone 9 review).
- Why: Dave: "the 1000 ft point could change it from Final Approach to Short Final". Start and end times show both
  stretches of the approach, as the other Live lines do.
- Alternatives considered: D-146's separate "1,000 ft above ground" line.

## D-150 — The Flight Summary and the dashboard; Pre-Departure becomes Pre-Flight
- Date: 2026-11-24
- Status: Accepted (after the MVP)
- Decided by: Dave
- Area: design
- Decision: Two screens with fixed names: the **Flight Summary** (a finished flight, from Flights or at block in) and
  the **dashboard** (the Live Flight Screen, used while flying). The first stage is renamed **Pre-Flight**. The
  dashboard changes by itself with the phase of flight; once in the sim, Dave never clicks BlockTime.
- Why: The brainstorm kept mixing the two up. Dave flies with BlockTime beside the sim and doesn't want to switch to it.
- Alternatives considered: one Live page with fixed columns (D-139, today's layout).

## D-151 — The dashboard header: identity row, route arc, phase pill
- Date: 2026-11-24
- Status: Accepted (after the MVP); Claude's calls below confirmed by Dave on 2026-11-25
- Decided by: Dave + Claude
- Area: design
- Decision: A card across the top (`docs/dashboard.md`): a three-column identity row (ICAO code and flight number;
  airline name, flight, cities; block clock with block out and block in in local time, block in an estimate until
  known), a thin line, a large arc from origin to destination that acts as a progress bar coloured by altitude, and a
  full-width pill with one section per stage (grey, yellow in progress, green done). Claude's calls (confirmed): the
  marker moves by distance along the planned route; sections about equal in width; the pill's small divisions are the
  recorder's phases, never GSX or level-offs; the line sits between the identity row and the arc.
- Why: Readable at a glance while flying; the arc gives the flight a shape; equal sections keep short stages visible.
- Alternatives considered: the block clock at the pill's right end (it would shift the pill at block out; moved into the
  header instead); a two-line identity block centred above the arc; the callsign (SOCKS) in the header (left out).

## D-152 — Three status lines under the phase pill
- Date: 2026-11-24
- Status: Accepted (after the MVP)
- Decided by: Dave + Claude
- Area: design
- Decision: Three lines centred under the pill: the current line in white, the previous one smaller and light grey, the
  one before smaller and darker grey; each new line pushes the others down. Pre-Flight starts with "Preparing aircraft
  for flight", which a GSX request replaces with one shared line for every running GSX service ("Catering complete ·
  Boarding in progress"); it stays current until block out. Level-offs briefly replace the climb line. Local times.
- Why: One glance tells Dave what's happening and what just happened, without an event log on screen. One GSX line
  avoids flicker, and GSX stays optional.
- Alternatives considered: a single status line; separate lines for each GSX service; the running event log (D-139).

## D-153 — The Pre-Flight panel
- Date: 2026-11-24
- Status: Accepted (after the MVP); the clearance card depends on what SayIntentions exposes (to probe). The current
  and next frequency superseded by D-187 (moved to the in-flight panels' brainstorm), then dropped by D-191 with the
  departure frequency
- Decided by: Dave + Claude
- Area: design
- Decision: Builds on D-118. At the gate the dashboard shows a load sheet (block fuel as the total, ZFW, passengers by
  class, cargo by hold at the configuration's ratios; pounds; no CG), the departure conditions (runway from the plan,
  then the ATIS; heading, condition, wind, OAT, altimeter), the clearance (the plan's full SID matched to
  SayIntentions' SID name, initial altitude, squawk, departure frequency, taxi route, a 30-minute expiry countdown
  that disappears at block out) and the current and next frequency, which stays on the dashboard all flight.
  Squawk, departure frequency and the countdown's colours were Claude's additions.
- Why: Everything needed to set up the FMC and EFB in one place, so BlockTime is the only window open beside the sim.
- Alternatives considered: the frequencies only from OurAirports (no departure or center frequencies); showing CG
  (Dave doesn't need it).

## D-154 — At block in the header stays and the Flight Summary fills the space below
- Date: 2026-11-24
- Status: Accepted (after the MVP); supersedes part of D-134 and D-135 when built
- Decided by: Dave
- Area: design
- Decision: At block in the dashboard keeps its header, filled in, and only the panel below changes to the Flight
  Summary. The status line always becomes "Parked at gate", changes to "Deboarding in progress" only if Dave starts GSX
  deboarding, then to "Ready for next flight".
- Why: The flight's identity and timeline stay in view while the summary appears; deboarding is optional like the
  other GSX services.
- Alternatives considered: today's switch of the whole page to the summary at block in (D-134, `design.md` 13.7).

## D-150 — Milestone 9's smaller calls, and every QML size in Theme.qml
- Date: 2026-11-24
- Status: Accepted
- Decided by: Claude (calls), accepted by Dave; Dave (all sizes in Theme), Claude (the tokens)
- Area: app
- Decision:
  - Accepted as built in milestone 9: the load-in text keeps the airport name ("Load in at KLAS, Harry Reid
    International Airport, Gate E7"); status tiles read SET/OFF and ON/OFF; Live's side columns are 340 and 300 px;
    the app's events are told back to Live after they're logged; wingspans live only in catalog.yaml; an
    `assignGate` success without `assigned_gate_name` counts as an error.
  - Every size in the QML now comes from Theme.qml (D-054 applied fully): a spacing scale `gap2` to `gap14` below
    `Theme.spacing` (16), and named sizes for lines, controls, dots, tiles, tables, columns and the window. Each token
    has the value the literal had, so nothing moved. Only `spacing: 0` stays a literal.
- Why: Dave approved the calls after milestone 9's build; he asked for the sizes in Theme.qml for consistency, after
  the review found new literals.
- Alternatives considered: semantic names only, no scale (dozens of one-off names for 4, 8 and 12); leaving the
  older files' literals (inconsistent).

## D-155 — Keep SayIntentions' arrival gate unless Dave prefers another or it's too small
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave (keep SayIntentions' gate, favourite spots), Claude (the details)
- Area: app
- Decision:
  - BlockTime no longer picks from the whole airport. **SayIntentions' gate stands** unless:
    - **a preferred spot** for that airport (`preferred_gates` in airline.yaml) fits: the first one listed, unless
      SayIntentions' gate is already one of them. Preferred spots now work for every flight kind: gates for passenger
      and VIP flights, ramps (types 2–5) for charters, deliveries and freighters, so Dave can list favourite ramps too;
    - **SayIntentions' gate is too small** for the type's wingspan: then the nearest spot of the same kind (gate or
      ramp) that fits, measured from SayIntentions' gate. If none fits, SayIntentions' gate stands.
  - **A send counts only when the read-back moves.** `assignGate` can answer without an error and change nothing, so
    the result is "assigned" when `getParking` reads back a spot more than 40 m from SayIntentions' own gate and
    "ignored" when it reads back SayIntentions' own; "unconfirmed" with no read-back. Live names the gate ATC will
    give: "Arrival gate: SayIntentions' Terminal 3 Gate E7A", "Arrival gate: Gate D14 (preferred)", or "Arrival gate:
    SayIntentions' Terminal 3 Gate E7A (it didn't take Gate D14)".
  - **Where Dave parked is still the fact** (D-148): `block_in` and the flight's `arrival_parking` keep the spot he
    actually stopped at, whatever was assigned.
  - The `getAirport` probe is removed: it answered `[]` at KLAS and KSAN.
  - The 3,000 ft AGL Approach fallback stays as it is: over a ridge it starts Approach early (16 nm out at KLAS), which
    Dave accepts. Final approach and Short final are what matter.
- Why: Milestone 9's sim test. Closest to the landing runway picked KLAS "Gate 239", a mid-field stand, and KSAN
  "Parking 70", which the scenery shows as a construction zone: MSFS's parking data lists spots the scenery doesn't
  have. SayIntentions sends GA flights to charter ramps and freighters to cargo ramps, so its gate is the better
  default. At KLAS, `assignGate("239")` gave no error but SayIntentions kept E7A while Live showed Gate 239.
- Alternatives considered: keep picking but only near SayIntentions' gate (still blind to the scenery); no
  assignment at all (loses Dave's favourite spots); comparing the read-back by name (SayIntentions' names aren't
  MSFS's: "106" for Parking 70); measuring the AGL fallback from the field's elevation (Dave doesn't need it precise).

## D-156 — The debrief: BlockTime's code scores, Claude Opus 5.5 explains
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: app, design
- Decision: At settling, BlockTime's own code runs the procedure checks and computes both scores (the landing's stars
  and the 0–100). Claude (`claude-opus-5-5`, through the Messages API) gets the checks, a timeline of the flight and the
  ATC log, and writes the review: what went well, what to work on, the landing explained, and ATC compliance. Claude
  never sets a score. Supersedes D-040's "Claude returns a 0–100 score". Design: `docs/debrief.md`.
- Why: A spike on the KLAS → KSAN log (2026-11-24) wrote both versions. Code gives the same score for the same flight,
  so the running average means something, and the rules can be tested. Claude's value is in the text: reading the ATC
  log and connecting cause and effect. Dave: this also lets the scoring be tuned without paying for more Claude calls.
  Opus 5.5 over Sonnet 5.5: about $0.12–0.16 a flight against $0.06–0.08, a couple of dollars a month, for better
  reasoning.
- Alternatives considered: Claude setting the 0–100 (D-040 as written; the number drifts between runs); no Claude
  (free, but no ATC reading or insight); Sonnet 5.5 or Haiku 5.5.

## D-157 — The procedure checks; ATC compliance is information only
- Date: 2026-11-24
- Status: Accepted (Claude proposed the list, Dave accepted it)
- Decided by: Dave + Claude
- Area: app, design
- Decision: Twelve scored checks (`docs/debrief.md` section 2): beacon before pushback, seat belt sign from taxi to
  10,000 ft, taxi speed, origin altimeter, lights for takeoff, 250 kt below 10,000 ft, STD by the transition altitude,
  seat belt sign for the descent, destination altimeter, landing lights below 10,000 ft, stable at 1,000 ft AGL, strobes
  off after landing. Plus a landing section with its own rating. **ATC compliance is never scored for now**: Claude
  reports it as information. A go-around is never marked down. The score never touches money or anything else in the
  airline.
- Why: Dave: SayIntentions sometimes clears him to something wrong that he has to ignore, so compliance can't count yet.
  No penalties follows design rule 2 (D-072).
- Alternatives considered: scoring ATC compliance; letting the score affect the airline.

## D-158 — The landing gets 0 to 5 stars
- Date: 2026-11-24
- Status: Accepted (stars: Dave); the bands are approved by Dave on 2026-11-28 (Claude)
- Decided by: Dave + Claude
- Area: app
- Decision: The landing is rated in whole stars, 0 to 5, by fixed rules: bands by sink rate (240, 360, 600, 900,
  1,200 fpm), one star back at 15 kt or more of crosswind, minus one for each bounce, bank above 5°, pitch outside 0° to
  8° (737) or 7.5° (777), and speed outside VREF ±10 kt; 1.7 G caps it at 2 stars and 2.0 G at 1. Each star below 5
  takes points off the overall score (0, 4, 8, 14, 20, 30).
- Why: Dave: "the landing score doesn't need to be 0-100 … even something silly like a 0-5 star rating." The bands put
  the spike's 591 fpm, 1.47 G landing at 3 stars.
- Alternatives considered: 0–100 or 0–10 for the landing; Claude rating the landing.

## D-159 — PMDG's SDK broadcast is read on every flight
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: recorder, build
- Decision: The recorder reads PMDG's broadcast in normal running, not only with `--probe`, for the values the checks
  need: the 737's seat belt selector and retractable landing lights, the FMC's VREF and landing flaps on both families,
  and the autopilot. A build without PMDG's SDK headers leaves those values out of the log and the checks that need them
  show as not checked. Refines D-135, which kept the shutdown checklist to plain SimVars (that checklist doesn't change).
- Why: Those values aren't in any plain SimVar (probe flights, `docs/notes/probe-flight.md`). Dave is fine with a public
  build lacking them.
- Alternatives considered: plain SimVars only, dropping the 737's seat belt check and every VREF check.

## D-160 — Measurements are stored; scores are computed when shown
- Date: 2026-11-24
- Status: Accepted (confirmed by Dave, 2026-11-26)
- Decided by: Claude (following Dave's point about tuning)
- Area: app, data
- Decision:
  - Each flight stores what each check measured (seconds late, knots, fpm), or why it couldn't be measured, and the
    landing's values, written once. The rules that turn them into passes, stars and points live in one code file and
    run whenever a score or an average is shown, so a changed rule re-scores every flight.
  - Score: 100, minus 6 per missed check, minus the landing's points, never below 0.
  - The tolerances in `docs/debrief.md` section 2 (beacon within 10 s, taxi ≤ 30 kt, altimeters within 1 hPa,
    260 kt for more than 10 s, STD within 60 s, strobes off within 180 s, the stable approach's VREF −5/+20 and
    1,000 fpm).
  - A changed *measurement* applies to flights settled after it; stored rows are never rewritten. The replay tool
    (`blocktime-debrief.exe`) shows a change on saved logs first.
- Why: Dave wants to play with the scoring without more Claude costs; storing results would freeze each flight's score
  at the rules of the day it flew. Claude's text gives no numbers, so it stays true after a re-score.
- Alternatives considered: storing pass/fail and the score; recomputing everything from the event log (lost after 30
  days).

## D-161 — How the review is written
- Date: 2026-11-24
- Status: Accepted (confirmed by Dave, 2026-11-26)
- Decided by: Claude
- Area: app
- Decision:
  - One automatic try in the background at settling. If it fails, a Retry button; nothing retries on its own across
    restarts, so a failing call never spends money unseen.
  - Input: the flight's timeline, the checks and landing, the ATIS texts, the ATC log's `COM` lines labelled by side
    (`incoming_message` is Dave's side, `outgoing_message` the station's), and the missed checks of the last five
    flights for habits.
  - Output: structured JSON with four parts (`summary`, `work_on`, `landing`, `atc`), stored once with the model id.
  - The request: raw HTTPS from Qt (no official C++ SDK), adaptive thinking, effort set explicitly (medium to start),
    server-side refusal fallbacks on, `claude_api_key` in settings.json as a secret.
  - Flights flown before milestone 10 get no debrief.
- Why: Each call costs money, so retries are Dave's choice. Four fixed parts let the summary lay them out. The habit
  memory is what code can't see across flights.
- Alternatives considered: retrying at every startup; free text; regenerating a review.

## D-162 — Milestone 10's build calls
- Date: 2026-11-24
- Status: Accepted (confirmed by Dave, 2026-11-26)
- Decided by: Claude
- Area: app, recorder, data
- Decision:
  - **The debrief is a second view of the Flight Summary**, behind a Debrief / Flight button in its header; the score
    and stars are always in the header. The summary is about 520 px wide on Flights: too narrow for the debrief beside
    the money and the map.
  - **Bounces are their own event**, 15 s after touchdown, so the touchdown line on Live isn't delayed.
  - **Claude's timeline opens at the engine start (if before block out) or block out**, with one line giving the
    cockpit state then; the 30-minute lead-in only sets that state, because it can reach the previous leg's landing.
    The same "flight start" is the beacon check's deadline.
  - **The measurements are taken at settling, once the arrival is known**, so "diverted" is decided where the money is.
  - **A pre-0.11.0 flight settled after the upgrade is still measured** from whatever its log holds; the missing feeds
    show as not checked.
  - **The real-flight fixture** (`tests/data/flight-klas-ksan/`) is Dave's KLAS → KSAN leg in the 0.11.0 format, with
    cabin announcements and audio links removed; `tests/data/README.md` lists what the script added.
  - From the final review:
    - **a debrief that can't be measured or written never blocks settling**: the measurement runs in a try and the
      write behind a savepoint, so the money settles and the flight shows no debrief;
    - **the 737's landing lights are not checked without PMDG data** (checks 5 and 10), like its seat belt sign;
    - **check 10's window starts again at a go-around**;
    - **lights for takeoff are read 10 s into the roll**, so lights switched on as thrust comes up count;
    - **the pitch is stored raw** (`sim_pitch_tenths`) and flipped in the scoring, so a wrong guess about the sim's
      sign is one constant and every flight re-scores;
    - **a `cockpit` snapshot is written at block out**, so a long turnaround doesn't leave the push's state unknown;
    - **Retry reads 30 days of logs**, as long as they're kept.
- Why: Each settles something `docs/debrief.md` left to the builder.
- Alternatives considered: the debrief beside the money on Live only (Flights would lack it); bounces inside the
  touchdown event (a 15 s delay on Live); the timeline from 30 minutes before block out (the previous leg's events read
  as this flight's).

## D-163 — After the MVP: replay first, then the dashboard in two milestones
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: Milestone 11 is **flight replay** (`docs/replay.md`). Milestone 12 is the dashboard's header, status lines
  and block in (D-151, D-152, D-154), with the plan's block-in time until the predictions exist. Milestone 13 is the
  Pre-Flight panel (D-153). After that, a brainstorm for the in-flight panels, the predictions (TOD, block-in
  estimate), developer mode and the short final view. **The clearance card needs no probe flight:** SayIntentions'
  clearance is already in the logged `atc_exchange` lines ("Cleared to San Diego via the RADYR2 departure… Climb via
  the SID… Departure on 125.9. Squawk 2546."), so milestone 13 reads it from there.
- Why: Not every milestone needs the sim (Dave). With replay first, every dashboard change is checked against real
  flights, on the desktop or the laptop.
- Alternatives considered: the dashboard header first, checked only in the sim and with `--demo`'s made-up values.

## D-164 — Replay from the Flight Summary, at 1×, 2×, 3× or 10×
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: Every Flight Summary of a settled flight has a **Replay** button; the replay plays on Live at 1×, 2×, 3× or
  10×, starting at 1× and changeable at any time, and can be stopped whenever. It works as long as the flight's log
  files still exist. No jumping ahead in the app: speed covers long legs. It replays today's dashboard code, "so any
  changes underneath are replayed correctly".
- Why: A test and debugging tool for the dashboard; 10× turns a 10-hour leg into an hour.
- Alternatives considered: a command-line replay only; jumping ahead to a phase.

## D-165 — The replay feeds a second RecorderBridge from the log
- Date: 2026-11-24
- Status: Superseded by D-175 (the second bridge stays; it lives in its own process, not beside the real one)
- Decided by: Dave + Claude
- Area: app
- Decision: A replay makes a new `RecorderBridge` (the same class, a second instance) and feeds it the flight's log
  lines through the same `apply*` methods `BridgeObserver` uses; Live binds to it while the replay runs. Live's planned
  flight comes from a separate read-only class built from the settled flight and its stored plan, presenting the
  properties Live reads. Nothing that writes or calls out (`FlightWatcher`, `PlannedFlightModel`, `ReviewWriter`, the
  gate assigner) is connected to the replay bridge; a test replays a whole flight and checks the database, the log and
  the network fakes are untouched. A real block out stops the replay, and Replay is disabled while a flight is open.
- Why: Everything from the bridge up is today's code, and the replay is safe by its wiring, not by checks that a later
  milestone could forget. One bridge class, because the bridge holds logic (stages, the Mach switch, the feed) that a
  second class would copy.
- Alternatives considered: re-running the recorder over the logged telemetry (the log lacks the frame samples, PMDG
  broadcast, GSX variables and facility data it reads, so touchdown, GSX and the landing would replay wrong); one
  bridge with a replay switch (every writer must check it); two bridge classes with one interface (Dave's idea, kept for
  the planned flight model only).

## D-166 — Live reads the time from its bridge, never the wall clock
- Date: 2026-11-24
- Status: Accepted
- Decided by: Claude
- Area: app
- Decision: The bridge has a `now`: the wall clock on the real bridge, the replay time on a replay bridge.
  `FlightPanel.qml`'s `Date.now()` and `EventFeedModel`'s wall-clock stamps move to it. From milestone 11 on, nothing
  on Live reads the wall clock directly.
- Why: At 10× the block clock, the feed and every later countdown (the clearance's 30 minutes, TOD) must run at the
  replay's speed.
- Alternatives considered: faking the system time for the app (affects everything, including the real recorder).

## D-167 — Replay's smaller calls
- Date: 2026-11-24
- Status: Accepted (in `docs/replay.md`, approved by Dave); partly superseded by D-175 (Stop is Close, Back to Flights
  is Close)
- Decided by: Claude
- Area: app
- Decision:
  - It starts at the lead-in `loadFlightEvents` reads (up to 30 minutes before block out), so Pre-Flight and GSX replay.
  - Pause / Resume next to the speeds; Stop goes back to the flight's summary on Flights.
  - Stretches where the logged sim was paused are skipped.
  - Times show as they happened that day; the block clock runs at the replay's speed.
  - At block in the summary shows **Replay again** and **Back to Flights**; At Gate Turnaround, Done for now and the
    debrief's Retry are hidden. The connection reads `Replay`.
  - The log is found from the flight id (the block-out time): the day files from the lead-in to block in, not only
    the last 7 or 30.
  - Fields an older log lacks are left at zero or empty.
  - `--replay <flight id> [--speed N] [--at <phase or mm:ss>] [--grab <file>]` for Claude Code; `--at` is the only
    place a replay jumps ahead.
  - The replay's tests use a full-format slice of the KLAS → KSAN leg (the debrief fixture strips position, fuel and
    the title).
  - A timer about every 50 ms, only while a replay runs.
- Why: Each settles something the brainstorm left open.
- Alternatives considered: starting at block out (Pre-Flight wouldn't replay); playing paused stretches in real time.

## D-168 — Dashboard code reads ATC through one plain form
- Date: 2026-11-24
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: `atc_exchange` keeps SayIntentions' entry verbatim; dashboard code reads it through one small function
  that gives time, station, frequency and ATC's words, never SayIntentions' fields directly.
- Why: Dave may connect another ATC system later (BeyondATC). ATC comes through `FlightWatcher` and the log, not the
  bridge, so a second source would only have to fill that form.
- Alternatives considered: reading SayIntentions' fields wherever they're needed.

## D-169 — The app icon
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: Dave's logo (a blue arc with a white pointer on a dark rounded square) is the app icon. It lives in
  `icons/` as `blocktime.ico` and `blocktime.svg`. `src/blocktime.rc` puts the .ico in `BlockTime.exe` as
  `IDI_ICON1`, which Qt's Windows plugin also uses for every window's title bar and taskbar icon, so no
  `setWindowIcon` call. The sidebar's brand mark draws the .svg (a resource of the QML module) in place of the
  "B" placeholder. The console tools (`blocktime-import`, `blocktime-debrief`) get no icon.
- Why: One file per format, from Dave; the .rc is the only way to give the .exe itself an icon, and Qt's default
  covers the windows. Qt's svg image plugin is already in the Qt kit and deployed by windeployqt.
- Alternatives considered: a PNG for the sidebar (blurry at some scales); `QGuiApplication::setWindowIcon`
  (redundant with IDI_ICON1).

## D-170 — No parking-spot check at block out
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: A block out stays accepted wherever the airplane is (aircraft, origin airport and fuel matching, D-088,
  D-110). BlockTime doesn't refuse one because no parking spot is within 40 m.
- Why: The only case it would catch is the sim loading the airplane somewhere other than the chosen gate, seen once
  (2026-11-25, the 777 on a KLAS runway, `docs/notes/msfs-observed-behaviour.md`). Dave: "too rare". The recovery is
  to close BlockTime, which discards the open flight and keeps the planned one. A check would also refuse gates the
  scenery's parking data lacks.
- Alternatives considered: refusing a block out with no parking spot within 40 m (a `block_out_refused` reason);
  refusing one after a position jump.

## D-171 — The review's instructions follow Dave's corrections
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave (the corrections), Claude (the wording)
- Area: app
- Decision: Claude's review instructions add: the checks are the verdict (a passed check is never a fault); ATC
  compliance appears only in the ATC part, never in the summary or "work on" (D-157); a level-off on the approach is
  often the FMC flying a published altitude constraint, not a fault; no remarks on radio frequencies or phraseology;
  touching down up to about 10 kt below VREF is normal flare bleed-off; advice only for missed checks or the landing's
  facts, with no technique preferences; consistent advice. The timeline gives the flaps in degrees, not the handle's
  detent.
- Why: Dave's notes on the first in-app review (`docs/notes/claude-debrief.md`): it blamed an FMC constraint, called
  "point seven" an incomplete frequency, gave contradicting flare advice, and read "flaps handle 8" as short of
  flaps 40. A replay with the new instructions answered all four.
- Alternatives considered: leaving ATC remarks in "work on"; judging touchdown speed against VREF.

## D-172 — Two APU checks
- Date: 2026-11-25
- Status: Accepted (the checks and the 2 points: Dave); the 737's 300 °C running threshold is Claude's, from the probe
  data. The gate check is refined by D-173 (switched on by engine shutdown, not running at the brake set)
- Decided by: Dave + Claude
- Area: app, recorder
- Decision: Two more checks, both from PMDG's data (the plain `APU SWITCH` never moves on either family):
  - **APU off by the transition altitude**: the selector off at the `transition_altitude` marker; a miss costs the
    usual 6 points;
  - **APU running at the gate**: running when the parking brake is set at block in; a miss costs **2 points**.
  The `cockpit` event gains `apu_switch` and `apu_running` (777: `APURunning`; 737: the selector on and EGT at 300 °C
  or more). Migration 8 adds the two check parts; flights measured before them show both as not checked.
- Why: Dave's SOP: "APU switched off by transition altitude and APU running before parking at the gate. That last one
  should only take off like 2 points if it's not met." On the probe flights a running 737 APU settled at 390–470 °C
  after a ~750 °C start peak, so 400 °C flickered; 300 °C is passed about 25 s into the start.
- Alternatives considered: the APU off before taxi or the takeoff roll; judging the 737 by the selector alone (it
  would count a start that never lit).

## D-173 — The APU at the gate: switched on by engine shutdown
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: The gate check (D-172) passes when the APU selector is on when the last engine stops at block in (the
  block_in line's `shutdown_time`), not when it is running at the brake set. Its part is `apu_on_at_shutdown`
  (migration 8 renamed before any database took it). Still 2 points.
- Why: Dave: "There are many times when the gate is close enough that I might not switch the APU on till I'm
  parked", hence the low points. He suggested checking the switch when the brake is set; Claude proposed the engine
  shutdown instead, since switching it on after setting the brake but before shutting down is still on time, and a
  just-started APU isn't running yet.
- Alternatives considered: running at the brake set (D-172 as first built); switched on at the brake set (Dave's
  suggestion).

## D-174 — Testing after the MVP: few sim tests, high tolerance for bugs
- Date: 2026-11-25
- Status: Accepted; logs don't expire after 30 days, see D-224; "except money and history" revised by D-332 (the logs are
  what's guarded, not the money)
- Decided by: Dave (with Claude's caveat on money and history)
- Area: process
- Decision:
  - **In-sim tests only when there's no other way:** a SimVar or SDK field never read before (a probe), the first run
    of an entirely new system that talks to the sim, or a bug that only shows up there. Everything else is tested
    against recorded flights (fixtures in `tests/data/`, Dave's event logs); a flight that shows something new is
    copied into `tests/data/` before its log expires (30 days). Claude checks app changes itself (`--demo`, `--grab`,
    `blocktime-debrief`). Dave's normal flights are the in-sim check: the reply says what he should see.
  - **High tolerance for bugs.** Dave reports oddities and Claude fixes them from the log. In the app or the sim, test
    the normal flow and the happy path; edge cases go to unit tests, and only where they're worth it.
  - **Except money and history:** settling, the ledger, stored measurements, migrations and the event log keep careful
    tests, because a bug there leaves data that is never rewritten (as the sim test's gear-up measurement did).
- Why: Dave: the MVP needed many probes and tweaks, so sim tests were crucial; there's now enough sample data from
  real flights, and he knows bugs can be found and fixed quickly. Sim time is slow (about 20 minutes to load).
  Extends D-099.
- Alternatives considered: a sim test run per milestone, as through milestone 10.

## D-175 — The replay runs as its own read-only process
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: `BlockTime.exe --replay <flight>` is a separate process, like `--demo`: no recorder thread or mutex, no
  `AirlineSession`, the airline database opened with `SQLITE_OPEN_READONLY`, and none of `FlightWatcher`,
  `PlannedFlightModel`, `ReviewWriter` or the planner. Its window (`ReplayWindow.qml`) shows Live alone, with the
  replay bar. The Replay button on a Flight Summary launches it as a second window. Kept from D-164 to D-167: a second
  `RecorderBridge` fed through the `apply*` methods, the bridge's clock, the read-only planned flight, 1×/2×/3×/10×,
  pause, skipped pauses, `--at` and `--grab`. Dropped: Live switching between bridges, a real block out stopping the
  replay, Replay disabled while a flight is open, hiding live-only controls in replay mode, and the wiring test.
- Why: A gut check before milestone 11 (Dave). The need is real: since D-174 a replay is how dashboard work gets
  checked. But most of D-165's cost came from sharing a window with the real recorder, which Dave would almost never
  do, and its hiding rules would grow with every later milestone. In its own process the replay is safe because the
  writers are never built, and SQLite refuses a write anyway.
- Alternatives considered: D-165 as designed (in-app); a command-line replay only, with no button or playback (D-164
  rejected it; playback is cheap once the log reader exists).

## D-176 — Replay's smaller calls while building
- Date: 2026-11-25
- Status: Accepted (Dave, 2026-11-25)
- Decided by: Claude, accepted by Dave
- Area: app
- Decision:
  - The replay's QML-facing planned flight is a base class, `PlannedFlightDisplay`, holding the properties and their
    formatting; `PlannedFlightModel` and `ReplayPlannedFlight` derive from it (docs/replay.md left base-or-not open).
  - While a line is fed, the bridge's clock is that line's own time, so a seek doesn't stamp every feed line with the
    seek's time.
  - `--at` also takes `block_in` (to grab the summary). With `--grab` the replay holds at `--at`.
  - Lines only the log gets are skipped by name (`sim_connected` added after the fixture showed it); anything else is
    a flight event, so new flight events replay without changes to the replayer.
  - The replay's fixture drops cabin and PA messages (they name the captain) and the ATC audio links, as the debrief
    fixture did, and keeps one telemetry line in five away from block out, touchdown and block in.
  - The Replay button's reason sits beside the button, not under it, so the summary header stays one row.
  - The replay window has no Open log folder button and is the main window's width less the side menu.
- Why: Each settles something the plan left open or that came up while building.
- Alternatives considered: two unrelated classes matching property names (QML's typed properties would need two
  panels); stamping seek-fed lines with the seek time.

## D-177 — A replay starts after the previous leg's arrival
- Date: 2026-11-25
- Status: Superseded by D-236 (the flight starts at Accept) from milestone 16; the splitter applies it once (D-237)
- Decided by: Claude (from Dave's report)
- Area: app
- Decision: When the previous flight blocked in within the 30 minutes before block out, the replay starts after that
  block in, and `gsx_service` deboarding lines before block out are left out. The timeline counts from the first line
  that plays. The debrief's lead-in (`loadFlightEvents` without the flag) is unchanged, so stored checks don't move.
- Why: Dave's KLAS → KSAN replay opened on the KSFO → KLAS leg's final approach and showed its deboarding under
  Pre-Departure: that leg's phases and block in carry its flight id and were dropped, but its telemetry and GSX lines
  carry none. On the day, Live showed both on that leg's Arrival (D-134, D-137).
- Alternatives considered: tagging telemetry and GSX lines with a flight id in the recorder (changes the log format
  for every reader); starting every replay at block out (Pre-Departure wouldn't replay).

## D-178 — A replay starts 15 seconds before the flight's first event
- Date: 2026-11-25
- Status: Superseded by D-236 from milestone 16 (30 s before the first real event after Accept; doors don't count)
- Decided by: Dave
- Area: app
- Decision: The replay starts 15 s before the first line that isn't telemetry (a GSX service, a phase, block out, ATC),
  on the last telemetry sample before that point, so Live opens with the aircraft where it was. The minutes of samples
  at the gate before it are dropped. With no sample before that point, or no event at all, it starts at the first line
  that plays (D-177). `--at` offsets count from the new start; the debrief's lead-in is unchanged.
- Why: Dave's KLAS → KSAN replay had 12 minutes at the gate with nothing happening before the GSX refuelling request;
  at 1× it looked stuck. A telemetry line is a full sample, so one is enough to set the scene.
- Alternatives considered: fast-forwarding the quiet stretch at 10× (still a wait, and a second speed rule); starting
  at block out (Pre-Departure's GSX services wouldn't replay).

## D-179 — The panels below the dashboard's header look like an instrument panel
- Date: 2026-11-25
- Status: Accepted (the look by Dave; Claude's details confirmed by Dave on 2026-11-25). The lamps flash when wrong
  (D-195). The needles glide over the whole second since 0.15.1 (D-205). Built with
  the panels, not in milestone 12. The lamps' look (bezel, lens, dome) and the gauges' bezel and glare are superseded
  by D-272 and D-271 (milestone 17b).
- Decided by: Dave + Claude
- Area: design
- Decision: The area below the header is an inset instrument panel (`docs/dashboard.md`, "The instrument panel look";
  mockup `docs/images/dashboard-instrument-panel.html`). Values that move, such as airspeed, altitude, vertical speed
  and fuel, are old steam gauges. What the debrief's checks score (beacon, strobes, landing lights, seat belts, APU,
  altimeters on STD, gear) are indicator lamps: small domed glass buttons with an incandescent glow behind them. The
  header stays flat. Claude's calls (confirmed by Dave): each lamp has its own lens colour; a small amber bug on a gauge marks
  the plan's value; numbers that aren't natural dials (frequency, top of descent, landing time) are amber radio-stack
  readouts; a needle glides briefly to each new value (telemetry comes at most once a second) and is still otherwise,
  so there is no continuous animation.
- Why: Dave has the real gauges, switches and lights in the sim. Numbers in flat cards were fine for the MVP but are
  lifeless and give the dashboard no reason to exist; the look has to be fun to glance at. Dave on the mockup: "cool".
- Alternatives considered: the flat data cards of the first cruise draft (D-151's brainstorm); a full glass-cockpit
  look (PFD tapes), which repeats what the PMDG already shows.

## D-180 — Milestone 12's Live: the header over the planned flight, the tiles and the feed
- Date: 2026-11-25
- Status: Accepted; the tiles and the feed move behind `--dev` in milestone 15 (D-211)
- Decided by: Dave (the feed, the checklist's place) + Claude
- Area: app
- Decision: Milestone 12 puts the header (D-151, D-152) at the top of Live while a flight is planned, open or showing
  its summary. Below it: the planned flight panel at the gate, the Flight Summary after block in (D-154), today's
  flight tiles, and the event feed as a narrow column on the right until developer mode exists. Today's stages column
  goes; its shutdown checklist moves under the status lines until "Ready for next flight".
- Why: The panels in the instrument panel look (D-179) come later, so the space below the header needs today's working
  parts meanwhile. Dave keeps the feed while he reports oddities from flights.
- Alternatives considered: dropping the feed now as D-152 describes (Claude's pick; Dave chose to keep it for now).

## D-181 — Airports get a city
- Date: 2026-11-25
- Status: Accepted
- Decided by: Dave
- Area: database
- Decision: Migration 9 adds `city TEXT NOT NULL DEFAULT ''` to `airport`, and `blocktime-import` fills it from
  OurAirports' `municipality` column. The header's middle line reads "San Diego to Las Vegas"; an airport without a
  city shows its name. Dave re-runs the import once after updating.
- Why: The airport names ("San Diego International Airport") are long and repeat what's under the airport codes.
- Alternatives considered: the airport names in that line; a hand-kept list of cities.

## D-182 — Milestone 12's design calls: route progress, the pill's divisions, the status lines' wording
- Date: 2026-11-25
- Status: Accepted (Dave approved the design, 2026-11-25); the pill's divisions superseded by D-184
- Decided by: Claude
- Area: app
- Decision: (`docs/dashboard.md`, "Milestone 12: how the header is built") Distance flown is the position projected
  onto the route through the stored plan's navlog fixes (the straight line without a plan), searching forward and never
  going down, 0 until liftoff and the whole route at block in. The flown arc is coloured by the highest altitude in each
  1% of the route as a share of the plan's cruise altitude. The pill's divisions are a fixed set of phases (pushback,
  taxi out, takeoff; descent, approach, landing, taxi in), green, yellow or grey inside the current stage. The status
  lines follow the table in that section; previous lines show when they started; in-place changes don't push lines
  down; markers stay out. Block in until the predictions: now or block out plus the plan's block time. From the
  builder check: the GSX line starts when GSX performs a service (not at the request); `Step climb` gets its level
  when it ends; `Landed on runway …` comes at touchdown and `landing_runway` corrects it in place; the arrival gate's
  name follows `arrivalGateText`'s rule, replaced by block in's spot; the shutdown checklist shows from block in until
  the summary is dismissed, with D-135's Ready trigger unchanged.
- Why: The navlog is already stored, so the marker agrees with the distance text with no network call; searching
  forward handles routes that double back. A fixed set of divisions keeps the bar's shape.
- Alternatives considered: distance from the track flown (the "to go" part still needs the route); straight-line
  progress always (disagrees with the route's distance); colours by absolute altitude (a short low flight would never
  reach blue).

## D-183 — Milestone 12's smaller calls while building
- Date: 2026-11-25
- Status: Accepted (confirmed by Dave, 2026-11-26); the pill's strip, the marker's label and the startup summary's blank block times superseded by D-184
- Decided by: Claude
- Area: app
- Decision:
  - A step's status line starts as "Leaving FL370" (`step_climb` carries only the level it left, so "Step climb" or
    "Step descent" can't be known yet), then reads "Cruising at FL390" in place.
  - Gate names are used as they read: "Taxiing to Gate C11", "Taxiing to Terminal A Gate 4", "Parked at Parking 70"
    (BlockTime's spot names include the word "Gate").
  - The pill's divisions are a 5 px strip under the current section, so its label stays on one colour; the other
    sections show no divisions.
  - The arc is a Canvas repainted when the shares or the progress change; the marker's position on the curve follows
    the share of distance flown (close to, not exactly, arc length). Its altitude label hides once parked.
  - The previous status lines show their start time in local time. The header keeps its flight through settling (the
    model reloads with no flight first). A summary shown at app start (no block events in
    this session) has a blank clock and block times and the whole route flown.
  - The replay plays the lines logged in the same instant as block in (the `arrived` phase), through an opt-in on the
    log reader; the debrief and settling still stop at block in.
  - `--demo` shows a made-up KBFI → KSAN flight in the header, with samples down a rough route.
  - The shutdown checklist is drawn inline under the status lines, not with the debrief's CheckList.
- Why: Each came up while building or checking the replay screenshots; none changes what Dave approved in D-182.
- Alternatives considered: "Step climb" for both directions; "Taxiing to gate Gate C11"; full-height divisions (the
  label split across colours); Qt Quick Shapes for the arc (a Shape can't take a Repeater of paths).

## D-184 — The dashboard header reworked: one top line, a flat arc, a marker under the pill, Arrival from touchdown
- Date: 2026-11-26
- Status: Accepted; the destination line's estimate changed by D-192 (milestone 15)
- Decided by: Dave (from three rounds of mockups, `docs/images/dashboard-header-v2.html`)
- Area: app
- Decision: (`docs/dashboard.md`, "The header as built (D-184)" and "The pill and its marker")
  - One top line: the airline name centred, `XLY 8` (smaller than the airline name) on the left and the block clock on
    the right, centred on it. No line under it, no Block out / Block in lines.
  - A flat arc between the two airplane glyphs; the marker never touches a glyph at any width. No altitude and speed
    above the marker (the steam gauges will show them, D-179). `Flight 8`, the cities and the distance sit under the
    arc's middle.
  - Origin line: `Departing soon` until liftoff, then `Departed 10:43 AM` (block out). Destination line: `Arriving
    ~12:24 PM`, then at block in `Arrived 12:24 PM · Gate 4`. The airplane, its gate and the planned arrival gate no
    longer show in the header.
  - The pill: green while a stage is in progress, cyan once done; no divisions. A raised red marker (a square with a
    pointed top, a white edge) under the current section, its point in the pill, slides with a little bounce through
    short sub-phases named under it: Preparing, Boarding · Pushback, Taxiing, Takeoff · (Climb, Cruise: no text) ·
    Descending, Approach · Landing, Taxiing, At Gate.
  - **Arrival starts at touchdown**, not block in; Landing and Taxi in move from Descent to Arrival in the stages.
  - Status lines sit lower and animate on a change: the new line rolls in, the others drop, smaller and greyer.
  - US spelling on screen: "Refueling", "centerline". Stored names (`refuelling`, `off_centreline_m`) are unchanged.
- Why: The first build was too tall and the arc too high; the times belong with their airports; the marker reads
  progress inside a stage better than a thin strip. Dave wanted the cool factor (as with D-179).
- Alternatives considered: the first build (D-182's divisions, the marker's altitude label, the identity row with Block
  out / Block in); a flat red-edged marker; hiding the marker in Climb and Cruise (Claude advised keeping it, so it
  never seems to vanish); Deboarding as Arrival's last part.
- Supersedes: D-182's pill divisions; parts of D-183 (the strip, the marker's label, the startup summary's times).

## D-185 — Smaller calls while building D-184
- Date: 2026-11-26
- Status: Accepted (confirmed by Dave, 2026-11-26)
- Decided by: Claude
- Area: app
- Decision:
  - The marker moves from Preparing to Boarding when GSX boarding has started for the next block out (a running or
    finished boarding service). Without GSX it stays on Preparing until pushback.
  - The header's block in time is the `block_in` event's time (the brake set), kept on RecorderBridge, not the moment
    the event arrived (after engine shutdown). The final block clock now matches the summary's block time.
  - With no plan there's no arrival estimate, so the destination line is empty until block in. A summary shown at app
    start reads just `Departed` and `Arrived` (no block events in this session).
  - The status lines animate only when a new line is pushed on top; a line changing in place and a rebuild (the page
    opening, a replay seek) are set without animation. The newest line's in-place changes (level-offs, GSX) don't roll.
  - Code review (2026-11-26): status line changes are handled once per event-loop turn, so a replay seek's burst of
    lines rebuilds without animation; the pill keeps its six sections (a fixed count) so their colours fade; the
    marker animates its position in sections, so a window resize moves it without a slide.
  - The marker is 14 × 15 px (Dave: a tad shorter than the mockup's 18); it doesn't slide when the page first opens.
  - Theme values for the status slots are plain numbers, not lists: indexing a `list<int>` in a binding makes Qt's QML
    compiler emit C++ with a C4864 warning in the release build.
- Why: Each came up while building; none changes what Dave chose in D-184.
- Alternatives considered: the bridge's clock at block in (off by the shutdown time); rolling in-place changes too
  (busy during level-offs); a `--` estimate without a plan.

## D-186 — BlockTime stays on the sim PC; an MCP server inside it, later
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: BlockTime runs only on the PC that runs the sim: no network access, no second-screen client, no shared
  database. Towards the end of the roadmap (timing open), BlockTime gets an MCP server that is part of the app, not a
  second exe, and is on whenever BlockTime runs, for Claude on the same PC to read flights for a deeper analysis.
  Designed when it joins a milestone.
- Why: BlockTime is designed to run beside the sim, and Dave doesn't want to deal with network access for a second
  screen. An MCP server in the app needs nothing extra running: open BlockTime and Claude can use it.
- Alternatives considered: BlockTime on other PCs through remote SimConnect (the event log would leave the sim PC,
  and SayIntentions' flightJSON is on localhost); the sim PC as a server for network clients or a web dashboard
  (one or two milestones of work); a shared PostgreSQL database (doesn't cover the event log, and two instances
  would race on lease charges and settling); the database and event logs in a Dropbox folder shared by two PCs
  (SQLite's WAL files sync separately from the database, two writers give conflicted copies, and the event log would
  re-upload on every write during a flight; read-only snapshots were possible, but Dave chose local only); a separate
  MCP exe.

## D-187 — Milestone 13's scope: the collapsing header, no frequency readout, a short FMC line, a mockup first
- Date: 2026-11-26
- Status: Accepted; the frequency readout dropped altogether by D-191
- Decided by: Dave
- Area: design
- Decision:
  - **The dashboard header collapses and expands** when Dave clicks anywhere in the pill bar. Collapsed, it shows the
    pill with its marker and sub-phase label, the origin's ICAO code on the pill's left, the destination's on its
    right, and only the current status line under it.
  - **No frequency readout in milestone 13** beyond the clearance's departure frequency. D-153's "current and next
    frequency, all flight long" moves to the in-flight panels' brainstorm (supersedes that part of D-153).
  - **The FMC line** under the load sheet has only the cruise level and the transition altitude. No flight number,
    cost index or reserves.
  - **The Pre-Flight panel starts as an HTML mockup** for Dave's approval, as milestone 12's header did (D-184).
- Why: The collapse keeps the Pre-Flight panel on screen at the gate (`dashboard.md`'s open item about fitting below
  the fold). No documented SayIntentions endpoint gives "now" and "next" (`notes/sayintentions-api.md`). Dave reads
  the other FMC inputs off the uplinked plan.
- Alternatives considered: now/next from ATC's own words in the Pre-Flight panel, with or without logging
  `getCurrentFrequencies` as a probe; the full FMC line (flight number, cost index, reserves); a collapsed header with
  no marker, or a marker without its label; building straight in QML and reviewing on replays.

## D-188 — Milestone 13's design calls (Claude)
- Date: 2026-11-26
- Status: Accepted (confirmed by Dave on 2026-11-26); "until liftoff" superseded by D-194 (until block out)
- Decided by: Claude
- Area: app
- Decision:
  - **SayIntentions is polled at the gate.** ATC (every minute) and the origin's ATIS are polled while a flight is
    planned, the sim is connected and no flight is open, not only from block out. Lines logged before block out carry
    `flight_id` "". Block out still re-logs the whole history with the flight id, as today. The ATIS is polled every
    5 minutes (D-118), not 10, at both airports.
  - **The panel shows from planning until liftoff**, since ground gives the taxi route after pushback. The clearance
    countdown hides at block out.
  - **Only the origin's messages since planning count:** an exchange from another airport, or with ATC's time before
    the flight was planned, is ignored, and block in starts over. This keeps a turnaround or a restart from showing the
    last leg's clearance.
  - **The runway shown** is ATC's latest (the taxi instruction's, else the clearance's `Expect runway`), else the
    ATIS's first departing runway, else the plan's. It's marked as changed when it differs from the plan's. The
    **heading** is the magnetic course from the plan's takeoff report (`tlr.takeoff.runway`).
  - **Conditions:** wind from the spoken ATIS (magnetic in the US), else the METAR. Temperature from the METAR. The
    runway condition is the plan's TLR surface (`dry`), or Wet when the METAR reports precipitation.
  - **The plan's extras** (SID and transition, ZFW, cargo, takeoff runways) are read from the stored OFP when the
    view loads. No migration: the OFP is kept verbatim (D-078's exception), as the navlog already is (D-182).
  - **Cargo** is SimBrief's `weights.cargo` (bags and freight), split with `splitHolds` at the airplane's hold ratios.
    `config/catalog.yaml`'s 737-800 BCF holds take the max-load distribution from Dave's own `simbrief.ps1` (main deck
    34,960, forward 4,892, aft 6,108 lb) in place of estimates.
  - **The collapsed header is remembered** across restarts in `%LOCALAPPDATA%\BlockTime\BlockTime.ini` (QtCore
    `Settings`), shared with the replay window.
- Why: The clearance comes a few minutes before pushback (3 minutes on KSAN → KSJC), so polling from block out showed
  it only after the push. ATC's runway is the one that will be used. The magnetic course is what goes on the MCP's
  heading bug. Reading the OFP needs no schema change, and the plan is already stored whole.
- Alternatives considered: the clearance only after block out; a magnetic heading from the sim's runway (true, and
  the magnetic variation isn't read); converting the METAR's true wind; new `simbrief_plan` columns; a collapsed
  header for the session only.

## D-189 — SimBrief's SID and runway show until ATC changes them
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: From the start, the Pre-Flight panel shows the SID and runway SimBrief planned. When ATC changes the
  runway or the SID, the panel follows ATC, marked as changed. If ATC doesn't change them, SimBrief's stay. The
  ATIS's departing runway still replaces the plan's when they differ (D-153, D-188), before ATC names one.
- Why: Dave sets up the FMC from the plan before calling for clearance; the panel only needs to flag what ATC changes.
- Alternatives considered: no SID until the clearance comes (the plan's first draft).

## D-190 — Milestone 13's smaller calls while building
- Date: 2026-11-26
- Status: Accepted (confirmed by Dave on 2026-11-26)
- Decided by: Claude
- Area: app
- Decision:
  - **Tags on the readouts** say where a value came from: `PLAN`, `ATIS`, `ATC` or `CLEARED`, or an amber flag naming
    the plan's value (`PLAN 27`, `PLAN PADRZ2`) when ATC or the ATIS changed it. The countdown's tag says `CALL FOR A
    NEW ONE` in its last 5 minutes.
  - **The glow** on the amber digits is a translucent text outline, not a shader blur: the software renderer the
    offscreen grabs use draws nothing for shader layers, and a layer per readout costs GPU memory.
  - **The collapse is instant**, with no height animation; the marker doesn't slide when the pill narrows.
  - **The FMC line** is two readouts, CRUISE and TRANS ALT, as in the approved mockup. Cruise reads as a flight level
    at or above the origin's transition altitude, else in feet.
  - **Cargo over the holds' capacity** (holds that are still catalog estimates) shows SimBrief's total without the
    split, since `splitHolds` assumes the cargo fits.
  - **An interrupted flight resumes the gate's polling** (it's still planned, and Dave may push again); block in stops
    it until the next leg is planned.
  - **The load sheet** lives in `src/load_sheet.h`, apart from `plan_brief.h`, to keep `planned_flight.h` free of an
    include cycle.
- Why: Small choices with plausible alternatives, made while building to the approved mockup.
- Alternatives considered: a MultiEffect glow (invisible in the grabs); a slide animation for the collapse; one FMC
  text line (`FL400 · Trans alt 18,000`, the plan's first wording).

## D-191 — No radio frequencies on the dashboard
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: The dashboard shows no radio frequency anywhere: no "now and next" readout in flight (D-153, moved to the
  in-flight brainstorm by D-187), and milestone 14 takes the clearance's departure frequency off the Pre-Flight panel.
  The squawk stays.
- Why: The SayIntentions window is open on every flight and already shows them. No documented SayIntentions endpoint
  gives "now" and "next" (`notes/sayintentions-api.md`), so it would have cost a probe and inference for something Dave
  already has.
- Alternatives considered: now from COM1 and next from ATC's handoffs; probing `getCurrentFrequencies`; keeping only
  the departure frequency.

## D-192 — The header is the passenger view: an arrival time that moves, and On time / Early / Delayed under it
- Date: 2026-11-26
- Status: Accepted (the 2-minute "On time" band and the prediction method are Claude's, approved by Dave on 2026-11-28); the taxi times and
  the On time reference refined by D-212 (Dave's own taxi times)
- Decided by: Dave + Claude
- Area: design
- Decision: In milestone 15 the header's destination line becomes `Arrival 12:35 PM` with no `~`, and under it
  `On time`, `Early ~4m` (green) or `Delayed ~4m` (red). The time follows the estimate; at block in both freeze
  (`Arrived 12:35 PM · Gate 4`, `Delayed 3m`). On time is measured against block out plus the plan's block time, fixed
  at block out; before block out there is no line under the time. Within 2 minutes either way it reads `On time`.
  The estimate is now plus the plan's time from the current position along the route to the gate (taxi-in included),
  which refines D-120's "shift by the delay at the last waypoint passed". Ahead/behind plan lives here, not on the
  panel.
- Why: Dave: the header is what a family member at the destination would watch to know when to pick someone up, or
  what passengers see on the seat-back screens. That makes BlockTime feel like part of an airline. In a hold the
  arrival time has to keep slipping; D-120's method freezes there because no waypoint is passed. BlockTime has no
  timetable, so the reference is the block out.
- Alternatives considered: SimBrief's scheduled departure and arrival as the reference (a late push shows Delayed,
  but only as good as the time typed into SimBrief); keeping `~` on the time; showing ahead/behind on the panel.

## D-193 — The ATIS letter as its phonetic word
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: The ATIS readouts on the Pre-Flight and in-flight panels show the letter as its ICAO word (`JULIET`,
  `GOLF`), not the letter. The arrival ATIS shows the letter, arriving runways, approaches in use, wind, OAT, altimeter
  and the runway condition; visibility, clouds, dew point and remarks are left out.
- Why: It's how the information is spoken on frequency. The other readouts are what the PMDG EFB's landing
  calculation needs and what Dave loads in the FMC before ATC says "expect".
- Alternatives considered: the bare letter; the whole ATIS text.

## D-194 — One in-flight panel from block out to block in, its readouts changing with the phase
- Date: 2026-11-26
- Status: Accepted (the readouts per phase are Claude's from the brainstorm, approved with the mockup)
- Decided by: Dave + Claude
- Area: design
- Decision: Below the header, from block out to block in, one instrument panel (D-179): the lamp strip, four gauges
  (speed, altitude, vertical speed, fuel), the ATC card (D-197) and readouts for the phase (`dashboard.md`, "The
  in-flight panel"). The Pre-Flight panel now shows until block out (supersedes D-188's "until liftoff"); the taxi
  route moves into the ATC card. The speed gauge is ground speed 0–40 kt on the ground below 40 kt (red over 30 kt)
  and airspeed with a Mach window otherwise. Mockup `docs/images/dashboard-inflight-v1.html`.
- Why: Dave wants the beacon lamp and a taxi speed gauge at pushback. One panel with the same frame keeps the gauges
  and lamps in place all flight; only the readouts change. A 0–40 kt dial makes taxi speed readable, which a 0–400 kt
  airspeed dial can't.
- Alternatives considered: six separate panels, one per stage (the first plan); switching at liftoff; ground speed on
  a readout instead of a gauge.

## D-195 — Lamps flash while a switch is wrong, by the debrief's rules; the one continuous animation
- Date: 2026-11-26
- Status: Accepted (the windows per lamp are Claude's, from the debrief's checks; the seat belts' transition altitude
  is Dave's)
- Decided by: Dave + Claude
- Area: design
- Decision: An indicator lamp is lit when its switch is on and dark when off, and flashes (1 s lit, 1 s dark) while
  the switch is wrong for the moment, by the windows of the debrief's checks (`dashboard.md`, "Lamps"). Outside them a
  lamp never flashes. Seat belts: on from taxi to at least the transition altitude and from the transition level to
  block in; anything in between is Dave's choice and never flashes. The flashing is an exception to "no continuous
  animations" (CLAUDE.md): it runs only while something is wrong.
- Why: Dave wants to be told while he can still fix it, not after the flight. Using the debrief's windows means the
  panel and the score agree and nothing unscored nags (seat belts kept on to the top of climb, or for turbulence).
  One lamp toggling once a second costs next to nothing against the 1% CPU budget.
- Alternatives considered: lit only, with no warning (D-179's open question); a separate warning colour; flashing
  by airline-procedure rules wider than the debrief's.
- Open, then settled by D-200: debrief check 2 scored the seat belts to 10,000 ft, not the transition altitude; it
  moves to the transition altitude.

## D-196 — The in-flight gauges
- Date: 2026-11-26
- Status: Accepted (the altitude gauge superseded by D-202)
- Decided by: Dave + Claude
- Area: design
- Decision: Speed (D-194's switch; an amber bug at VREF from Approach to touchdown and at the plan's cruise speed in
  cruise), altitude (pointer, drum and the altimeter setting), vertical speed (±6,000 fpm) and fuel (total lb, a red
  low-fuel arc; milestone 15 adds the plan's-fuel bug and a +/− window). Needles glide to each value as in D-179.
- Why: The values that move, as D-179 set out, with the plan's value as a bug.
- Alternatives considered: a ground speed readout beside a 0–400 kt dial.

## D-197 — The ATC card: the gist of the last clearance, one slot per kind
- Date: 2026-11-26
- Status: Accepted (the slots, LATEST tag and ground slots are Claude's, approved with the mockup)
- Decided by: Dave + Claude
- Area: design
- Decision: A card on the in-flight panel shows what ATC cleared, read from the logged `atc_exchange` lines through
  D-168's plain form: airborne, ALTITUDE, ROUTE or HEADING, SPEED and APPROACH; on the ground, TAXI with ALTITUDE and
  ROUTE before takeoff and HOLD SHORT after landing. Each slot changes only when ATC changes it; `LATEST` marks the
  slots the last transmission changed. Before the first altitude clearance ALTITUDE shows `CLIMB VIA SID` with the
  expected level. The approach shows ATC's transition when given (`CLEARED RNAV-Y 27 LYNDI`). A phrase that can't be
  read changes nothing.
- Why: Dave never knows what to set in the altitude window when told to climb via the SID, and one ATC call often
  carries a heading, an altitude and an approach clearance together; a single "latest instruction" line would lose
  two of them. Guessing a clearance would be worse than showing the last one read.
- Alternatives considered: one line with the latest instruction (Dave's first idea); ATC's full text.

## D-198 — Cards and gauges flip when they change, in a wave from left to right
- Date: 2026-11-26
- Status: Accepted (the 60 ms step and "by position, whatever the row" are Claude's, approved by Dave on 2026-11-28)
- Decided by: Dave + Claude
- Area: design
- Decision: A readout or gauge whose content changes (an ATC slot, a readout changed by the phase, the speed gauge
  switching faces) does a half-turn flip about its horizontal axis, about half a second. Never the whole panel. When
  several change at once they flip in a wave from left to right, each about 60 ms after the one to its left. Ticking
  values and rebuilds don't flip.
- Why: Dave: a flip catches the eye on a new clearance; the wave makes a phase change pleasing to watch. Only changes
  animate, within the CPU budget.
- Alternatives considered: flipping the whole panel at a phase change; flipping every value that changes.

## D-199 — Milestone 14 is the in-flight panel, 15 the predictions and passenger header, 16 developer mode
- Date: 2026-11-26
- Status: Accepted (Dave asked for the write-up as milestones; the split is Claude's, approved by Dave on 2026-11-28); milestone 16 superseded
  by D-211 (developer mode joins milestone 15)
- Decided by: Dave + Claude
- Area: design
- Decision: Milestone 14 builds the in-flight panel (D-194 to D-198), the ATIS word (D-193) and drops the departure
  frequency (D-191), starting with a v2 mockup. Milestone 15 builds the predictions and the passenger header (D-192),
  filling the panel's prediction readouts and the fuel gauge's bug. Milestone 16 is developer mode, brainstormed when
  it starts.
- Why: One session per milestone (D-121) and the whole design is too big for one. The panel needs nothing new from
  the plan's times; the predictions need nothing from the panel but slots to fill, so each milestone is checkable on
  replays on its own.
- Alternatives considered: one milestone for everything; the predictions first (the header sooner, but the readouts
  they fill wouldn't exist yet).

## D-200 — ATC every 30 s, the destination ATIS from 200 nm, seat belt check 2 to the transition altitude
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave (questions from the builder check of the in-flight design)
- Area: app
- Decision: From block out to block in, `FlightWatcher` fetches SayIntentions' ATC history every 30 s (was 60 s). The
  destination ATIS is first fetched at the `within_200nm` marker (was the change to Descent or Approach), then every
  5 minutes as before. Debrief check 2 measures the seat belts off from the start of taxi out until the
  `transition_altitude` marker (was `above_10000`), for flights recorded from milestone 14 on; old flights keep their
  stored measurement (D-160). All three in milestone 14.
- Why: The ATC card (D-197) should show a clearance before Dave has set it from memory; 30 s is enough and stays
  light on SayIntentions. The arrival ATIS readouts (D-193) are for loading the approach before top of descent, and
  the cruise panel's DEST ATIS couldn't fill when the fetch started at the descent. The lamp (D-195) and the score
  should agree on Dave's rule: belts on to at least the transition altitude.
- Alternatives considered: every 20 s (Claude's pick) or keeping 60 s; fetching from cruise level-off; leaving check
  2 at 10,000 ft with the lamp disagreeing.

## D-201 — Milestone 14's calls made while planning
- Date: 2026-11-26
- Status: Accepted (confirmed by Dave, 2026-11-26, who changed the ATIS words to ICAO's spelling and is fine with no
  lamp windows after block in, since the Flight Summary shows from there)
- Decided by: Claude
- Area: app, design
- Decision (plan `docs/plans/2026-11-26-milestone-14-inflight-panel.md`):
  - **One ATC interval of 30 s**, at the gate too (D-188 used the same interval; D-200 named block out to block in).
  - **No lamp windows after block in.** The panel hides at block in (D-154), so the beacon "until the engines are off"
    and the APU "off until the last engine stops" could never show; they aren't built.
  - **The ATC card:**
    - `LATEST` stays until the next transmission that changes a slot (v1's rule).
    - A repeated exchange (same id) replaces the old one, and the card is rebuilt in ATC's time order.
    - A go-around clears APPROACH.
    - "Proceed direct KLIDE" sets ROUTE `DIRECT KLIDE`; "resume own navigation" sets `OWN NAV`.
    - "Cross runway 30R" sets HOLD SHORT to `CROSS 30R`.
    - "Cleared for takeoff", frequency changes and traffic calls change nothing.
    - The clearance's "Expect FL400 one-zero minutes" is ALTITUDE's aside `EXP FL400 +10 MIN`, also under an initial
      altitude (`5,000`).
  - **The readouts:**
    - Milestone 15's readouts aren't shown, not even as dashes; a readout of this milestone with no value shows a
      dash, so the grid doesn't jump.
    - Climb shows only CRUISE; Cruise adds DEST ATIS from `within_200nm`.
    - Arrival covers Descent, Approach and a go-around.
    - LANDING RWY is ATC's approach runway, else the ATIS's first arriving, else the plan's.
    - v1's TOUCHDOWN distance is dropped (not in the spec).
  - **The gauges:**
    - The fuel gauge runs from 0 to the block-out fuel rounded up to 6,000 lb, with its red arc up to SimBrief's final
      reserve (`fuel.reserve`); no plan, no arc.
    - The altitude gauge's window shows `STD` when both altimeters are on STD, else the captain's setting in the unit
      of the latest ATIS.
  - **Shared with the debrief:**
    - The lamps read the cockpit through one shared set of functions and constants (`cockpit_reading.h`), so they
      agree with the debrief by construction.
    - The landing stars on the panel come from the debrief's own `landingFacts` / `landingStars`, at the `bounces`
      event.
    - `cockpit` lines now reach the bridge on Live and in replays.
  - **Words:** the ATIS words in ICAO's own spelling: `ALFA`, `JULIETT`, `XRAY` (Dave: changed from the spec's
    `JULIET`).
  - **Check 2's label:** it becomes "taxi to transition altitude" and shows on old flights too. Only the measurement
    is per flight (D-160).
- Why: Each is what the spec leaves to the builder, or the least work that keeps the panel and the debrief in
  agreement.
- Alternatives considered: separate intervals for the gate and the flight; building the after-block-in windows
  anyway; `LATEST` fading after a time; a fixed fuel scale per type.

## D-202 — The altimeter has three hands, read like a clock
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: The in-flight panel's altitude gauge has a 0–9 dial and three hands:
  - a short, wide hand for the ten thousands (hour hand);
  - a long hand for the thousands (minute hand);
  - a long, skinny hand for the hundreds (second hand), one turn per 1,000 ft.

  So 37,000 ft is the short hand just past 3 and the long hand at 7. No drum. The altimeter setting window stays.
  Supersedes D-196's "pointer, drum".
- Why: Dave didn't like the mockups' pointer and drum, and wanted to read large altitudes from the hands. Two hands
  were Dave's idea; the hundreds hand was his question and Claude's pick. It's the hand that visibly moves in a climb
  or descent, and it rests in cruise, so it costs nothing then. It's how the classic three-pointer altimeter works,
  with the hands mapped the way Dave reads a clock. The exact number is on the PMDG's own display, so a dial that's
  fun to read is enough.
- Alternatives considered: two hands only (coarse below 1,000 ft, the last part of the approach); the pointer and
  drum (D-196); a digital window beside the hands.

## D-203 — The approved in-flight mockup v2: emergency readouts, radio altitude, and the layout for 900 px
- Date: 2026-11-26
- Status: Accepted; the radio altitude's heights and dial superseded by D-209
- Decided by: Dave + Claude (Dave approved the mockup and every call in it)
- Area: design
- Decision (mockup `docs/images/dashboard-inflight-v2.html`, `docs/dashboard.md` "The in-flight panel", marked (v2)):
  - **Emergency readouts (Dave).** In every phase, first: SOULS and FUEL REMAINING.
    - SOULS is passengers plus crew, with `44 PAX + 5 CREW` beside it. The crew is the count BlockTime pays for
      (`design.md` section 10).
    - FUEL REMAINING is hours and minutes at the plan's own average burn: fuel on board × SimBrief's ENDURANCE ÷ its
      takeoff fuel (`fuel.plan_ramp − fuel.taxi`). It only counts down, and it shows a dash without a plan.
    - The fuel gauge gets a window with the pounds.
  - **Radio altitude (Dave; the scale is Claude's).** The altitude gauge flips to a 0–3,000 ft radio altitude dial
    below 2,000 ft above the ground, and back above 3,000 ft.
    - It starts on the radio face at block out.
    - A go-around flips it back at once; the radio face returns at the next `final_approach` marker, or by the
      2,000 ft rule after a climb above 3,000 ft.
    - The bottom 500 ft takes half the dial, with `FT × 100` along the bottom of the circle.
    - The setting window is on both faces. The short-final HEIGHT readout is dropped.
  - **Layout for Live at the smallest window (Claude).** Live is 900 px wide beside the sidebar at 1100 × 760.
    - The ATC card runs across the panel in uneven columns (ALTITUDE and APPROACH wide, SPEED narrow). Before the
      takeoff roll it reads ALTITUDE, ROUTE, an empty place, TAXI.
    - The readouts sit under it, four a row; APPROACHES takes two.
    - Every readout's aside moves to its title row, Pre-Flight's too.
    - LATEST is the slot's placard lit amber instead of a separate tag.
- Why: Dave needs souls on board and fuel remaining at hand for declaring an emergency in any phase.
  - Fuel at the present burn swung from 11 hours at idle to 2 in the climb, which means nothing in the moment. The
    plan's average burn is a realistic mix for a diversion, and it errs short in cruise.
  - A radio altitude dial is how airliners show height on approach. The 1,000 ft gap stops terrain from flipping it
    back and forth.
  - Side by side at 900 px, the ATC slots cut off "DESCEND VIA SILCN6".
- Alternatives considered:
  - fuel remaining at the present burn, or never going back up (it would freeze at the climb's figure);
  - a linear 0–3 dial (the flare unreadable);
  - the ATC card beside the readouts, with tags in the windows.

## D-204 — Milestone 14's calls made while building
- Date: 2026-11-26
- Status: Accepted (confirmed by Dave, 2026-11-26)
- Decided by: Claude
- Area: app
- Decision (the in-flight panel, 0.15.0):
  - **Cockpit lines in replays** are state, like samples: they don't move the replay's start 15 s before the first
    event (D-178), and the ones before it are kept at the start so the lamps open with the cockpit as it was. The
    recorder hands each `cockpit` line to the app as it writes it.
  - **The ATC card:**
    - touchdown clears TAXI and HOLD SHORT, so the taxi in starts empty instead of showing the taxi-out route;
    - a cleared slot has no time;
    - the clearance's changes come ROUTE then ALTITUDE, as ATC says them.
  - **The gear lamp:** a go-around after the last `final_approach` marker closes its window, so it doesn't flash in
    the go-around climb (the debrief judges only the approach that lands).
  - **The first-fix lamps (after the code review):** the beacon, the strobes after taxi in, the APU after the
    transition altitude and STD in the climb stop at the first fix, as checks 1, 12, 13 and 7 measure. As D-195's table
    was written, they would have flashed for an APU started on taxi in or strobes back on to cross a runway, which the
    debrief doesn't score (D-195's anti-goal). This changes D-195's table; Dave confirmed it.
  - **A retried flight (D-108):** after an interruption the lamp windows, the altitude face and the landing facts
    start over; the cockpit's last state is kept.
  - **The taxi readers:** a crossing ("cross-runway 1R, then continue taxi via …") is not a taxi instruction for the
    runway it crosses. "Continue taxi via" changes the route and keeps the runway or gate it leads to, the hold short
    after a crossing wins, and "hold short runway 1R" without "of" is read too (the KLAS calls).
  - **A replay seek or restart:** `animate` stays off until after everything the burst queued has run.
  - **The readouts:**
    - a flagged RUNWAY or LANDING RWY tag drops the heading (`PLAN 27`);
    - the arrival ATIS readout carries no time.
  - **Shared code:**
    - `crewFor` takes a delivery flag (a delivery flies the pilots only, as pricing has it);
    - `price()` keeps its own split of pilots and attendants, since it needs both rates;
    - Pre-Flight's runway tag moves into `departureView`, so both panels share it.
  - **Per-flight state:** the panel's state resets on a new planned flight, not at block out, so the engine start
    and the gate's cockpit state reach the beacon and belt lamps.
  - **Sizes:** gauges 128 px, row gaps 6 px, and readout windows 30 px on both panels, so the arrival view fits a
    760 px window on Live with the header collapsed.
  - **Implementation details:**
    - the cards and lamps are fixed QML slots fed by index (a list model would recreate them every second and lose
      the flips);
    - `AtcCard::slots` is `slotsFor`, since `slots` is a Qt macro.
- Why: Each keeps the panel and the debrief in agreement, keeps a replay true to the flight, or keeps the panel
  inside Dave's smallest window.
- Alternatives considered: replaying cockpit lines as events (replays opened minutes early); keeping the taxi-out
  route on the Arrival's TAXI; 136 px gauges with a scrolling arrival view.

## D-205 — Gauges 180 px, needles gliding over each second
- Date: 2026-11-26
- Status: Accepted; the size superseded by D-209 (200 px)
- Decided by: Dave + Claude
- Area: design
- Decision: After the first flight on 0.15.0 (version 0.15.1), the steam gauges are 180 px (they were 128, D-204) and
  a needle glides to each new sample over 1 s at a steady pace (linear), so it moves continuously a second behind the
  sim instead of jumping in 400 ms and resting (D-179, D-196). The arrival view no longer fits a 760 px window: Live
  scrolls.
- Why: Dave: the 128 px gauges were hard to read and the needles too jerky. "Being behind 1 s is ok. The airplane is
  the source of truth." The release app measured 0.26% CPU in a climb replay and a 69 MB private working set, inside
  the budget (1%, 100 MB).
- Alternatives considered: a 15 Hz SimConnect feed just for the gauges (smooth and current, but more load on the sim
  and the app for nothing Dave decides from them); bigger gauges with the header collapsing by itself in flight.

## D-206 — The gate on the panels: GATE before block out, ARR GATE in flight
- Date: 2026-11-26
- Status: Accepted (Dave approved the cards; the placement is Claude's call)
- Decided by: Dave + Claude
- Area: design
- Decision: The Pre-Flight panel's DEPARTURE group starts with **GATE** (where to load in: the spot the airplane last
  parked at, D-148, `Gate 4` shown as `4`) beside ATIS; the group's rows became Gate/ATIS, Runway/Heading,
  Condition/OAT, Wind, Altimeter. The in-flight panel shows **ARR GATE** (`arrival_gate`'s spot, D-155) last in
  Cruise, Descent and Approach, Short final and from touchdown (Landed's GATE renamed), a dash until SayIntentions
  picks it.
- Why: on the first flight the load-in line was below the fold, under the header and Pre-Flight (D-184 had taken it
  out of the header), and the arrival gate showed only in taxi in (`Taxiing to …`), though SayIntentions picked it in
  cruise.
- Alternatives considered: putting the load-in spot back in the header's origin line; ARR GATE only from the descent.

## D-207 — Finish Flight: the arrival view stays after block in
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: At block in the in-flight panel stays (gauges, the taxi card, the LANDED readouts) with a **Finish Flight**
  button right of the readouts' placard. Dave clicks it once shut down and deboarded; then the Flight Summary takes
  the panel's place (this replaces "at block in the Flight Summary takes the panel's place" from D-154 and D-194). The
  flight is still settled at block in, so money and history never wait on the click. A flight settled at startup
  (BlockTime closed at block in) goes straight to its summary, and the replay window behaves like Live.
- Why: Dave wants the arrival information while parking and shutting down, and the summary only when the flight is
  really over.
- Alternatives considered: settling at Finish Flight (a forgotten click would leave money unposted); finishing by
  itself when GSX deboarding completes.

## D-208 — Approach transitions and named visual approaches are read
- Date: 2026-11-26
- Status: Accepted (Dave asked for the fix; the details are Claude's)
- Decided by: Dave + Claude
- Area: app
- Decision: The ATC card reads a transition said as "via the KLOMN transition" and, in a clearance, as
  "approach, via KLOMN" (`CLEARED RNAV-Z 27 KLOMN`). A clearance that names no transition keeps the expect call's
  transition as its aside (`CLEARED ILS 30L`, aside `KLIDE`). A named visual approach keeps its name, in ATC
  (`EXP SWEETWATER VISUAL 27`) and in the ATIS's APPROACHES (`SWEETWATER VISUAL 27`); "the visual" and "visual
  approaches in use" (no runway) add nothing.
- Why: on the KSJC → KSAN flight the card showed `CLEARED RNAV-Z 27` without KLOMN, and APPROACHES stayed empty for
  "SWEETWATER VISUAL RWY 27 APCH IN USE".
- Alternatives considered: clearing the aside when the cleared approach names no transition (loses the transition
  Dave sets in the FMC).

## D-209 — After Dave's review of 0.15.1: 200 px gauges, a 0-500 ft radio altitude, the G on LANDING
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision:
  - The gauges are 200 px (supersedes D-205's 180).
  - The radio altitude face shows below **300 ft** above the ground and goes back to the altimeter above **500 ft**;
    its dial is **0 to 500 ft**, evenly over the whole dial, numbered 0-5 with `FT × 100` (supersedes D-203's 2,000 /
    3,000 ft and 0-3,000 ft dial). A go-around shows the altimeter at once; the radio face comes back below 300 ft
    once the airplane has climbed above 500 ft or passed the next `final_approach` marker. Claude's call: the marker
    only arms it now, since at 1,000 ft the 0-500 ft dial would sit pegged.
  - The LANDED readout's tag adds the touchdown's G after the sink rate: `−562 FPM · 1.41 G`.
- Why: Dave, after reviewing 0.15.1: bigger gauges again, and the radio altitude only for the flare.
- Alternatives considered: going back to the altimeter at 300 ft too (no buffer: flickers over uneven ground).

## D-210 — Milestone 15: altitude and speed on the header's distance line
- Date: 2026-11-26
- Status: Accepted (Dave's request; to be designed in milestone 15's plan)
- Decided by: Dave
- Area: design
- Decision: The header's distance line gains the altitude and the speed, separated by dots like the rest:
  `127 NM flown · 103 NM to go · FL350 · M.74`. The altitude reads in feet below the transition altitude
  (`12,000 FT`) and as a flight level above it (`FL350`), the same line the header's other altitudes use (18,000 ft
  in the US); the speed is **indicated**, like the airspeed gauge, in knots (`290 KT`) or as Mach (`M.74`) by D-140's
  rule (Mach from 0.70, back to knots below 0.66).
- Why: Dave wants them at a glance in the header, next to the distances.
- Settled by Dave (2026-11-26), before milestone 15's plan: the transition altitude for the switch to flight levels
  (his first note said 10,000 ft), and indicated airspeed rather than ground speed.

## D-211 — Developer mode is a `--dev` flag, built in milestone 15; milestone 16 goes
- Date: 2026-11-26
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: `BlockTime.exe --dev` shows Live's bottom row as it is today: the flight tiles (`FlightPanel`) and the
  event feed (`EventFeed`). Without the flag the row is hidden. It is its own flag, combinable with `--demo` and
  `--replay`; no setting, no UI to turn it on. It is built as the last task of milestone 15, and milestone 16 is
  dropped from the roadmap. Milestone 15 is then the last milestone to the MVP; what comes next is a new brainstorm.
  Supersedes D-199's milestone 16 and closes D-180's "until developer mode exists".
- Why: Dave: keep it simple. The flying view is the header and the panels; the tiles and the feed are only for
  reporting oddities from a flight, and a flag at launch is enough for that. Too small for a milestone of its own.
- Alternatives considered: a setting or a toggle in the app; a designed developer view with raw sim values and
  phase-rule state (the roadmap's first sketch).

## D-212 — The predictions' taxi times are Dave's own: the median of his last 5 at the airport
- Date: 2026-11-26
- Status: Accepted (the source by Dave; the median of the last 5 and the reference using it are Claude's, approved by
  Dave the same day)
- Decided by: Dave + Claude
- Area: design
- Decision: The arrival estimate (D-192) uses Dave's own taxi times instead of SimBrief's:
  - **Taxi out** at the origin: from block out to the start of the takeoff roll (the `takeoff` phase). **Taxi in** at
    the arrival airport: from touchdown (the `landing` phase) to block in. Both come from completed flights already in
    the database (`flight`, `flight_phase`); nothing new is stored.
  - The figure is the **median of the last 5** completed flights at that airport (out from it, or in to it); with
    fewer, the median of those there are; with none, SimBrief's `times.taxi_out` / `times.taxi_in`.
  - **The On time reference uses the same taxi times:** block out + taxi out + the plan's enroute time + taxi in,
    fixed at block out. It replaces D-192's "block out plus the plan's block time".
  - All the predictions come from one plain C++ calculation in `blocktime-core`, with tests; the header and the
    in-flight panel read it. The PMDG FMC's own predictions are not read (it would need a sim probe; the plan has
    what's needed).
- Why: SimBrief's default taxi times (20 + 20 min) were 27 minutes longer than the KSJC → KSAN flight's real ones
  (11 + 2), so every flight would read "Early" by about that much. Dave's own history gets closer the more he flies to
  the same airports; until then the new airline pads its schedule to look punctual (Dave's head canon).
  The median shrugs off one long wait for a runway; the last 5 follows changes in how he flies.
- Alternatives considered: Dave setting realistic taxi times in SimBrief (only as good as what's typed); a fixed
  10 + 5 min where he hasn't flown (Dave preferred SimBrief's times as the fallback); the mean of all flights.

## D-213 — Milestone 15's plan: Claude's calls for the predictions and the header
- Date: 2026-11-26
- Status: Accepted (Dave approved every call, 2026-11-26)
- Decided by: Claude
- Area: design
- Decision (plan `docs/plans/2026-11-26-milestone-15-predictions.md`):
  - **No separate "fuel against plan" readout.** The fuel gauge's amber bug shows the plan's fuel here, and FUEL AT
    LANDING with its `PLAN 6,175` tag gives the same difference in pounds (fuel now minus the plan's fuel here is
    the same number at landing), so the `+200` / `−300` the spec left without a place isn't shown twice.
  - **The plan's cruise speed bug** is the navlog's planned indicated airspeed at the next fix, in the cruise phase
    only (the gauge is indicated airspeed; SimBrief's cruise Mach isn't).
  - **The distance line's altitude and speed** show from liftoff to touchdown; on the ground they'd read 0 KT and the
    field elevation.
  - **Prediction readouts tick, never flip** (like FUEL REMAINING): their times and distances change every minute.
  - **The rows:** Climb is SOULS, FUEL REMAINING, CRUISE, TOP OF CLIMB, TOP OF DESCENT, LANDING; Cruise is SOULS,
    FUEL REMAINING, CRUISE, DEST ATIS, TOP OF DESCENT, LANDING, FUEL AT LANDING, ARR GATE (two rows of four).
  - **A plan without navlog times** gets no predictions: the header falls back to the old estimate (block out plus
    the plan's block time), without the `~`, and the readouts show a dash.
  - **A replay's taxi history** is only the flights that blocked in before its block out, so it shows what Live
    would have shown.
  - The predictions live in the header model (it already owns the route progress); the in-flight model reads them
    from it.
- Why: each follows from the spec with the least new structure; the alternatives below add a screen element or a
  second copy of the route progress for no gain Dave asked for.
- Alternatives considered: a FUEL readout with `+200`; SimBrief's cruise Mach as the bug (the gauge is in knots); a
  separate prediction model owning its own route progress.

## D-214 — Dispatch moves off Live: set up, import, review, then accept
- Date: 2026-11-27
- Status: Accepted (direction; the detailed design follows in the post-MVP brainstorm)
- Decided by: Dave
- Area: design
- Decision: Setting up a flight is separate from the Live dashboard. New Flight (destination, flight number, options)
  closes, and until the flight is accepted Live shows only Import SimBrief plan, reopen the New Flight window, and
  Cancel flight. Importing the plan gives the full money breakdown, with how each line was worked out; Dave then
  accepts the plan or cancels the flight. Only an accepted flight puts Live into Pre-Flight with the header.
  Replaces the planned flight panel's mix of setup buttons and estimate (design.md §13.2-13.3).
- Why: the planned flight panel is the last panel in a debug state; setup steps and in-flight reference don't belong
  on one panel, and Dave wants to see how each money line was reached before committing.
- Alternatives considered: restyling the planned flight panel in place (keeps the two jobs mixed).

## D-215 — Maximize payload on free flights
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: New Flight gets a "Maximize payload" option on free flights only: every seat filled, plus belly cargo
  (on passenger airliners that can carry it) up to max payload (MZFW − empty weight). Available from day one, no
  unlock. The landing-weight warning still applies.
- Why: Dave wants to fly at heavy weights, and it earns more; the gain is modest by day (loads already roll 90-100%),
  so it needs no unlock to stay balanced.
- Alternatives considered: unlocking it per airplane after 15 hours on that airplane (Dave's first idea).

## D-216 — Short legs pay at least as well per hour of Dave's time as long ones
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: A design rule for every money change: profit per hour of Dave's time (block time plus about an hour at
  the gates) is at least as high on short legs as on long ones. Today's fixed part of the fare ($90 economy) already
  does this: about $5,800 per hour at 150 nm against $2,900 at 2,800 nm on a 737-800 all-economy (Claude's estimate).
- Why: short legs are the ones Dave enjoys; in FlyHub they earned little, which felt like a penalty for not wanting
  eight hours of cruise.
- Alternatives considered: none; this is a guard on the money item (D-218).

## D-217 — Earnings target: 20 of Dave's own flights a month ≈ 1.5× one airplane's lease
- Date: 2026-11-27
- Status: Superseded by D-283
- Decided by: Dave + Claude
- Area: design
- Decision: With no rotations, about 20 of Dave's own flights a month (his average of 5 a week) should earn about
  1.5× the lease of the airplane flown: about $350k on a 737-800 ($235k lease), roughly $17-18k a flight.
- Why: at today's rates 20 short legs in a 737-800 only break even (~$240k against $235k), and a BBJ2 clears ~$24k
  over its lease. Flying every day for a month should visibly put the airline ahead, with a second airplane a few
  months away.
- Alternatives considered: break-even (today's result, the FlyHub feeling); clearly more generous.

## D-218 — Fares move toward real ones; what else bends is settled in the money item
- Date: 2026-11-27
- Status: Accepted (direction); the rates themselves are designed later, checked against Dave's real flights
- Decided by: Dave
- Area: design
- Decision: Passenger fares move toward real-world levels. Today's economy fare ($112 at 300 nm, $150 at 800 nm) is
  roughly a third to a half of a real one-way ticket (BTS: about $307 average one-way, 2026). Realistic fares alone
  can't meet D-217 at 20 flights a month (real airlines fly an airplane ~180 legs a month), so the money item also
  decides what else changes. Claude leans towards charging the lease by use (per block hour flown) until rotations
  exist; the alternatives are cheaper monthly leases or fares above real.
- Why: "They don't feel realistic, unless we were operating Spirit Airlines." (Dave)
- Alternatives considered: raising today's fares above real (unrealistic the other way); cheaper monthly leases.

## D-219 — The lease is charged by use
- Date: 2026-11-27
- Status: Accepted (direction); the rate is designed in the money item
- Decided by: Dave
- Area: design
- Decision: An airplane's lease is charged by use (per block hour flown) rather than as a fixed monthly charge
  (design.md §5). Settles D-218's open question in favour of realistic fares with a lease that scales with use.
- Why: Dave flies about 20 legs a month in total; a monthly lease made a second airplane a steady loss until
  rotations exist, and made realistic fares unable to meet the earnings target. No idle or lease-start charge:
  the slots earned by flying (D-131) already stop the whole catalog being leased on day one. Section 5's monthly
  charges, prorated returns and D-132's rationale are rewritten in the money item.
- Alternatives considered: cheaper monthly leases; fares above real (D-218); a lease-start fee or monthly standby
  charge for idle airplanes (not needed with D-131's slots).

## D-220 — A difficulty setting: flights per month
- Date: 2026-11-27
- Status: Superseded by D-291 (dropped)
- Decided by: Dave + Claude
- Area: design
- Decision: One number, `flights_per_month` (in `rates.yaml` until a settings screen exists), sets how much Dave
  expects to fly. It drives one multiplier on fares and cargo rates, and the load rules. **20 is the default**: about
  20 own flights a month put the airline clearly ahead (D-217's ~$350k a month on a 737-800, ~$17-18k a flight),
  with realistic fares (D-218). **10 or fewer:** a larger multiplier and full loads, with a warning that fares and
  cargo rates are unrealistic. **30 or more:** harder, and Maximize payload is not offered (amends D-215). The
  multiplier applies only to legs Dave flies; background legs always earn at the realistic rate, so the fleet economy
  is the same at every level. A change applies from the next flight planned; settled flights stay as they are.
- Why: Dave's idea: players with less time still get a satisfying airline, and the default stays realistic. 1.5x
  rather than break-even at the default (Claude's recommendation, Dave agreed) because the airline has to grow
  before rotations can carry it.
- Alternatives considered: one fixed target for everyone (D-217); scaling each rate separately.

## D-221 — Growth is gated by flying; money is the reward
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: A design rule for the money item and everything after it: what BlockTime gates is flying in the sim, not
  money. Aircraft slots are earned by Dave's hours (D-131) and a rotation's legs must each be flown once before it
  can be assigned (D-075). Money is the reward for putting in the time, so the rates should make that time feel
  rewarded rather than act as a second gate.
- Why: "The growth gate in BlockTime isn't money, it's flying in the sim. The money is the reward for putting in the
  time." (Dave)
- Alternatives considered: none; this frames D-216 to D-220.

## D-222 — An accepted flight's money is locked
- Date: 2026-11-27
- Status: Accepted (built in the dispatch milestone, with D-214's accepted state)
- Decided by: Dave
- Area: app
- Decision: When Dave accepts a flight (D-214), its money breakdown and the rates behind it are stored with the
  planned flight. At settlement the accepted lines are posted as accepted. Only pilots, flight attendants and
  maintenance (from the real block time) and fuel (the fuel added) are worked out again, with the rates locked at
  acceptance. A later edit to `rates.yaml` doesn't change a flight that's already accepted. Supersedes D-109's "rates
  come from `rates.yaml` as it is at settlement".
- Why: Dave's answer to review finding 4.2. What he accepted is what he gets, which D-214's "review, then accept"
  implies; the costs that depend on how the flight went still follow what happened (D-109).
- Alternatives considered: keep D-109 (re-price everything at settlement from the rates then in force).

## D-223 — The preview's fuel line is the fuel to add
- Date: 2026-11-27
- Status: Accepted (built in fix step 3, before dispatch)
- Decided by: Dave
- Area: app
- Decision: Once a plan is imported, the preview's fuel line is the fuel to add: the plan's ramp fuel minus the fuel
  on record for the airplane, never below 0, at the planned flight's locked price. That's what settlement charges
  (D-109). Before a plan, the preview still shows "+ fuel". Supersedes D-104's en-route burn for the fuel line.
- Why: Review finding 4.1. On the first leg after a delivery the settled fuel line was 1.5–2× the preview, which broke
  the rule that the preview is honest.
- Alternatives considered: keep the en-route burn (simpler, but never what is charged).

## D-224 — Event logs are kept; nothing prunes them
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: recorder
- Decision: Event logs stay on disk with no pruning, as they always have. "Kept 30 days" was never true: the readers
  look at the last 30 log files (settlement looks at 7). The statements in CLAUDE.md, the README, the specs and code
  comments are corrected. D-137 and D-174 said the log expires; that part of their reasoning is void.
- Why: Review finding 8.2. Keeping them is good for history: every flight can still be measured again or backfilled
  (findings 1.6 and 2.3). They grow about 3–17 MB a flying day, which is fine on Dave's disk.
- Alternatives considered: prune logs older than 30 days (would make the docs true, but needs the tracks stored in
  the database first, finding 2.3).

## D-225 — The review's fix order is approved
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: process
- Decision: The five steps of the 0.16.0 technical review's fix order (`docs/reviews/2026-11-27-technical-review.md`)
  are done in order, starting with step 1, "protect what can't be undone", before the dispatch milestone.
- Why: Dave approved the order as written.
- Alternatives considered: going straight to dispatch and fixing along the way.

## D-226 — Development never writes to Dave's airline; a backup before every migration
- Date: 2026-11-27
- Status: Accepted (the fix, review 1.1 and 1.5, approved in D-225); the details below are approved by Dave on 2026-11-28
- Decided by: Dave (the fix), Claude (the details)
- Area: app
- Decision: All data lives in one folder, `dataDir()`: `%LOCALAPPDATA%\BlockTime` unless the app picks another at
  start. `--data-dir <folder>` picks one. The debug build defaults to `%LOCALAPPDATA%\BlockTime-dev`, made on its first
  run as a copy of the real folder (the database through `VACUUM INTO`, the `.yaml` files, `settings.json` and the
  event logs); deleting it takes a fresh copy. `--demo` and `--grab` (outside `--replay`) work on a scratch copy in
  `%TEMP%\BlockTime-scratch-<pid>`, deleted at exit; they read the copied folder's event logs in place, start no
  recorder, take no mutex and make no Claude calls, and their `errors.log` lines go to the folder they copied; copies
  a day old, left by a run that was killed, are deleted at the next. `BlockTime.ini` (QML preferences) lives in the
  data folder. The map tile cache stays in the real folder for every run. Separately, `openAirlineDatabase` copies an existing airline to
  `blocktime.before-schema-N.db` before running any pending migration, and doesn't migrate if it can't.
- Why: Review finding 1.1 (Critical): the debug build, `--demo` and `--grab` migrated and settled Dave's real database.
  A draft migration would have been applied to it for good. The backup covers what's left: a migration that turns out
  wrong in a release.
- Alternatives considered: opening read-only for `--demo` and `--grab` as `--replay` does (would break New Flight,
  Cancel and the lease tick on the screens being checked); an empty dev folder (nothing to look at without setting up a
  second airline).

## D-227 — Every flight event goes through the outbox; recorder problems show on Live
- Date: 2026-11-27
- Status: Accepted (the fix, review 1.7 and 1.8, approved in D-225); amends D-049 and D-211
- Decided by: Dave (the fix), Claude (the details)
- Area: recorder
- Decision: D-049's outbox now holds every event that is part of a flight's history, not only block events: the flight
  events, `cockpit` while a flight is open and the app's events (ATIS, ATC, arrival gate). A recorder problem (events
  held, or a log folder that can't be written) is a `recorderProblem` text on the bridge, shown in Live's Not recording
  banner ahead of any mismatch, with or without `--dev`. A log folder that can't be written at start is tried again
  every 5 s instead of the recorder ending.
- Why: settlement's phases, the debrief's measurements and the landing rating are all read back from the log, so a
  lost touchdown line is lost history (review 1.7). D-211 hid the event feed, and with it D-049's warning (1.8).
- Alternatives considered: a separate status line in the header (the banner already exists for "events aren't being
  recorded").

## D-228 — A flown flight that hasn't settled waits, and can't be cancelled
- Date: 2026-11-27
- Status: Accepted (the fix, review 1.2 and 1.4, approved in D-225)
- Decided by: Dave (the fix), Claude (the details)
- Area: app
- Decision: Once a block in is seen, or the log shows the planned flight flown, the flight is "waiting to settle" until
  it settles: Live's notice says "Flown, waiting to settle: <why>", Cancel is refused, and the minute tick tries again
  (no restart needed after fixing `rates.yaml`). Settlement reads every log file from the planned flight's day on,
  not the last 7. At start and on the tick a flown flight settles before the leases. A cash, fleet or hours read that
  fails stops the lease run with an error instead of counting as 0. A failed settle goes to `errors.log`, as does a
  flight that settled without its debrief, with the reason.
- Why: review 1.2 (Cancel could throw away a flown flight that hadn't settled) and 1.4 (a failed read returned
  airplanes as unpaid, for good).
- Alternatives considered: settling at default rates when `rates.yaml` doesn't read (ledger lines are permanent).

## D-229 — Closing the window mid-flight asks first
- Date: 2026-11-27
- Status: Accepted (the fix, review 1.9, approved in D-225)
- Decided by: Dave (the fix), Claude (the wording)
- Area: app
- Decision: While the recorder has a flight open, closing the window shows "A flight is open": Keep flying, or Close
  and discard. It also asks while events are held after block in (D-227), since a block in that isn't written never
  settles. `--demo` and `--grab` aren't guarded (they record nothing). D-046 and D-072 stand: a flight closed this
  way is still interrupted and discarded.
- Why: one click on the X discarded a whole leg's money and history without a word (review 1.9).
- Alternatives considered: keeping the recorder running in the tray (a bigger change to D-046).

## D-230 — A flight's lines are read from its block out, and read once at block in
- Date: 2026-11-27
- Status: Accepted (the fix, review 5.1, approved in D-225; the method is Claude's)
- Decided by: Claude
- Area: app
- Decision: `loadFlightEvents` finds the flight's `block_out` line by text first (newest file first, only matching
  lines parsed), starts at that file (or earlier, while a file starts inside the 30-minute lead-in), and skips lines
  before the lead-in by their leading `ts` without parsing the JSON. Without a `block_out` in the writer's compact form
  it parses everything, as before (each file is then read twice: about 10% over the old cost, for a flight whose log
  is gone or an unknown id). At block in, the lines settlement read are handed to Claude's review
  (`PlannedFlightModel::takeSettledLines`); Retry and a review at startup still read the log.
- Why: settling and the review each parsed every line of up to 7 and 30 day files on the GUI thread. On Dave's logs
  (31 MB) the latest flight now reads in 70 ms instead of 855 ms, and the review adds nothing; a flight days back reads
  in 140–300 ms (the text search walks back through newer files). All 17 of Dave's flights read back identically to
  the old reader, in all four of its modes.
- Alternatives considered: the review's type pre-filter (the debrief needs the telemetry, so it would save little);
  using the flight id, which is the release time, to pick the file (faster, but ties the reader to how ids are made);
  reading on a worker thread (the review's "medium" fix; not needed at these times).

## D-231 — Regexes are built once; the ATC card reads each message once
- Date: 2026-11-27
- Status: Accepted (the fix, review 5.2, approved in D-225)
- Decided by: Claude
- Area: app
- Decision: Every `std::regex` in the ATC instruction reader, the clearance parser and the ATIS wind reader is built
  once (namespace-scope or function `static`). `AtcCard` keeps each message's `SlotChange`s, read when the message
  arrives; a rebuild (every message, go-around and touchdown) only replays them. The cache can't go stale: a new plan
  or flight already clears the messages.
- Why: MSVC builds a `std::regex` slowly, and each new message re-read every earlier one, so a flight cost O(n²)
  regex builds on the GUI thread. The KSAN–KSJC fixture's 54 messages went from 78 ms to under 1 ms.
- Alternatives considered: a different regex library (a new dependency for a cost that's now gone).

## D-232 — Needles glide only while the panel shows; the glide stays 1 s
- Date: 2026-11-27
- Status: Accepted (Dave kept the 1 s glide after seeing the measurements, 2026-11-27)
- Decided by: Dave + Claude
- Area: app
- Decision: The in-flight panel's needles glide only while the panel is visible (hidden before block out and after
  block in, or Live not the current page). The glide stays 1 s (D-205): it's inside the 1% budget.
- Why: a needle always moving keeps the window drawing every frame. Measured on the release build in a 1× replay of
  Dave's KSJC–KSAN leg (CPU of one core / of the whole 16-thread machine, as Task Manager counts it):

  | Glide | Cruise | At the gate after block out |
  |---|---|---|
  | 1 s (D-205) | 4.7–6.2% / 0.30–0.39% | 4.3% / 0.27% |
  | 400 ms | 3.4% / 0.21% | 2.7% / 0.17% |
  | none | 2.0% / 0.13% | 0.2% / 0.01% |

  A minimised window costs 0.7% of a core with the glide on (Qt stops drawing it), so the gate doesn't look at the
  window. The hidden-panel case the review describes (fuel ticking at the gate before block out) didn't show in the
  replay (0.1%), so the gate's saving there is unmeasured.
- Alternatives considered: a 400 ms glide (about half the cost, needles jumpier: Dave's call, D-205); no glide.

## D-233 — Dispatch on Your Flight: the flow
- Date: 2026-11-27
- Status: Accepted (design: `docs/dispatch.md`); the route field superseded by D-250. First committed by mistake as a second D-222; renumbered.
- Decided by: Dave + Claude
- Area: design
- Decision (refines D-214):
  - **Live is renamed Your Flight.** Dispatch happens there, not in a dialog or a separate page: Your Flight shows
    either the dispatch screens or the dashboard, never both (approach C; a Dispatch page was rejected as too close
    to FlyHub's, a dialog as too small).
  - **The form:** Fleet → an airplane → Create New Flight (later also the Flight Board) opens Your Flight with the
    form pre-filled; opening Your Flight directly gives an empty form. Fields: airplane, destination, flight number,
    fully loaded (D-215) or random, plus today's options (the BBJ2's VIP airliner / charter, belly cargo on random
    loads, delivery flights forced empty), **additional fuel** in pounds, and the **route**: Dave's last route on
    the leg if he changed SimBrief's, else SimBrief's own, with a switch between them.
  - **Dispatch** rolls the loads (once: no hidden rolls) and opens the dispatch report before import.
  - **Import from SimBrief** (Re-import after the first) checks the plan against the flight: passengers exactly,
    cargo within about 1% or 100 lb, destination, airplane and flight number. A mismatch is refused, saying what to
    regenerate, with Open SimBrief pre-filled with the right values; a refused re-import keeps the plan already
    imported. A re-import changes fuel, route, block time and the money lines that follow; never the loads. After
    Accept it replaces the accepted breakdown (D-222) without asking again, worked out with the rates locked at
    acceptance.
  - **Accept** puts Your Flight into Pre-Flight. **Cancel flight** stays until block out.
  - **Money locks at block out**, and so does Re-import: after block out nothing a re-import could change matters
    (fuel and crew are fixed, a reroute's time is settled at block in, a diversion closes where Dave parks).
  - **View Dispatch Report** opens the accepted report in a popup during the flight; Re-import is there until block
    out, read-only after.
  - **Settled at block in, unchanged (D-208):** the button after block in is renamed **Settle Up** and only reveals
    the summary. At Gate Turnaround goes back to the form pre-filled for the same airplane; Done for now clears it.
  - **No runway check** on the report: the length check is New Flight's, and the runways are suggestions ATC may
    change.
- Why: Dave's flow from the brainstorm of 2026-11-27; the real-world parallels (captain's extra fuel, a better route)
  are why the form takes extra fuel and remembers routes.
- Alternatives considered: a three-step dialog (A); a Dispatch page in the sidebar (B); re-import allowed until block
  in (Dave asked what it could change after block out: nothing).

## D-234 — The dispatch report's look: the ring, the flipboard, load and plan
- Date: 2026-11-27
- Status: Accepted (Dave: "perfection"; design: `docs/dispatch.md`). First committed by mistake as a second D-223; renumbered.
- Decided by: Dave + Claude
- Area: design
- Decision: The mockup "The dispatch report" on the canvas https://claude.ai/artifact/N81DAojKWXThKyjb9itke7 (board
  `Final`) is the design:
  - **The money card:** a ring (the fares as the whole circle, each cost a slice in colour families: fuel red,
    airports orange, crew and airplane purple, service and route blue; what's left a green arc; the profit in the
    centre). Hovering a slice lifts it outward with its name and amount; clicking it selects it. Beside it a
    **split-flap board**, one row per line plus fares at the top and profit at the bottom, costs settling in amber,
    fares and profit in green. On the right, the selected line's working (and the change since booking, e.g. the
    extra fuel), with Accept and Cancel flight under it.
  - **Before the first import:** the board shows the labels with blank value tiles, the ring an empty track with
    only a dash in the centre, the plan card the three steps (Open SimBrief, Generate, Import) with Open SimBrief ↗
    and Import from SimBrief centred under them, the load card filled (the loads are rolled at Dispatch) with
    takeoff and landing weight "after import", Accept greyed.
  - **Import** flips the values in once, row by row (a one-time animation, allowed like the gauge needles); a
    re-import flips only the rows that changed (the Flight Board's rule, D-144).
  - **Load card:** a seat strip, bags and holds, and ZFW, TOW and landing weight as bars with each limit marked.
    **Plan card:** the departure and arrival with an altitude-coloured line, runways, SID and STAR, and cruise,
    distance, block, block fuel, burn and arrival time.
  - No paper document (Dave dislikes SimBrief's) and no runway lamp; the instrument-panel lamps and the bar charts
    were tried and dropped.
- Why: "It has to have a cool factor"; the ring echoes the gauges and the board the Flight Board to come.
- Alternatives considered: A (instrument panel with lamps), B (vertical waterfall), B2 (stacked horizontal bars),
  C (costs on a flight timeline), a grouped list.

## D-235 — The flight summary and the debrief: the look
- Date: 2026-11-27
- Status: Accepted (Dave: "I love it. no notes" and "perfect"; design: `docs/dispatch.md`)
- Decided by: Dave + Claude
- Area: design
- Decision: The mockups "Flight summary" and "Debrief" on the canvas https://claude.ai/artifact/N81DAojKWXThKyjb9itke7
  (boards `Summary` and `Debrief`) are the design.
  - **Summary:** the header with Replay, Done for now and At Gate Turnaround; the map with the altitude-coloured track
    and block, fuel used and out/in readouts over it (each against the plan); a score card (score ring, stars,
    touchdown sink and G, a line on the touchdown, Debrief) and a "what this flight moved forward" card (hours with a
    bar to the next slot, this flight's share shown, and small milestones, with the new cash balance); then the money
    as on the dispatch report, settled, with an amber tag on each row that moved since the dispatch report and why.
    The board flips in once when Settle Up reveals it.
  - **Debrief:** replaces the summary in place on Your Flight and Flights, with ← Summary (not a modal: it's long,
    and Flights shows it too). The score ring with how it was reached and the last-10 average; Claude's review with
    a "…more" link that expands to the full review, and the "to work on" items as chips; the checks as the dashboard's
    glass lamps under the six-stage bar, each clickable for what was measured and what passes (green passed, red
    missed, dark not checked); the landing as a top-down runway with the touchdown and aim-point zone, the stars,
    and tiles for sink, G, bounce, speed against VREF, pitch, bank and wind.
- Why: the payoff moment of the game; the same ring, board and lamps as the dispatch report and the dashboard.
- Alternatives considered: a debrief modal; the money as the summary's hero (it was the dispatch report's).

## D-236 — Accept marks the start of a flight in the log
- Date: 2026-11-27
- Status: Accepted (built in milestone 16)
- Decided by: Dave + Claude
- Area: recorder
- Decision: Accept on the dispatch report (D-233) writes a `flight_accepted` line with the planned flight's id, and
  a telemetry and cockpit snapshot, so a reader starting there knows the state. That line is where the flight's
  lines start, replacing today's guess (30 minutes before block out, no earlier than the previous block in; D-177).
  - **The replay** starts 30 s before the first real event after the marker: a GSX service requested, the beacon
    on, or block out, whichever is first (was 15 s before the first event, D-178). **Doors don't count:** GSX can
    open and close them over and over (Dave).
  - **The debrief's lead-in starts at the marker too** (Dave, the same day), instead of D-162's 30 minutes before
    block out. Check 1 needs the cockpit state at the push, which the snapshot gives. It applies to flights settled
    from milestone 16 on: stored measurements are never re-measured, and a split old flight's file starts where
    today's lead-in does, so re-running the debrief on it gives the same result.
  - **Re-accepts and retries:** the flight starts at the last `flight_accepted` for its planned flight. An
    interrupted attempt (D-072) keeps its plan and its Accept, so a retry starts no earlier than the interruption.
  - **Flights flown before it** have no marker. They keep today's rule, which the splitter applies once (D-237).
  - **The flight id doesn't change:** it stays the parking brake release time.
- Why: the start was guessed backwards from block out. It could open on the previous leg's arrival or on a long idle
  wait at the gate, and a fixed 30-minute lead-in can miss the start of a long GSX boarding. Accept is the moment Dave
  commits to the flight, and the moment the money locks in (D-222).
- Alternatives considered: the first door opening (unreliable with GSX); keeping the lead-in heuristic.

## D-237 — One log file per flight; old logs split once and kept
- Date: 2026-11-27
- Status: Accepted (built in milestone 16b, 0.19.0; the splitter done by hand instead, D-259); when the file ends superseded by D-253
- Decided by: Dave + Claude
- Area: recorder
- Decision: From Accept, the recorder writes the flight's lines to a file of its own. Only the recorder writes the
  log (D-008): the app tells it about Accept, and it switches files, so no line falls between two files.
  - **When the file starts:** it opens with the `flight_accepted` line and its snapshot (D-236).
  - **When it ends:** it stays open through block in, the ATC log fetched after it (review 5.4) and deboarding
    (D-137). It closes when deboarding ends, at the next Accept, or when the flight is cancelled. A cancelled
    flight's file is kept like any other.
  - **Lines outside a flight** still go to a daily "between flights" file: the sim connecting, waiting at the gate
    before Accept, after deboarding. Nothing is lost.
  - **An interrupted attempt and its retry** share the Accept, so they share the file. Readers already tell flights
    apart by `flight_id`.
  - **Readers** (settling, recovery after a crash, the debrief, the replay, the Flights map) read the flight's one
    file. A flight can no longer cross a file, and the "last 7 / last 30 files" limits go away.
  - **A one-time splitter** copies each flight in the old daily logs into a file of its own, using today's start
    rule. **The old daily logs stay where they are, untouched** (never deleted, D-224), so a bad split can be
    redone from them. After the split, the readers only know the new layout.
  - File names, folders and how the splitter runs are settled in milestone 16's plan. The recorder spec
    (`recorder.md`) and `database.md`, where it applies, are updated when it's built.
- Why: one flight in one file makes every reader simpler and faster. The midnight and lookback cases disappear, and
  so does the work fix step 2 did to step back across files (D-230). Keeping the originals makes the split safe to
  try.
- Alternatives considered: keep the daily logs and read from the Accept marker (still crosses midnight); readers that
  understand both layouts forever (two code paths for one fact).

## D-238 — Fix step 3's calls: pricing from raw facts, lines with workings, migration 10's scope
- Date: 2026-11-27
- Status: Accepted (confirmed by Dave, 2026-11-27)
- Decided by: Claude
- Area: app, data
- Decision:
  - **No shared builder for the money inputs (review 4.3).** `PriceInput` carries the raw facts (cruise speed, the
    plan's block time and ramp fuel, the fuel on record, the fuel added at settlement) and `pricePreview` works out the
    block time and the fuel to add (D-223), so New Flight's draft and `priceInput(PlannedFlightView)` only copy fields.
    A test checks that a draft's preview equals the planned flight's right after it's created, for passenger, delivery,
    VIP and charter flights (the test airline has no freighter).
  - **Lines carry their working (review 4.4).** Each `MoneyLine` holds its quantities and a rate per a basis and unit
    ("5,900 lb × $41 / 100 lb"); the amount is computed from them, so the two can't disagree. Rates show whole dollars
    bare, else two decimals, up to four only when needed; quantities show one decimal at most. Lines read back from
    the ledger have no working until D-222 stores the accepted ones. One adapter, `moneyLinesToQml`, gives QML
    `{category, label, amount, working}`. Not yet carried: the fuel line's derivation ("9,200 lb block fuel − 3,300 lb
    on board = 5,900 lb added", dispatch.md), and hours precise enough that "2.96 h" doesn't show as "3 h". The
    dispatch milestone adds both when the working is first shown.
  - **Rebuild migrations (review 1.5).** A migration flagged `rebuild` runs with foreign keys off, must leave
    `PRAGMA foreign_key_check` empty before it commits, and turns them back on whatever happens.
  - **Migration 10's scope (review 2.1).** Only the flight kinds (`flight_kind`) and return reasons (`return_reason`)
    become lookups. `aircraft_type.family` and `role` stay `CHECK`s (D-039 fixes the families; every type has a role,
    D-090). `airplane.monthly_lease_cents` waits for D-219's per-hour lease (review 2.2, fix step 4). The cargo rule
    `CHECK (cargo_lb = 0 OR kind IN ('passenger', 'cargo'))` stays, since it names two kinds rather than the set.
- Why: The review asked for one builder, but once the logic moved into pricing there was nothing left to share; the
  agreement test is what catches a field one copy misses. The working is needed by the dispatch report and summary
  (dispatch.md), and computing the amount from it keeps the explanation honest. The other `CHECK`s aren't sets that
  grow, or are reshaped by a later decision anyway.
- Alternatives considered: a builder function taking the airplane's facts (a long parameter list duplicating
  `PriceInput`); a free-text basis string per line (can't be checked against the amount); turning family, role and the
  lease into lookups in the same rebuild.

## D-239 — Milestone 15b, Fleet, comes before dispatch, built as one milestone
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: The fleet work in `docs/fleet.md` (slots, the Fleet screen, Add Aircraft from a SimBrief screenshot, the
  aircraft screen, return, instant delivery, the aircraft files) is **milestone 15b**, built before milestone 16
  (dispatch), as one milestone in one session (D-121), from the data up: the aircraft files and migration 11, the slot
  rule, the Fleet and aircraft screens with Return, Add Aircraft with the screenshot reading, New screenshot, instant
  delivery. Dave tests it once at the end.
- Why: Dave wanted the fleet before dispatch. None of the pieces is much use alone, and milestone 16's start (Fly on
  a card) depends on the new Fleet screen. "15b" because the docs and many decisions already call dispatch 16.
- Alternatives considered: two milestones, the screens first (planes would still come from `airline.yaml` in
  between, and the schema would change twice); Add Aircraft first behind today's table (a button on a screen about
  to go); renumbering dispatch to 17.

## D-240 — Slots: 2 to start, one more every 10 hours, at most 20
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: The airline starts with 2 slots and earns one more for every 10 h of Dave's block time, up to 20 (slot 3
  at 10 h, slot 4 at 20 h … slot 20 at 180 h). Supersedes D-131's growing steps (10, 30, 60 h …). Hours are counted
  as before (D-114), and slots still cap the airplanes in the fleet when one is leased.
- Why: Dave's rule for the in-app fleet: a steady pace, and 20 airplanes is plenty for one pilot.
- Alternatives considered: D-131's steps, each slot 10 h dearer than the last; no cap.

## D-241 — Fleet is the slots screen: cards with Fly and Manage
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: app, design
- Decision: The Fleet table goes; Fleet opens a "character sheet" (`docs/fleet.md`): the airline on the left (slots
  open, the bar to the next slot, hours, cash), a card per airplane on the right, then empty slots ("+ Add
  aircraft") and a row of locked ones with their hours. A card leads with the type and layout, then the
  registration, where it is, its fuel and its current leg. Its main button is Continue Flight, Fly Delivery,
  Continue Journey, Fly This Leg or Fly, first that applies; **Manage** opens the aircraft screen (the airplane on the
  left with New screenshot and Return, its values in cards on the right). The glyph is green when Dave can fly the
  plane, amber awaiting delivery, grey in the air; rotation and journey planes get a teal or violet border and
  ribbon. Supersedes D-097's table.
- Why: Dave: like an RPG's armour slots, and the place a flight starts. With at most 20 airplanes a sortable table
  adds nothing, and a card with its own Fly button is one click on the plane.
- Alternatives considered: keeping the table with a separate Manage Fleet screen (Dave's first idea, dropped as two
  screens for one job); for the slots, an inventory grid of all 20 or a progress track of hours; for the glyph,
  colour by what the plane belongs to (rotation, journey) with its angle for "in the air".

## D-242 — Airplanes are added in the app from a SimBrief screenshot read by Claude
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: app, data
- Decision: Add Aircraft takes a screenshot of the airplane's SimBrief airframe page; Claude (Messages API) reads the
  registration, Fin Number, Internal ID, base type, Max Passengers, passenger and bag weight, the weights, Max Cargo
  and Min Runway, and Dave checks them before Lease. The base type must be one a supported type accepts; **Max
  Passengers must equal a layout's seats exactly**, which picks the layout (and the type, where types share a base
  type); **SimBrief's Max Cargo is the holds' total**, split in the layout's shares. Every limit comes from the
  screenshot; passenger and bag weight are per airplane (the BBJ2's VIP bags are set in its SimBrief airframe). A
  new screenshot updates an airplane later. Supersedes D-076's airplanes in `airline.yaml`, D-087's typed
  registration and SimBrief ID, and D-100's catalog defaults with per-airplane overrides.
- Why: SimBrief is the source of truth for an airplane's weights, and Dave makes a SimBrief airframe per airplane
  anyway. Copying the page's text gives the labels without the values; SimBrief has no airframe API. Matching seats
  exactly keeps the class split and the loads in step with SimBrief.
- Alternatives considered: typing the values in a form; layouts typed per airplane in the form (flexible, but the
  class split and holds retyped for every plane).

## D-243 — Supported aircraft are data files shipped with the app
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: data, build
- Decision: `catalog.yaml` in `%LOCALAPPDATA%` is replaced by one YAML file per type in `data/aircraft/`, copied next
  to `BlockTime.exe` by the build. A file holds the type's values (family, role, turnaround, cruise speed, lease,
  sim folder, wingspan), the SimBrief base types it accepts, the delivery fee rate and its layouts (seats per class,
  each hold's share of Max Cargo and loading ratio). Supporting a new aircraft means adding a file; the file leaves
  room for recorder specifics learned on probe flights, but nothing reads them yet (D-039 stands). Partly supersedes
  D-092: the catalog doesn't move into the database.
- Why: Dave: support for a new aircraft is added by dropping in its config file, for example the FlyByWire A320
  after probe flights.
- Alternatives considered: the catalog in the database with a settings screen (D-092); keeping `catalog.yaml` in
  `%LOCALAPPDATA%`.

## D-244 — Fleets are dropped
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: data, design
- Decision: Named fleets (`fleet` table, `airplane.fleet_id`, `airline.yaml`'s `fleets`) are removed in migration 11.
- Why: Dave: rotations will group the planes. The new cards don't show a fleet.
- Alternatives considered: a fleet on each card and a way to create one in Add Aircraft.

## D-245 — Instant delivery and return with a refund are built now
- Date: 2026-11-27
- Status: Accepted; the refund on return superseded by D-284, the instant delivery price by D-287
- Decided by: Dave
- Area: app, data
- Decision: Add Aircraft offers the factory delivery (as today) or **instant delivery** to any airport with a long
  enough runway. Its price is New Flight's delivery estimate (pilots only, maintenance, ATC, landing) with the fuel
  replaced by a **Delivery fee**: great-circle nm × the type's rate, roughly the fuel's cost, since no fuel can be
  estimated before a plan. The aircraft screen's **Return airplane** ends the lease with a refund for the unused
  days of the month (design.md §5). Both post ledger lines with fact rows pointing at the airplane.
- Why: Dave wants both in the first in-app fleet. Before, instant delivery and returning were on the after-MVP list.
- Alternatives considered: the factory delivery only; instant delivery as one fee per nm for everything (Claude's
  misreading, corrected by Dave); leaving the fuel out with no fee (cheaper than flying the delivery).

## D-246 — Claude's calls in the fleet design
- Date: 2026-11-27
- Status: Accepted (confirmed by Dave with the design, 2026-11-27)
- Decided by: Claude
- Area: app, data
- Decision:
  - Slots aren't stored or numbered: the cards are the airplanes in lease order, then the empty slots.
  - The plane with Dave's planned or in-progress flight has an accent-blue glyph.
  - The hold split rounds each hold down to whole pounds and gives the remainder to the last hold.
  - The refund is the month's charge × the unused days (from tomorrow) ÷ the month's days, rounded to $5.
  - The delivery fee starts at $8 per nm for the 737s and $18 for the 777s (about 11 and 25 lb per nm at $0.70).
  - An instantly delivered airplane has 0 lb fuel on record, so its first flight pays all its fuel.
  - The screenshot is read by `claude-opus-5-5` into a fixed JSON shape; a page whose weights aren't in LBS is
    refused; a failed read leaves the fields for Dave to type.
  - The screenshot's values other than today's limits go in a new per-airplane table; no row means no screenshot yet.
  - Registration, SimBrief ID and flight number are unique among airplanes in the fleet (partial unique indexes), so
    a returned plane can be leased again as a new row.
  - A new screenshot can't change an airplane's registration (it would relabel past flights).
- Why: Each is the simplest choice that keeps money and history honest; see `docs/fleet.md`.
- Alternatives considered: listed in `docs/fleet.md` next to each.

## D-247 — Milestone 15b's build-time calls
- Date: 2026-11-27
- Status: Accepted (confirmed by Dave, 2026-11-27)
- Decided by: Claude
- Area: app, data
- Decision:
  - **A missing Weight Units is accepted**; only a value other than LBS refuses the screenshot. The page's header says
    "All weights in LBS", and every value is shown for checking before Lease.
  - **A return refunds only a month already charged.** Returning on the day a new month falls due, before the minute
    tick has charged it, refunds nothing for it and charges nothing for it.
  - **The lease's cash check is the whole ledger now** (a lease is always today), not the cash as of `leased_on`.
  - **`instant_delivery` stores the factory and the airport** (`from_airport_id`, `to_airport_id`), so the ledger can
    say "N738SX instant delivery KBFI–KSAN · Delivery fee".
  - **Each aircraft file names its factory** (`factory: KBFI`), so a future type brings its own.
  - **The BBJ2 accepts SimBrief base type BBJ2** (N814SX's airframe shows Base Type BBJ2, ICAO code B738); the other
    types' base types (B736, B738, B772, B77W, B77L) are estimates until Dave's screenshots confirm them.
  - **A layout's hold shares live in `Hold::maxLb`** (renamed nothing): on an airplane it's the hold's maximum.
  - **Refusals in words before the database's CHECKs**: a 0 where the schema needs more than 0, and a re-read whose
    seat count no layout of the type has.
  - **Version 0.17.0.**
- Why: Each is the smallest choice that keeps money honest and the screens clear; see the ledger lines in
  `docs/progress.md`'s milestone 15b entry.
- Alternatives considered: refusing a missing Weight Units (a cut-off screenshot would be refused for a field that
  can't change the numbers); refunding a due-but-uncharged month (money back that never left); cash as of
  `leased_on` (always today now); the factory looked up from the type at display time (a fact the ledger should keep).

## D-248 — Screens are designed for a maximized window at 1920×1080
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: The target is a maximized window on a 1920×1080 screen: there every screen should fit and look right.
  Smaller windows (down to the minimum, 1100×600) mustn't look terrible, but may scroll where 1920×1080 doesn't. A
  maximized window on a 4K screen doesn't have to look right, only stay usable.
- Why: That's Dave's screen. Dave's screenshots on 27 Nov 2026 (0.17.0) showed every screen working at all three
  sizes; the only flaw was the aircraft screen's hold bars, whose text overflows the bars in a small window.
- Alternatives considered: designing for the minimum window (cramped at the size actually used); scaling for 4K
  (work for a screen that isn't the target).

## D-249 — The main window reopens where it was last closed
- Date: 2026-11-27
- Status: Accepted (asked for by Dave; the how is Claude's)
- Decided by: Dave + Claude
- Area: app
- Decision: On close the app saves Windows' `GetWindowPlacement` (the un-maximized rectangle and whether it was
  maximized; a minimized window counts as how it would restore) to `dataDir()\window.json`, and on start hands it to
  `SetWindowPlacement` before the window shows. A missing or unreadable file, or a rectangle on no monitor, opens the
  window centred on the main monitor as before. Only the main window; `--grab` and other platforms skip it. The file is
  kept apart from `settings.json`, which holds secrets.
- Why: Dave runs three monitors; Windows' own placement calls already handle maximized-on-a-side-monitor, mixed scaling
  and unplugged monitors, where hand-saved Qt coordinates are what makes other apps misbehave. BlockTime is
  Windows-only (MSFS 2020 is), so a Win32 call costs nothing in portability.
- Alternatives considered: Qt `x`/`y`/`width`/`height` saved from QML (wrong across monitors with different scaling);
  QSettings with Qt Widgets' `saveGeometry` (not available for a QML window); the replay window too (not asked for).

## D-250 — Milestone 16's scope: routes wait for rotations, the log files get their own milestone, block out accepts
- Date: 2026-11-27
- Status: Accepted
- Decided by: Dave + Claude
- Area: design, app, recorder
- Decision:
  - **No remembered routes in dispatch.** The form has no Route field and the dispatch page gets no `route`, so
    SimBrief picks the route as it does today. Remembering routes waits for rotations, which need a leg's typical
    route (the enroute part, without SID and STAR) for their estimates. They can then be filled in from history:
    every imported OFP is stored whole (`simbrief_plan.ofp_json`, then `flight_plan.ofp_json`), with SimBrief's
    `general.route` and the route as submitted on the dispatch page (`api_params.route`). Supersedes D-233's route
    field.
  - **The log rework is milestone 16b**, after 16: one log file per flight, the readers moved to it and the one-time
    splitter (D-237). Milestone 16 writes the `flight_accepted` marker and snapshot (D-236), into today's daily logs.
  - **Block out accepts a flight that wasn't accepted.** If Dave releases the parking brake with a plan imported but
    not accepted, the flight is accepted then, with the breakdown and rates of that moment (D-222), and recorded as
    normal. Without an imported plan it isn't recorded.
- Why: Dave: a stored route's SID and STAR belong to the runways in use that day, and BlockTime already sends the
  ATIS runways (`origrwy`/`destrwy`) for SimBrief to pick them; an old route would fight that. An OFP can't tell
  Dave's edited route from SimBrief's own (the page fills the route box itself when none is sent), so the design's
  "if Dave changed it" couldn't be built as written anyway. The log rework touches every reader under the "nothing
  lost" rule and deserves its own plan and review. Forgetting Accept shouldn't lose a flight.
- Alternatives considered: remembering every imported route and offering the last; a "Remember this route" button;
  one milestone with the log tasks last; an unaccepted flight not recorded, with a banner.

## D-251 — Milestone 16's calls, made in its plan
- Date: 2026-11-27
- Status: Accepted (confirmed by Dave, 2026-11-27)
- Decided by: Claude
- Area: app, data
- Decision (plan `docs/plans/2026-11-27-milestone-16-dispatch.md`):
  - **The accepted breakdown** is one `accepted_breakdown` with its lines and their quantities, linked to the planned
    flight (`planned_flight_acceptance`) and moved to the settled flight at settlement (`flight_acceptance`), so it
    is never copied between mirror tables. A line's rate is stored in millionths of a dollar; quantities (hours,
    passengers, pounds, miles) as `REAL`, since they aren't money.
  - **The re-import baseline is kept in memory:** a row that changed says "Was −$2,180 before the re-import", not
    the mockup's "at booking".
  - **Change flight** is offered only before Accept, and any change drops the imported plan.
  - **Fully loaded** is offered on passenger and cargo flights only.
  - **Extra fuel** goes to SimBrief as `addedfuel` in thousands with `addedfuel_units=wgt` (assumed from `cargo`;
    Dave's first dispatch with extra fuel confirms it). The report's badge shows the OFP's EXTRA fuel.
  - **The cargo check** allows `max(100 lb, 1%)` against `weights.freight_added` (freight without bags).
  - **The block-out marker** is written by the recorder before `block_out`, with `at_block_out: true`.
  - **Short board labels** for the 20 tiles ("Cabin crew", "ATC / nav", "Cargo hdlg").
  - **View Dispatch Report** is an overlay `Popup`.
  - **Version 0.18.0.**
- Why: each is the smallest choice that keeps the report honest and the schema to the rules (D-078): one breakdown
  shared by the planned and settled flight, integer rates, no NULL meaning "not accepted".
- Alternatives considered: separate accepted-line tables for planned and settled flights; storing the whole
  `rates.yaml` snapshot instead of each line's rate; persisting the re-import baseline; Change flight after Accept.


## D-252 — Milestone 16's calls, made while building it
- Date: 2026-11-27
- Status: Accepted (Claude's calls, approved by Dave on 2026-11-28)
- Decided by: Claude
- Area: app, data, recorder
- Decision (ledger: the plan's `Ruling:` lines; `docs/dispatch.md` "As built"):
  - **A fuel line with nothing to add is kept at $0** ("0 lb added") once the fuel is known, so the report shows it;
    the ledger never gets a $0 line. Live's estimate and the summary show "Fuel $0" in that case.
  - **A delivery's board has no fares row** (the plan's rule; dispatch.md first said a $0 row).
  - **Hours show two decimals** in a working when the hundredths aren't 0 ("2.96 h").
  - **A re-import after Accept** reprices the accepted lines with the plan's block time and fuel to add at the locked
    rates (the same code as settling), so catering's band and charter hours stay as accepted. The plan and the new
    breakdown are written in one transaction.
  - **An accepted flight settles without reading rates.yaml** (its rates are locked); only an unaccepted one (recorded
    by 0.17) waits for it.
  - **The block-out marker** is written by the recorder just before `block_out`, from the target, not by the tracker
    after it. The feed reads "FLIGHT ACCEPTED  KSAN → KSJC" ("(at block out)" when so).
  - **The page shows dispatch only while the dashboard header is hidden** (the same in real use; `--demo` keeps its
    made-up dashboard). The money card wraps the working under the ring and board in a narrow window.
  - **The board flips by cycling characters per tile** (the mockup's effect), once per import, on a timer that stops.
  - **The empty form points at Fleet** (no airplane picker); Change flight is a button on the report.
  - **"Load in at <gate>" is no longer shown before Accept**: it went with the planned flight panel; Pre-Flight's GATE
    shows it after Accept.
  - **`--fly <registration>`** opens the form at startup, for `--grab` checks.
  - From the milestone review: **Accept needs a readable rates.yaml** (it says why otherwise), and with rates.yaml
    unreadable **block out stores no breakdown**, so settlement waits for the file as it always has: the built-in
    default rates are never locked in. **Fleet's Fly clears a summary that's still showing**, so the form appears.
    **Cancel flight asks first** ("Keep it" / "Cancel flight"), as the planned flight panel did, and View Dispatch
    Report closes once the flight is cancelled.
  - **0.18.0.**
- Why: each is the smallest choice that keeps the report honest (what settles is what was shown) and every commit
  working; the rest follow the mockup or the spec where the plan was silent.
- Alternatives considered: a separate fuel row added by the board only; persisting the re-import baseline; a demo
  planner for `--demo` instead of `--grab` on prepared databases; FlipCard's turn for the tiles.

## D-253 — Start Recording and an end marker: the flight is what lies between them
- Date: 2026-11-28
- Status: Accepted (Dave, 2026-11-28); the details marked (Claude) are approved by Dave on 2026-11-28. Built in milestone 16b (0.19.0); closing BlockTime on the summary ends the flight too, D-260.
- Decided by: Dave + Claude
- Area: recorder, app
- Decision: A flight in the log runs from an explicit start to an explicit end, as in the VA trackers Dave has used
  (a button to start recording, one to say you're done).
  - **Accept flight is renamed Start Recording.** It still locks the money (D-222) and writes the start marker. The
    log line keeps its name, `flight_accepted` (D-236), since flights are already written with it; the feed's text
    follows the button (Claude).
  - **The end marker, `flight_finished`,** is written by the app when Dave leaves the summary with **Done for now** or
    **At Gate Turnaround**: the buttons he already presses, no new click. Its data: the planned flight's id and the
    flight's `flight_id`, and a `reason` (`done_for_now`, `turnaround`, `next_start`, `cancelled`) (Claude).
  - **If Dave never presses either** (he quits the app at the gate), the next Start Recording writes the
    `flight_finished` first; cancelling a started flight writes it too (Claude). The flight's file (D-237) closes at
    the marker, not when deboarding ends.
  - **Forgot Start Recording:** a flight accepted at block out (D-250) starts right after the last `flight_finished`
    instead of at the block-out marker, so its pre-flight is part of it. With no `flight_finished` since the split
    (the first flight after 16b), it starts by today's rule (D-177) (Claude).
  - **Ending stops recording; what hasn't finished is lost.** If GSX deboarding was requested or is in progress when
    Dave presses Done for now or At Gate Turnaround, the first press only shows a warning under the buttons (that this
    stops recording and the deboarding, not finished, will be lost); pressing the same button again does it. With
    nothing in progress one press does it, with no warning. A lost deboarding gets no `flight_service` row (D-137).
    Its lines stay in the log between flights (nothing is deleted, D-008, D-224); the flight just doesn't claim them.
    16b's plan checks whether anything else that runs after block in (the ATC log fetch, review 5.4) needs the same
    guard.
- Why: the start was a fact (Accept) but the end was a guess (the end of deboarding, which GSX may never report),
  and a flight accepted at block out had no good start at all. Two markers make "between flights" exact and give the
  fallback a real start. Dave: the warning, and losing what's unfinished, rather than holding the flight open.
- Alternatives considered: the end at Settle Up (before deboarding, so every deboarding would be lost); the end when
  deboarding ends (D-237; GSX may never finish it); collecting a deboarding still running after the end; a lead-in of
  30 minutes before block out for a flight accepted then; a new Stop Recording button.

## D-254 — The destination altimeter check counts the seconds late, like STD
- Date: 2026-11-28
- Status: Accepted (the rule by Dave; the details marked (Claude) are approved by Dave on 2026-11-28)
- Decided by: Dave + Claude
- Area: design
- Decision: Check 9 (docs/debrief.md section 2) measures the seconds from the `transition_level` marker until both
  altimeters are within 1 hPa of the destination ATIS in force at that moment (or the one before it), and passes
  within 60 s, as check 7 (STD) does. It's stored as a new part, `destination_baro_late_s` (migration 13).
  - The moments tried are the marker, then each altimeter change and each destination ATIS logged after it, so a
    setting taken from ATC before the ATIS is logged counts from when the ATIS arrives (Claude).
  - Never set: the seconds run to block in. No destination ATIS by block in: not checked (`no_atis`), as before.
  - Flights settled before 0.18.1 keep `destination_baro_off_tenths` and the old rule (60 s after the marker, ≤ 1 hPa);
    stored measurements are never rewritten (D-160). Flight 9 (KBFI → KPDX) keeps its 8.5 hPa miss and its review.
  - The cockpit lamp keeps its 60 s deadline (`kDestinationBaroDelay`), which is the same rule.
- Why: on the KBFI → KPDX delivery Dave set the right QNH 84 s after the transition level. The old check read STD
  at 60 s and stored "8.5 hPa off", which says the setting was wrong rather than late, and Claude's review invented a
  cause for it (a sim weather mismatch). Seconds late is what happened, and it reads the same way as the STD check.
- Alternatives considered: keeping the reading at 60 s and telling Claude what it saw (the summary would still say
  "8.5 hPa off"); measuring both (two numbers for one check).

## D-255 — The header's route line: flat, fixed dots, a 1 s glide
- Date: 2026-11-28
- Status: Accepted (the look by Dave; the dot spacing and the drawing are Claude's, approved by Dave on 2026-11-28)
- Decided by: Dave + Claude
- Area: app
- Decision: The header's route arc (D-182) becomes a straight, level line between the airplanes.
  - The part still to fly is dots at fixed places, every 10 px (`Theme.arcDotSpacing`, Claude), along the whole line.
    The flown line covers them as it fills in. Before, the dots were spaced from the airplane's position, so they
    crept forward with it (plainly at 10× in a replay).
  - The flown line and the airplane glide to each new value over 1 s, linearly (`Theme.needleGlideMs`), like the
    gauge needles (D-205). This is a third exception to "no continuous animations", next to D-195 and D-205.
  - To keep it cheap (Claude): the coloured pieces are painted on a Canvas when a 1% piece is added or the colours
    change, at most once a sample, and clipped to the gliding share. Only the clip and the marker move each frame.
- Why: Dave, after the KBFI → KPDX delivery: a flat line reads better, and the moving dots and the jumping marker
  looked wrong next to the gliding needles.
- Alternatives considered: repainting the whole line each frame during the glide (a Canvas paint 60 times a second
  for the whole flight); a slower glide; keeping the arc's curve.

## D-256 — DEST ALTIMETER from 200 nm, and `within_200nm` on a flight under 200 nm
- Date: 2026-11-28
- Status: Accepted (the readout and its place by Dave; the marker change and Climb's rule are Claude's, approved by Dave on 2026-11-28)
- Decided by: Dave + Claude
- Area: app, recorder
- Decision: The in-flight panel shows the destination altimeter as its own readout, DEST ALTIMETER (`30.17 inHg`,
  `SET AT TL` beside it), from the destination ATIS fetched at 200 nm (D-200).
  - **Cruise:** right after DEST ATIS, a dash until the ATIS is in. Cruise grows to nine readouts, a third row (Dave
    chose this over showing the altimeter in DEST ATIS's tag).
  - **Climb:** last, only once the destination ATIS is in, so a long flight's climb has no dash for it (Claude).
  - **Descent and Approach** keep their ALTIMETER in the arrival ATIS readouts, unchanged.
  - **The recorder's `within_200nm`** fires on the first airborne sample within 200 nm, not only where the flight
    crosses 200 nm (Claude). On a flight under 200 nm (the KBFI → KPDX delivery was 117 nm) it never fired, so the
    destination ATIS waited for top of descent. Now it fires just after liftoff, and the ATIS (with DEST ALTIMETER)
    follows. A recorder restart mid-flight inside 200 nm fires it again on the first sample: one more log line, and
    FlightWatcher's guard keeps the ATIS polling single (accepted, D-174).
  - **Its words** (from the review): Your Flight's line reads "Within 200 nm of destination", under the stage it came
    in (Climb on a short hop), shown once; Claude's timeline says "within 200 nm of the destination". "200 nm from
    destination" would be untrue on a 117 nm flight, and a review is stored once.
- Why: Dave wants the destination's setting in front of him well before the transition level; on the delivery he
  set it 84 s after (D-254).
- Alternatives considered: the altimeter in DEST ATIS's tag (two rows kept); FlightWatcher fetching the destination
  ATIS at liftoff when the route is short (the watcher doesn't know the distance; the marker is the fact).

## D-257 — A passenger's fare is rounded to $5, not the fare line
- Date: 2026-11-28
- Status: Accepted
- Decided by: Dave (the rule); Claude (business and first from the exact economy fare)
- Area: app, money
- Decision: Each per-passenger fare (economy, business, first, VIP) is rounded to the nearest $5, halves up, before
  it's multiplied by the passengers, so the line is already a multiple of $5 and needs no rounding of its own. Business
  and first are the multiplier times the exact economy fare, then rounded ($157.50 economy → $160; 3 × $157.50 =
  $472.50 → $475). Cargo and every cost line keep D-080's line rounding. Supersedes D-080's "round the line, not the
  unit" for fares only. Accepted flights keep the rates locked when they were accepted (D-222).
- Why: Dave: the fares breakdown read "140 passengers × $157.50" or worse ($0.4125-style decimals), which looked odd
  next to lines that are all whole $5. A whole fare reads like a ticket price.
- Alternatives considered: rounding only the shown rate (the working wouldn't multiply out); business from the
  rounded economy fare (3 × $160 = $480, a rounding step compounded).

## D-258 — The ring's centre goes back to the dispatch report's summary
- Date: 2026-11-28
- Status: Accepted
- Decided by: Dave (the centre); Claude (the hint line, the cursor)
- Area: app
- Decision: A click inside the ring's hole, while a line is selected, clears the selection: the centre shows the
  profit again and the working column its hint. The cursor is the pointing hand there while something is selected,
  and the selected line's working ends with "Click the centre of the ring to see the whole flight again." Clicking
  the selected row or slice again still clears it too (it always did, unnoticed).
- Why: Dave couldn't find a way back to the summary once he'd picked a line.
- Alternatives considered: a Back or Clear button in the working column; Escape; a click anywhere off the ring.


## D-259 — Milestone 16b's calls: the log's folders, the routing, the hand split
- Date: 2026-11-28
- Status: Accepted (Claude's calls approved by Dave on 2026-11-28; the two marked Dave are his)
- Decided by: Dave + Claude
- Area: recorder, app
- Decision:
  - **Folders.** `events\flights\flight-YYYY-MM-DDTHHMMSSZ-pN.jsonl` (the `flight_accepted` line's time to the second,
    the planned flight's id) and `events\between\between-YYYY-MM-DD.jsonl` (UTC day). The old daily logs stay in
    `events\` and are never written again. A flight file is named for its marker, not its first line: a flight
    accepted at block out starts with older between-flights lines, and settling looks for a file started after the
    flight was planned.
  - **The routing lives in `EventLog`,** keyed on the line's type, so a held `flight_accepted` (D-049) switches files
    when it's finally written and no line can fall between two files. A failed write leaves the routing as it was.
  - **A flight file is open** while its last readable line isn't `flight_finished`; the log reopens the newest such
    file at startup (a restart between Start Recording and block out, or a crash mid-flight).
  - **Forgot Start Recording** (D-253's fallback): the new file first gets the between-flights lines logged after the
    newest flight file's last line. Between-flights files only exist from 0.19.0, so no special case for the split.
  - **`next_start`** is written by the log itself, into the old file, with the planned id from its name and the last
    `flight_id` written since it opened (`""` after a reopen).
  - **The split, by hand, once (Dave: no splitter code to write, test and strip out).** A file per old block_out:
    from 30 minutes before it (the window the stored checks were measured with) to the next block_out, the flight's
    own `flight_accepted` line after its end, or 2 hours after its block_in or interruption, whichever comes first, so
    its deboarding comes along. Windows may overlap; lines are copied. Each file ends with an added `flight_finished`
    of reason `split`. Fixtures and Dave's logs were split the same way (`docs/notes/event-log-layout.md`).
  - **Block out keeps D-250's rule (Dave):** the recorder writes the marker only when the planned flight wasn't
    accepted. No flight was planned at the upgrade, so none accepted on 0.18.x can reach block out on 0.19.0.
  - **Flights reads every flight file** (D-237 drops the 30-file limit), each on its own, keeping the first record of a
    `flight_id` (overlapping split windows can repeat a short interrupted attempt).
  - **Deboarding** is recorded from the newest 3 flight files; one finishing after `flight_finished` isn't (D-253).
  - **The ATC log fetch at block in needs no warning** (D-253 asked): it's one call at block in that returns in
    seconds, and the summary's buttons only appear after settling.
  - **D-236's two rules for marked flights are built here:** the replay starts 30 s before the first GSX request,
    beacon on or block out after the marker (doors don't count), and once a file has had a marker, another flight's
    end clears what came before (a retry starts after its attempt), in the debrief too. Files split from the old logs
    have no marker before their flight and keep D-177 and D-178.
- Why: one writer that decides by the line it writes can't lose a line between files; names that readers can match
  without opening files keep lookups cheap. The split is one-time work that's safer done and checked by hand than
  coded for every edge case.
- Alternatives considered: a splitter in the app run at first start (Dave: no); every block out opening a file when
  none is open (Dave: can't happen); naming a file for its first line; cutting split windows at the next flight's
  lead-in (would cut a quick turnaround's deboarding).

## D-260 — Closing BlockTime on the summary ends the flight's log file
- Date: 2026-11-28
- Status: Accepted
- Decided by: Dave (closing writes the end marker); Claude (no warning for unfinished deboarding, the reason name)
- Area: app, recorder
- Decision: When BlockTime closes while a flown flight's summary is showing (after block in, before Done for now or
  At Gate Turnaround), it writes `flight_finished` with reason `app_closed` before the recorder stops; the recorder
  writes the app's queued lines on its way out. Closing before block out leaves the flight's file open, so the flight
  carries on at the next start (D-237). A GSX deboarding still running isn't part of the flight, as after Done for
  now's second press, but closing doesn't warn first: holding the window open for it isn't worth it. Only a crash or
  power cut after block in now leaves a flown flight's file open; the next Start Recording ends it (D-253's
  `next_start`), and only if Start Recording is also forgotten does the next flight's pre-flight land in the old file.
- Why: Dave often closes BlockTime at the gate. Without this, the next day's lines went into the last flight's file
  and a forgotten Start Recording left the new flight without its pre-flight (milestone 16b's review, I1).
- Alternatives considered: copying the old file's lines after its block in into the next flight's file; closing a
  flown flight's file at the next startup (would also cut a deboarding still running across a restart); accepting it.


## D-261 — Milestones on the flight summary, now
- Date: 2026-11-28
- Status: Accepted
- Decided by: Dave (now, a small set computed from the database); Claude (the rules)
- Area: app, design
- Decision: The summary's "What this flight moved forward" card (D-235) lists up to three milestones, worked out from
  the database each time they're shown and never stored, in this order: the arrival count at the airport landed at
  ("First arrival at KSJC", then the 5th, 10th, 25th, 50th, 100th and every further 100th), "Smoothest landing in the
  BBJ2 so far" (the lowest sink of that aircraft type's measured landings, with at least one earlier), and "Best score
  so far" (above every earlier scored flight, with at least one earlier). "So far" means flights blocked in before
  this one, so an old flight on Flights shows what it achieved then.
- Why: the summary is the end of a level; small achievements make it one. Computing them keeps a changed rule (or a
  re-score, D-160) true for every flight.
- Alternatives considered: the card with only the hours bar and cash until rotations (Dave chose now); "first flight
  at FL400" (cruise levels are only in the plans, left out); storing milestones as they happen.

## D-262 — The touchdown on the runway, from the real threshold
- Date: 2026-11-28
- Status: Accepted. Amended by D-266: ENABLE reads 0 in MSFS 2020, so the length is used whenever it's above 0.
- Decided by: Dave (measure from the displaced threshold read from the sim; new flights only; the aim-point zone
  1,000–2,000 ft); Claude (a second facility request, the log fields, the storage)
- Area: recorder, data
- Decision: The recorder also reads each runway end's displaced threshold (the RUNWAY children `PRIMARY_THRESHOLD`
  and `SECONDARY_THRESHOLD`, PAVEMENT `LENGTH` and `ENABLE`) with a facility request of its own, logged as
  `airport_thresholds`, so a refused field can't lose the runways. At taxi in, `landing_runway` gains the touchdown's
  distance past the landing threshold (`touchdown_past_threshold_m`, negative when short) and its signed offset from
  the centreline (`touchdown_off_centreline_m`, right positive), when that end's threshold was read. Migration 14 stores
  them with the runway's name in `flight_landing`; older flights keep NULL (stored measurements aren't rewritten,
  D-160). Information only, never scored (D-122). The debrief draws an aim-point zone 1,000–2,000 ft past the threshold.
- Why: the sim's runway LENGTH includes displaced thresholds, so measuring from the pavement end is wrong by the
  displacement (about 1,800 ft at KSAN 27). The fields have never been read: the first flight on 0.20.0 checks them.
- Alternatives considered: from the runway's end, labelled so; leaving the distance out; backfilling old flights from
  their logs.

## D-263 — Milestone 17's plan: the calls
- Date: 2026-11-28
- Status: Accepted (Dave, 2026-11-28: "the other calls are approved"; OUT · IN in UTC superseded by D-264)
- Decided by: Claude
- Area: app, design
- Decision: (`docs/plans/2026-11-28-milestone-17-summary-and-debrief.md`, "Calls made in this plan")
  - The track's colours by share of the flight's highest altitude: below 10% red, below 40% yellow, below 80% green,
    else blue.
  - The settled workings are worked out again from the accepted breakdown with the stored block time and fuel
    (`settleAccepted`), not stored twice; a disagreement with the ledger shows the ledger's lines without workings or
    tags. Flights settled before dispatch say "Settled before the dispatch report: no working kept."
  - What moved: crew and maintenance by minutes against the plan's block time, fuel by pounds added against the plan's,
    the profit against the dispatch report's; a cost's tag is the change in what was paid.
  - Readouts: BLOCK against the plan's block time; FUEL USED against SimBrief's taxi + enroute burn; OUT · IN in UTC
    with the plan's cruise level and the flown distance; amber when over the plan.
  - Hours and cash on the progress card as of the flight (the flights blocked in up to it; the ledger up to its last
    line).
  - Touchdown words by the stars' sink bands: Smooth, Soft, Firm, Hard, Very hard; under 1 m off is "on the
    centreline".
  - The lamps' short names and rule texts (the plan's Task 5 table); the landing drawing shows the first 3,000 ft to
    scale, 45 m wide; a flight without a debrief shows "No debrief for this flight".
- Why: each has a plausible alternative a later session might otherwise change by accident.
- Alternatives considered: absolute altitude bands (a short hop would never show blue); storing the settled
  quantities; the cash today on every old flight.

## D-264 — Every time on screen in the PC's local time
- Date: 2026-11-28
- Status: Accepted
- Decided by: Dave (local time everywhere); Claude (the form, the debrief's input, what stays UTC)
- Area: app
- Decision: Every clock time and date BlockTime shows is in the PC's own time zone, in the dashboard's form
  ("10:23 AM", "25 Nov 2026"): the Flights list, the summary and debrief, the dispatch report's plan time, the stage
  lines and the dev panel, joining the dashboard, which already did. Storage and the event log stay UTC (D-081), and
  the airport-local rules (D-084) keep using the airport's zone. **Amended the same day, while building:** the
  debrief's input to Claude stays UTC too (the plan had it local): its ATIS and ATC texts already speak Zulu
  ("information Alpha 1853Z"), and Dave: "it should just be the display". Supersedes D-263's OUT · IN
  in UTC. Built in milestone 17 (its plan's Task 6).
- Why: Dave: "it would be a nice record of when I actually flew the flight in the sim." The flight's date is his day,
  not UTC's (a late evening flight was showing the next day).
- Alternatives considered: UTC with a Z, as aviation does (what Flights showed); the airports' local times.

## D-265 — Milestone 17's build: the calls
- Date: 2026-11-28
- Status: Accepted (Dave, 2026-11-29: "mark calls made as approved")
- Decided by: Claude, approved by Dave
- Area: app, recorder, data
- Decision: The calls made while building milestone 17 (its plan's ledger, the review's fix pass):
  - `RunwayName::matched` and `primaryEnd` carry the runway and end the roll matched (the plan's `runway` name was
    already the string field).
  - Without a sim-frame touchdown (the replay fixtures) the landing roll's first point stands in for it.
  - A touchdown off the matched runway (more than 75 m to the side, more than 1,000 m short, or past its far end) isn't
    measured, and `landingFacts` drops a distance outside `flight_landing`'s CHECK, so the debrief always stores.
  - The threshold request's fields carry their own exception labels ("thresholds: primary LENGTH").
  - The score breakdown counts in words up to "fourteen"; the next-star line names the G cap only when it cut the
    stars; one distance text ("1,180 ft past the threshold", "at the threshold") for the score card and the drawing.
  - One display zone (`displayZone()`, the PC's), pinned to UTC in both test programs.
  - The settled workings are rebuilt from the stored block time; a rare miss at a $5 boundary falls back to the
    ledger's lines without workings ("The working couldn't be rebuilt for this flight.").
  - A lone first track point starts the next altitude run.
  - A lamp's result reads "Passed", "Missed · −6" or "Not checked", with the measurement under it.
  - The summary's side column goes under the map below 1,100 px of summary width.
  - Flights measured before 0.20.0 get no touchdown dot; the caption gives the roll's average offset.
  - A lamp without a name is only its bezel; the old debrief panel and check list are removed.
- Why: each has a plausible alternative a later session might otherwise undo by accident.
- Alternatives considered: the plan's own versions (a greyed dot at the threshold, "Passed · 4 s", a 1,500 px
  threshold, digits after ten, the G cap always named).

## D-266 — Displaced thresholds from LENGTH alone
- Date: 2026-11-29
- Status: Accepted (Dave, 2026-11-29: "I'll take all of your recommendations")
- Decided by: Claude, accepted by Dave
- Area: recorder
- Decision: `displacedThresholdM` uses the PAVEMENT record's `LENGTH` whenever it's above 0, whatever `ENABLE` says.
  `enable` is still logged in `airport_thresholds`. Amends D-262. Built in milestone 17b.
- Why: every `airport_thresholds` line from 2026-11-29 (8 airports) has `"enable": 0`, including runway ends with a
  real displacement (KSAN 27 551 m, KSAN 9 311 m, KABQ 8 305 m), so every touchdown was measured from the runway's
  end. No stored landing was wrong: flights 10–12 landed where the lengths are 0.
- Alternatives considered: keep trusting ENABLE (always 0); a per-airport override list.

## D-267 — The sim's wind in the telemetry line
- Date: 2026-11-29
- Status: Accepted (Dave, 2026-11-29)
- Decided by: Claude, accepted by Dave
- Area: recorder
- Decision: the 1 Hz telemetry line gains `wind_dir_deg` and `wind_kt` (AMBIENT WIND DIRECTION, true, and AMBIENT
  WIND VELOCITY), whole numbers, epsilon 1. Old lines without them still read.
- Why: at MMUN the tower said "360 at 9" and the sim logged 0 kt at touchdown, and the log couldn't show the wind on
  the way down. Both SimVars are already read in the touchdown's definition, so this isn't a first read.
- Alternatives considered: a separate wind event on change; reading the wind only below 2,000 ft AGL.

## D-268 — The debrief praises autopilot approaches and autoland, and gets the wind on final
- Date: 2026-11-29
- Status: Accepted (Dave, 2026-11-29: his request, the wording Claude's)
- Decided by: Dave + Claude
- Area: app
- Decision: the prompt says Dave flies a two-crew airliner alone, so an approach on the autopilot and an autoland are
  the safest way to do it: named and praised, never "hand-fly" or "disconnect earlier". After an autoland it doesn't
  comment on the centreline offset (flight 12's steady 10–12 m left came from the scenery's localiser). ATC's spoken
  wind and the sim's may differ: never a fault or an "inconsistency". The facts gain an autoland line (engaged at
  touchdown, disconnected N s after) and the sim's wind at 1,000 ft, 500 ft and touchdown. It replaces the prompt's
  "No technique preferences beyond the checks (for example when to disconnect the autopilot)".
- Why: flight 12's review was neutral about a full autoland and called the wind difference "a SayIntentions
  inconsistency".
- Alternatives considered: scoring autoland; leaving the wind out of the facts.

## D-269 — The 777-300ER Standard has three classes: 12 first, 42 business, 316 economy
- Date: 2026-11-29
- Status: Accepted
- Decided by: Dave (the layout; the holds unchanged); Claude (the one-off SQL)
- Area: data
- Decision: `data/aircraft/pmdg-777-300er.yaml`'s Standard layout is `{ first: 12, business: 42, economy: 316 }`
  (370 seats, SimBrief's max passengers). N771CR's `airplane_cabin` rows are replaced by a one-off SQL Dave runs with
  a backup first, not a migration or a UI. Settled flights keep their own `flight_cabin`. The holds stay 82,020 lb
  split 10:8:2: PMDG loads it as 40,074 / 34,131 / 7,813 = 82,018, and Dave is happy as long as the totals match.
- Why: Dave's numbers replace the estimate. The schema and pricing already allow first class (5× the economy fare).
- Alternatives considered: migration 15 rewriting every Standard airplane's cabins and holds (a second tool's draft);
  an Aircraft-page editor for cabins when the seat total hasn't changed; PMDG's exact holds.

## D-270 — The runway sent to SimBrief: the spoken ATIS first, then the wind
- Date: 2026-11-29
- Status: Accepted
- Decided by: Dave (the rule); Claude (the details, D-278)
- Area: app
- Decision: the candidates are the runways the ATIS *text* names ("DPTG RWYS 36L, 36R, 27", "ARVG AND DPTG RWY 27";
  arriving for the destination, departing for the origin). Without any, SI's `active_runways_departing` /
  `_arriving` list, then `active_runway`. Of the candidates, the one with the most headwind from the METAR's wind wins.
  Calm, variable, a tie or no wind gives the first. Supersedes D-105's "the first of the list". The runway SI assigns
  in flight (D-141) is unchanged.
- Why: at KMEM SI's fields held information Charlie's runways while the spoken ATIS was still Bravo ("DPTG RWY 27"),
  and the first of the list (36L) went to SimBrief with the wind 250 at 16 gusting 31.
- Alternatives considered: SI's fields only (as before); the wind alone over every runway at the airport.

## D-271 — Flat steam gauges, and the plan's fuel as a solid green line
- Date: 2026-11-29
- Status: Accepted. Dave's pick (2026-11-29, `docs/mockups/m17b-gauges.html` version B): a 2 px ring (2.2 on the
  220 face) and the face enlarged into the old bezel (212 across); built in 0.21.0
- Decided by: Dave
- Area: design
- Decision: the steam gauges lose the glare and the metal bezel, for a thin light-grey ring (about `#9AA3AF`) and the
  hub as now. The fuel gauge's plan mark is a solid green line drawn like a major tick, not the amber chevron. The
  airspeed bug stays amber. Supersedes D-179's gauge bezel and glare.
- Why: Dave's request after the first flights on 0.20.0.
- Alternatives considered: keeping the glass look; a green chevron.

## D-272 — Indicator lamps as LED bars, on the panel and the debrief
- Date: 2026-11-29
- Status: Accepted. Dave's pick (2026-11-29, `docs/mockups/m17b-lamps.html` version A): a 34 × 7 bar, off in
  `#434C59`, the same bar on the debrief's check rows; built in 0.21.0
- Decided by: Dave
- Area: design
- Decision: a lamp is the light of a Boeing switch, not the switch: a short horizontal bar with rounded ends, in the
  lamp's colour with a soft glow when lit, a lighter grey than today when off. The placard stays under it, and the
  D-195 flash is unchanged. The debrief's check lamps get the same bar, sized to their rows. Supersedes D-179's lamp
  look (bezel, lens, dome).
- Why: Dave's request; he chose the bar for the debrief's lamps too.
- Alternatives considered: round lamps with a lighter off colour; a full Boeing push-button.

## D-273 — TOC, step climbs and TOD on the header's route line, moving to where they happened
- Date: 2026-11-29
- Status: Accepted (Dave's request; the rules in D-278 are Claude's)
- Decided by: Dave + Claude
- Area: app
- Decision: the route line gets the plan's TOC (navlog fix `TOC`) beside its TOD, and a step tick (shorter, with a
  small upward chevron) for each planned climb in `general.stepclimb_string` (`KTPA/0320/CIGAR/0340`: at fix CIGAR to
  FL340). When cruise begins, descent begins or a step is flown, the tick moves to that place on the route and turns
  green. The plan's place isn't kept. An unplanned step gets a green tick where it was flown. Replays show the same
  ticks.
- Why: Dave's requests after the first flights on 0.20.0. Flight 10's OFP showed the string's format.
- Alternatives considered: keep both the planned and the flown tick; steps only from the navlog's altitudes.

## D-274 — The dispatch board's short labels, and GRD CREW under CABIN CREW
- Date: 2026-11-29
- Status: Accepted (Dave)
- Decided by: Dave (the labels and the order); Claude (the crew family, D-278)
- Area: app
- Decision: on the board only: ECO FARES, BUS FARES, 1ST FARES, ATC FEES, MAINT FEES and GRD CREW (for `handling`),
  with GRD CREW right under CABIN CREW on the board and the ring. A test keeps every label plus its longest value
  inside the 20 tiles. Pricing, the ledger and the Money page keep their labels and order, so nothing stored changes.
- Why: "ECONOMY FARES" plus a five-figure value doesn't fit 20 tiles; ground crew belongs with the crew.
- Alternatives considered: renaming the ledger category; reordering pricing's lines.

## D-275 — The summary on Your Flight fills a tall window
- Date: 2026-11-29
- Status: Accepted (Dave's request; "scroll automatically" read as a scrollbar when needed, to confirm)
- Decided by: Dave + Claude
- Area: app
- Decision: while the summary shows, its Loader fills the page's height, with today's 520 px as the minimum. Its own
  ScrollView scrolls only when the window is shorter. At 1920×1080 it looks as before (D-248 holds).
- Why: on Dave's 4K screen the summary stopped at 520 px with blank space under it.
- Alternatives considered: a taller fixed height; scaling the summary up.

## D-276 — The autopilot panel in the log: `autopilot_panel`
- Date: 2026-11-29
- Status: Accepted (Dave's idea; Claude's design)
- Decided by: Dave + Claude
- Area: recorder
- Decision: from the PMDG SDK data BlockTime already receives, the MCP windows (IAS or mach, HDG, ALT, V/S, null while
  blank) and mode words from the switch lights (LNAV, HDG SEL, HDG HOLD, LOC, APP; VNAV, LVL CHG, FLCH, V/S, ALT HOLD;
  AP, A/T) are written as one `autopilot_panel` line after 3 s unchanged. A knob turned from 130 to 240 writes one
  line. They're not in the 1 Hz telemetry. Nothing scores them. The debrief's timeline shows the changes in the air,
  so Claude's ATC section can say whether a heading or altitude from ATC was set. The settle logic is in core with
  tests.
- Why: it answers "did HDG ever go to 130, or did LNAV stay on?", which the log can't today, and every flight
  without it has no history to look back on. A probe in D-174's sense, but on data already received, so Dave's next
  ordinary flight checks it.
- Alternatives considered: in every telemetry line (6,000 copies a flight); a 1.5 s debounce on the cockpit event.
  The MCP lights aren't the FMA (a lit LNAV can be armed), which is good enough to tell HDG SEL from LNAV, not to judge
  a mode reversion.

## D-277 — The seat-belt announcement through SayIntentions: probe first
- Date: 2026-11-29
- Status: Superseded by D-296 (built untried, with the probe in the build, at Dave's request)
- Decided by: Claude, from Dave's request
- Area: app
- Decision: when the PMDG seat-belt selector moves to ON or OFF (not AUTO) between liftoff and touchdown, BlockTime
  sets SI's `L:SIAI_SEATBELT_LIGHT` to 1 or 0 through SAPI `setVar`, one call per move, logged as `si_seatbelt_sent`.
  Nothing is built until Dave runs `tools/si-setvar.ps1` once in cruise and hears the announcement, and hears SI
  doesn't already make it on its own (it sometimes did on flights 10 and 12, so BlockTime could double it).
- Why: the docs' LVAR list (only partly readable) appears to include the variable, and `sayAs` has no voice or role, so
  it can't sound like the cabin crew. D-174: a field nobody has used gets a probe.
- Alternatives considered: `sayAs` on an intercom channel; an L:var write through SimConnect.

## D-278 — Milestone 17b's plan: the calls
- Date: 2026-11-29
- Status: Accepted (approved by Dave, 2026-11-30)
- Decided by: Claude
- Area: app, recorder
- Decision: (`docs/plans/2026-11-29-milestone-17b-fixes.md`, "Calls made in this plan")
  - GSX: a service `requested` then `completed` with no `performing` counts from the request (flight 10's catering was
    dropped). Only `completed` closes it.
  - ARR GATE shows SI's gate when it matches no sim stand ("Terminal 2 Gate 18" shows as "18"). The log's `gate` keeps
    its meaning.
  - The runway pick: a runway's heading is its number × 10, against the METAR's true wind. Gusts are ignored, ties go
    to the first, and there's no length filter.
  - The asides "SET AT FL195" (arrival) and "STD AT 18,000" (departure), from the plan.
  - `handling` joins the ring's crew family with a fourth purple shade.
  - Steps: planned climbs only (a planned step down makes no tick). A flown step is a climb of 1,000 ft or more from
    the cruise level, marked where it left the level. A planned step not flown by descent disappears. After a restart
    mid-flight the ticks start again at the plan's places.
  - MCP values settle after 3 s. On the 777 (no HDG SEL light) the lateral word is empty when no lateral light is lit.
  - Version 0.21.0 (a "b" milestone gets its own minor version, as 15b and 16b did).
  - This milestone ships only the R13 probe script, not the announcement.
- Why: each has a plausible alternative a later session might otherwise change by accident.
- Alternatives considered: the drafts' versions (a schema migration for the cabins, a 1.5 s debounce, the holds at
  PMDG's numbers, "no change" for the KMEM runway).

## D-279 — Every plan uses writing-plans' task format
- Date: 2026-11-29
- Status: Accepted
- Decided by: Dave
- Area: build
- Decision: every implementation plan in `docs/plans/` follows superpowers' writing-plans structure, whoever writes
  it: the header (Goal, Architecture, Tech Stack, Spec), Global Constraints, Review Focus, then tasks, each with
  Files, Interfaces and checkbox steps (the failing test, run it, implement, run it, commit). The project's plans are
  written with Claude Code (Dave, 2026-11-29: another tool's draft took about a third longer and more of his usage).
  Recorded in CLAUDE.md.
- Why: a draft written as a design review (findings and changes, no steps) leaves the builder to invent the steps and
  test names. The task format leaves it only the code.
- Alternatives considered: free-form plans with a build order.

## D-280 — A flight-audit skill, and thoroughness over speed in audits
- Date: 2026-11-29
- Status: Accepted (Dave's idea: "a skill that responds to 'review my most recent flight(s) in blocktime and audit
  them'"; the skill's steps are Claude's)
- Decided by: Dave + Claude
- Area: build
- Decision: the project skill `.claude/skills/flight-audit` (SKILL.md plus two read-only scripts: `log_inventory.py`
  for the event logs, `flight_rows.py` for the database rows) runs every post-flight audit. Dave's request list is
  set aside until the open audit is done. A coverage table gets one row per event type, database table, screen and
  progress-entry item, each with a result. A list of lenses applies to every row (log → stored, log → screen,
  constant where it should vary, the outside world, where a value belongs, plan against actual, out of step, errors,
  the debrief). Every finding is verified with evidence, its flight and airport, the cause and its effect on
  history before it's reported. The audit reports and changes nothing. `.gitignore` now ignores `/.claude/*` except
  `skills/`, so the skill is versioned with the code it reads; `settings.local.json` stays ignored. CLAUDE.md says
  audits and reviews favour thoroughness over speed. Its test case
  (`evals/audit-finds-known-bugs-2026-11-29`) holds only until milestone 17b fixes those bugs.
- Why: the 2026-11-29 audit followed the request list and judged events by the code's intent, so it missed three
  bugs another tool found (D-278's GSX and ARR GATE calls, the summary map). The other tool in turn misread which
  airport a landing value belonged to. A general "be thorough" gets diluted; a coverage table makes a skipped area
  visible.
- Alternatives considered: a CLAUDE.md paragraph only; a personal skill in `~/.claude/skills` (not versioned with the
  repo); a second independent agent on every audit (more usage; left to Dave per audit).

## D-281 — Milestone 17b's build: the calls
- Date: 2026-11-30
- Status: Accepted (approved by Dave, 2026-11-30)
- Decided by: Claude
- Area: app, recorder, data
- Decision: The calls made while building milestone 17b (its plan's ledger and the review's fix pass):
  - GSX: a pending request is also forgotten at an interruption and a sim stop, not only at bypassed, not available
    and block out.
  - The ATIS runway reader also takes "AND" between runways and drops repeats; `active_runway` is a one-runway list.
  - The working panel (the dispatch report's and the summary's) shows the ledger's line name ("Ground handling",
    "Maintenance", "Flight attendants"); only the board and the ring use the short labels. The delivery fee's board
    label is "Delivery". The label test covers the lines a flight can carry, not opening cash, lease or lease refund.
  - The board row's state property is `flipState` (`state` is QML's own).
  - The cruise level for step climbs is taken only once the airplane has settled (30 samples under 300 fpm), also
    after the cruise phase change: flight 12's cruise began about 1,000 ft short of FL320, which read as a step.
  - The header reads a phase change's `alt_ft` when the line has one, else the last sample's altitude (Dave's logs'
    `phase_changed` lines have none).
  - The wind on final takes the telemetry nearest 1,000 and 500 ft AGL within 300 ft of each; an autopilot still on
    at block in reads "still on at block in".
  - The 777's V/S window showing FPA logs `vs_fpm` null. The debrief's MCP line names speed as "SPD 250" or
    "SPD M.78" and adds AP and A/T on or off when they change.
  - The seat-belt probe masks both keys in whatever it prints. It wasn't run with the sim closed (the session's
    permission check refused the call), only parsed.
  - The lamp's glow is two flat translucent halos (no blur); the debrief legend says "grey not checked".
  - From the review: step climbs are read from the indicated altitude, not true altitude (which drifted 893 ft at
    FL330 on flight 11); without a route nothing is marked; a summary settled before the session shows every tick
    flown; a deboarding that skips "performing" is stored like any other; the telemetry wind's change thresholds are
    5° and 2 kt.
- Why: each has a plausible alternative a later session might otherwise undo by accident.
- Alternatives considered: the plan's own wording where it gave one (the request cleared only at bypassed, not
  available and block out; the level taken at the cruise phase change; a blur glow).

## D-282 — The handling line is "Ground crew" everywhere
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: app, data
- Decision: The `handling` cost line is labelled "Ground crew" on the Money page, the working panel and the New Flight
  preview, matching the board's GRD CREW (D-274). Migration 15 changes the `ledger_category` label; the code stays
  `handling`. This answers D-281's open question, which had kept "Ground handling" off the board.
- Why: one name for one line, wherever it's shown.
- Alternatives considered: keep "Ground handling" off the board (the 17b default).

## D-283 — Money targets: earned, never tight, never a windfall
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: The money is balanced to Dave's own flying. A 1:45 leg with a 737-800 at 95% nets about $10–17k, the
  777-300ER about 2× that and the BBJ2 a little above the 737-800. A year of 12 legs a month comes to about
  $1.5–2.5M with a 737-800 (the first million around mid-year) and $2.5–4M with a 777. Under about $500k a year
  ($3.5k a leg) would feel like a waste. D-216 holds: profit per hour of Dave's time is highest on short legs. These
  per-leg figures are balancing targets only; every flight runs the usual calculation from distance, weights and
  block time. Spec: `docs/money.md`.
- Why: BlockTime is a hobby, not a job. Each flight should visibly move the airline forward, and a year of flying
  shouldn't make it rich, so rotations later stay meaningful.
- Alternatives considered: D-217's target (20 flights a month ≈ 1.5× one airplane's lease), which assumed a monthly
  lease and a heavy schedule.

## D-284 — The lease is charged per block hour, as a line on each flight
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave (by use, no idle cost), Claude (the rates)
- Area: design, data
- Decision: Each type's lease is a rate per block hour: 737-600 $500, 737-800 BBJ2 $600, 737-800 $940, 737-800 BCF
  $340, 777-200ER $3,270, 777-300ER $4,000, 777F $5,195. That's the old monthly rate ÷ 250 block hours, with the
  777s raised. The rate is `lease_per_block_hour` in the aircraft files and is copied onto `airplane.hourly_lease_cents`
  at lease (D-082). It's charged as a "Lease" line ("1.9 h × $940") on every flight except deliveries, re-worked at
  settlement from the real block time with its rate locked at acceptance (D-222). Nothing is charged at lease and
  nothing is refunded on return. A lease is refused only while cash is below $0. The review's `lease` table (2.2)
  isn't needed: no monthly lease is left anywhere.
- Why: an airplane on the ground must cost nothing (Dave: "I don't want to be penalized" for two or three flights a
  week). Charging by use was already D-219's direction.
- Alternatives considered: a refundable deposit (Dave dropped it: a temporary money sponge that can quietly push an
  idle airplane back); a lease rebate as a floor (D-289); a `lease` table with monthly or hourly terms.
- Supersedes: D-096 and D-132, the monthly-charge parts of D-083, and D-245's refund on return.

## D-285 — Milestone 18's rates
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: In `rates.yaml`:
  - economy $90 + $0.10/nm (business 3×, first 5×);
  - widebody ground crew $7,500 a turn and maintenance $2,500 per block hour;
  - VIP $300 + $0.45/nm per seat sold; charter $12,500 per block hour, 2 h minimum;
  - belly cargo unchanged ($15 + $0.028/nm per 100 lb);
  - freighter cargo per family: narrowbody (737 BCF) $42 + $0.042/nm and widebody (777F) $29 + $0.029/nm per 100 lb.

  Every other rate is unchanged.
- Why: fares a step towards real ones (BTS's $307 is a whole itinerary; short legs were already close, long ones
  low). The 777 needs more ground crew (wing walkers, a larger tug, containers), costs more to maintain and earns
  about 2× a 737-800, not 3–4×. The BBJ2 sits just above the 737-800. Small freighters fly express at a premium; big
  ones carry bulk at less per pound, and neither loses at 50% loads.
- Alternatives considered: a single cargo rate (the 777F came out 4.5× a 737-800); raising only fares (the 777 at
  3–4×).

## D-286 — 777 airliners roll 60–90% at night
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: A widebody passenger flight departing at night (before 7 am or after 7 pm local) rolls loads of 60–90%,
  not 40–80%. Every other load rule is unchanged (design.md §9).
- Why: with the 777's higher costs, a 40% night load made a long night leg lose a lot. 60–90% earns noticeably less
  but rarely loses.
- Alternatives considered: lower 777 costs; a floor on a flight's result (D-289).

## D-287 — Delivery flights are free; flying one earns a $1,000 Self-Delivery Bonus
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: A flown delivery has no cost lines at all (no fuel, landing, ATC, crew, maintenance or lease). Its only
  line is the Self-Delivery Bonus, $1,000 whatever its distance or block time (`self_delivery_bonus` in
  `rates.yaml`). It still earns hours. Instant delivery is free too: the Delivery fee line and the aircraft files'
  `delivery_fee_per_nm` go, and the airplane still arrives with 0 lb and earns no hours.
- Why: flying the empty airplane out of KBFI is fun and earns hours; it shouldn't cost money, and a small bonus lets
  the flight earn a little.
- Alternatives considered: deliveries priced like other flights (today's), or free with no bonus.
- Supersedes: D-245's instant delivery price.

## D-288 — Dave's airline starts again from $0: a one-time rebuilt ledger
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: data
- Decision: Migration 16 empties the ledger: opening cash, lease months, refunds, delivery fees and flight lines.
  It then prices every settled flight again under the new rules, posted at block-in with its `flight_money_line`
  rows. The rates used are written into the migration itself, so it gives the same answer whenever it runs. Flights
  accepted on the dispatch report (9–12) also get their accepted breakdowns re-priced from their own plans, so the
  Flight Summary keeps rebuilding their workings. Flights 1–8 keep "no working kept". `starting_cash` leaves
  `airline.yaml`, and a new airline starts at $0. This is a one-time exception to "history is facts" (CLAUDE.md);
  nothing else rewrites a settled flight or a ledger line. On Dave's airline the balance comes to about $198,600
  (per flight in `docs/money.md`).
- Why: the Money page should read as if the new rules had always applied, without the old history and a reversal on
  top.
- Alternatives considered: correcting lines with reversing entries (keeps the rule, but a confusing Money page); a
  one-off tool run by hand (untested, repeatable by mistake); leaving accepted breakdowns at the old rates (their
  summaries would lose every working).

## D-289 — No floor on a flight's result: rare losses are allowed
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: A flight may lose a little, rarely: a low night load on a long leg, say. If one shows up in testing, the
  numbers are looked at again.
- Why: some variation keeps it interesting, and a floor would reward rotations of very short legs.
- Alternatives considered: a "lease rebate" up to $0 on a flight that would lose money.

## D-290 — Not a FlyHub clone: no reputation, no programs; the deposit dropped; the money sponge deferred
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: No reputation score that raises fares and no programs to buy. Hours flown stay the one thing that grows
  (slots now; the admin fees' ramp with rotations, D-292). The lease deposit idea is dropped. Something to spend
  money on (a money sponge) is deferred to the rotations and Journeys brainstorm.
- Why: Dave doesn't want BlockTime to copy FlyHub. Programs bought and then flown rarely punish a light schedule.
- Alternatives considered: FlyHub's reputation and programs; a refundable deposit returned after earning half of it
  in lease lines.

## D-291 — The flights-per-month setting is dropped
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: No difficulty setting. It may come back if the money feels wrong after flying on the new rates.
- Why: with the lease charged by use, the money no longer depends on how often Dave flies.
- Alternatives considered: D-220's setting (default 20).
- Supersedes: D-220.

## D-292 — Rotations' money rules (recorded now, built with rotations)
- Date: 2026-11-30
- Status: Accepted (the ramp to about 500 h confirmed by Dave with the plan, 2026-11-30); the per-leg nets govern, not the yearly ceiling (D-333)
- Decided by: Dave + Claude
- Area: design
- Decision:
  - Background flights run exactly the same calculation as Dave's flights, plus one cost line only they pay: ADMIN
    FEES, worked out from block hours and distance.
  - The fee shrinks as Dave's hours grow. An average background leg nets about $250–500 at first, rising to about
    $1,200.
  - A full rotation network adds about 2–3× what Dave's own flying earns, with a ceiling of about $10–15M a year for
    a 20-airplane fleet.
  - The ramp keeps going after slots fill, to about 500 h.
- Why: without it, rotations at the new rates would earn billions. Room for variation keeps a leaderboard
  interesting without a broken economy.
- Alternatives considered: a separate per-leg rate for background flights (Dave: "there is no 'per leg' earning").

## D-293 — Milestone 18b: the pilot logbook
- Date: 2026-11-30
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: A milestone after 18 adds a pilot logbook, computed from the flight table: Flights (not "cycles"),
  hours by family (737 and 777), and Avg Block Time (not "AFR"), on Fleet's character sheet. It starts with a brief
  brainstorm with mockups. Nothing is unlocked by it for now; slots by flights as well as hours is noted as an option.
- Why: real pilots track these. They make the record of flying visible without becoming a job.
- Alternatives considered: cycles and AFR as airline terms; unlocking things with them now.

## D-294 — Claude's calls in the milestone 18 plan
- Date: 2026-11-30
- Status: Accepted (confirmed by Dave with the plan, 2026-11-30)
- Decided by: Claude
- Area: app, data
- Decision:
  - The Lease line is the last cost. Its board label is "Lease" and its ring family is "crew", next to maintenance.
    It counts as a per-hour line, so the summary explains a change with "N minutes longer than planned".
  - The bonus's board label is "Bonus" and its working reads "$1,000 / delivery".
  - `settleAccepted` no longer adds a missing fuel line: since 0.18 every accepted breakdown has one, except a free
    delivery.
  - `rollLoads` takes the family.
  - The migration runner gets an optional C++ step, run inside the migration's transaction.
  - The categories `opening_cash`, `delivery_fee` and `lease_refund` are deleted with their tables.
  - A lease below $0 is refused with "Cash is below zero (−$X). Fly a leg to bring it back first."
  - Dave's airline is checked before the release with a disabled test pointed at a copy.
  - An old `starting_cash` left in `airline.yaml` is ignored.
- Why: each has a plausible alternative a later session might otherwise undo by accident.
- Alternatives considered: a new "airplane" ring family with its own colour; "Delivery bonus" on the board (likely
  too wide); keeping the fuel fallback with a delivery flag.

## D-295 — Claude's calls while building milestone 18
- Date: 2026-11-30
- Status: Accepted (confirmed by Dave, 2026-11-30)
- Decided by: Claude
- Area: app, data
- Decision:
  - Migration 16 also drops a planned flight's acceptance (its breakdown, lines, quantities and link), as
    `docs/money.md` says it "loses its acceptance"; left at the old rates it would settle without a Lease line. Dave's
    airline has no planned flight, so it changes nothing there.
  - Migration 16 runs with foreign keys off (a rebuild), so the reset deletes an accepted breakdown's quantities itself
    rather than relying on `ON DELETE CASCADE`; the foreign key check runs after the C++ step.
  - The self-delivery bonus's ledger category arrived with migration 16 one commit early (with the pricing), so every
    commit builds and passes; nothing ships in between.
  - `leaseAirplane` and `leaseRefusal` keep their `Rates` parameter, unused since instant delivery is free, like
    `settleAccepted`'s fuel price, so their callers don't change.
  - `founded_on` stays in `airline.yaml` although it now dates nothing (only `starting_cash` went, as planned).
- Why: each is a small call a later session could otherwise undo or wonder about.
- Alternatives considered: leaving a planned acceptance in place (it would settle without the lease); removing the
  unused parameters (touches every caller and test for no behaviour change).

## D-296 — The seat-belt announcement, built untried with its probe in the build
- Date: 2026-11-30
- Status: Accepted (Dave, 2026-11-30: tested in the sim, the cabin announcements worked)
- Decided by: Claude, from Dave's request to have it in 0.22.1 for his next test flight
- Area: app, recorder
- Decision: (supersedes D-277's "nothing is built until the probe")
  - BlockTime calls SAPI `setVar` with `var=SIAI_SEATBELT_LIGHT`, `value` 0 or 1, `category=L`, the developer key in
    its header, like the other SAPI calls.
  - **When:** once at block out with the sign as it is (OFF 0, AUTO or ON 1: AUTO shows the sign with the gear down),
    a prime, because the SAPI docs' LVAR list (read only as a summary) says SI takes the first value it sees as the
    starting state without an announcement. Then each move of the PMDG selector to ON or OFF between liftoff and
    touchdown (or a phase in the air: climb, cruise, descent, approach), once it has rested 3 s, so ON → OFF through
    AUTO is one call. AUTO sends nothing and forgets the last value; a move on the ground sends nothing; the same
    value twice in a row isn't sent.
  - **Why automate it:** SI doesn't announce the seat belts by itself; the announcements in Dave's logs were ones he
    triggered by hand in the SayIntentions app (Dave, 2026-11-30). BlockTime replaces that button.
  - **Logging:** every decision, request and answer is an `si_seatbelt` line with the trigger state (`docs/recorder.md`);
    the answer also shows on Live. The URL is logged with `api_key=<redacted>`; bodies and Qt's error text have both
    keys masked, raw and percent-encoded.
  - **Probe:** the recorder reads the sim's `L:SIAI_SEATBELT_LIGHT` once a second on change (`si_seatbelt_lvar`), to
    learn whether the variable lives in the sim and follows the switch, the call, or neither. A probe in D-174's sense:
    a variable nobody has read.
  - Version 0.22.1 (a patch, no schema change). No setting to turn it off: a rebuild is quicker than a setting nobody
    needs if it works.
- Why: Dave asked to test it on his next flight together with 0.22.0's money, rather than spend a flight on the
  probe script alone. The prime and the settle are the cheapest guards against the two likeliest failures (the first
  move swallowed, two calls per move).
- Alternatives considered: no prime (the first move might be swallowed); acting on every move including AUTO's
  pass-through (two calls per move); computing what AUTO shows (the 737's and 777's logic differ and aren't in the
  data); `sayAs` on INTERCOM (D-277: no cabin-crew voice); writing the L:var through SimConnect (unknown whether SI
  reads it from the sim; the probe will tell); a settings switch.

## D-297 — SimBrief's offloaded cargo becomes the flight's cargo
- Date: 2026-11-30
- Status: Accepted (Dave, 2026-11-30: "still refuse if passengers is different. build it.")
- Decided by: Dave + Claude
- Area: app
- Decision: (changes review 4.7's cargo check, D-251's tolerance kept)
  - When SimBrief's plan carries **less** freight than the flight, by more than the import check's tolerance
    (max(100 lb, 1%)), the import is accepted and the planned flight's cargo becomes SimBrief's freight, in the same
    transaction as the plan's store. The money preview prices what is carried (cargo revenue and handling drop), and
    the dispatch report says "SimBrief offloaded 3,200 lb of cargo for its weight limits; this flight now carries
    12,800 lb."
  - **More** freight than the flight, different passengers or a different flight number are still refused.
  - **After Accept** a cut is refused too: the money is locked (D-222) and paid for the accepted cargo. Cancel and plan
    again if it ever happens.
  - Version 0.22.2 (a patch, no schema change).
  - **Bags too (0.22.3, Dave, 2026-11-30: "yes, fix it"):** Dave's first MLW-limited flight (CCR212, 184 passengers)
    had SimBrief keep no freight and leave 1,701 of 10,120 lb of bags behind; 0.22.2 compared freight alone, saw 45 lb
    against 0 inside its tolerance, and changed nothing. The offload now compares SimBrief's `weights.cargo` (bags and
    freight) with BlockTime's bags plus cargo, tolerance max(100 lb, 1% of both). Freight goes first: the planned
    cargo becomes SimBrief's `freight_added`. Bags aren't stored (passengers × bag weight), so the Load line reads the
    bags on board from the stored plan: "8,419 lb bags (1,701 lb left behind)". Bags earn nothing, so a bags-only cut
    after Accept goes through; a freight cut after Accept is still refused.
- Why: Dispatch checks the load only against max payload (MZFW − empty weight); it can't know the fuel, so it can't
  see MTOW or MLW. SimBrief can, and offloads cargo to stay under them. The old refusal sent Dave back to SimBrief,
  which cut the cargo again every time: a dead end.
- Alternatives considered: checking MTOW and MLW at Dispatch (needs SimBrief's fuel); an "accept anyway" that keeps
  the rolled cargo (paid for freight not flown); taking fewer passengers the same way (Dave: still refuse; reversed
  by D-321, which takes them).

## D-298 — Journeys are loops built as you go, on their own screen
- Date: 2026-11-30
- Status: Superseded by D-307 (loops kept; legs planned up front, D-303)
- Decided by: Dave
- Area: design
- Decision: For milestone 19 (Journeys):
  - Journeys get their own sidebar screen (the list, starting one, each journey's page with its map). The Fleet
    card's Continue Journey flies the next leg.
  - A journey's legs aren't planned up front: Dave adds each leg as he goes.
  - A journey is a loop: it's complete when it returns to its first origin.
  - Anything extra in money (a bonus, a cost to start, D-290's money sponge) is decided in the brainstorm, not now.
  Supersedes D-144's planning form (Origin, Destination, Direct distance; five rows, "Add more legs...") and its
  "one-way sequence of legs ... with an end". D-144's pausing, resuming with any airplane, and the journey map stay
  until the brainstorm says otherwise.
- Why: Dave: "instead of planning out all the legs of a journey, you create as you go. it's complete when you return
  to the first origin airport. journeys have to be loops."
- Alternatives considered: D-144's planned sequence of legs on a form; journeys reached from inside Fleet.

## D-299 — The pilot logbook's contents and Claude's calls in milestone 18b's plan
- Date: 2026-11-30
- Status: Accepted (Dave approved the plan and Claude's calls, 2026-11-30)
- Decided by: Dave + Claude
- Area: app, design
- Decision: Adds to D-293.
  - Dave: the logbook shows Flights, Hours and Avg Block Time per family (737, 777) and in total, **plus the longest
    flight**.
  - Dave: it holds every flight he flew himself, flown deliveries included. Instant deliveries aren't flights and
    don't count; background flights (later) won't either.
  - Claude: the longest is by block time, shown with the airport it parked at (a diversion shows where it went); a
    tie goes to the earlier flight.
  - Claude: hours in tenths; average block and longest as h:mm, minutes rounded to the nearest; "—" for an average
    with no flights. Each row is formatted from its own seconds and the Total from the summed seconds, which equal
    the slot hours.
  - Claude: both family rows always show, 737 first, even at zero. The Total replaces Fleet's "Hours flown" line.
  - Claude: no per-airplane logbook (the aircraft screen already shows each plane's flights and hours).
  - Claude: the layout is Dave's pick from a mockup (`docs/mockups/m18b-logbook.html`: a table, family lines or stat
    tiles). Version 0.23.0. Plan: `docs/plans/2026-11-30-milestone-18b-logbook.md`.
  - Dave (2026-11-30, while building): **C, the stat tiles**: Flights, Hours and Avg block in total, a bar split by
    family hours with each family's hours under it, then the longest flight. The family averages aren't shown.
- Why: Dave: "The logbook should have every flight I've flown myself." The longest flight by block time is what a
  pilot's logbook would note; the Total from summed seconds keeps it equal to the hours that open slots.
- Alternatives considered: deliveries left out; night hours; airports visited; the longest by distance; the Total
  as the sum of the rounded rows.

## D-300 — Fix step 4 in full before Journeys: tracks in the database, thinned by shape
- Date: 2026-12-01
- Status: Accepted
- Decided by: Dave + Claude
- Area: data, app, recorder
- Decision: Fix step 4 is built in full before milestone 19 (Journeys): the tracks table with a backfill from the
  logs (review 2.3), the `LiveFlight` object (3.3) and the `Recorder::run` split with a re-record test (3.5).
  - Dave: the tracks table is built even though 16b's reading of every flight file took away the grey maps.
  - The track is thinned by shape (Douglas–Peucker) instead of keeping every Nth point: a point stays when dropping it
    would move the line more than a tolerance (about 10 m, settled in the plan), with 2,000 points kept only as a
    safety cap. The same thinning serves the Flights map and the stored rows.
  - The logs stay the full record (D-008, D-224). Settling, crash recovery, the debrief, Replay, audits and the
    backfill keep reading them; the Flights and Journeys maps read the table.
- Why: Dave: "I think its better to do it now while it's early still than have to cram it into the code later after
  more is built." Flights re-reads every log at each start (about 4.5 MB a flight), which grows with every flight.
  Every-Nth thinning spends points evenly, so a 10-hour flight would keep a taxi point only every ~150 m and cut the
  taxiway corners; shape-aware thinning keeps the turns and drops points on straight legs.
- Alternatives considered: dropping the tracks table (Claude's first recommendation); building it only when startup
  got slow; keeping every-Nth thinning; 2,000 points as the target rather than a cap (D-060 picked it as a round
  number, never measured).

## D-301 — Fix step 4's calls: the track tables, shape thinning, LiveFlight in the bridge, FlightSession
- Date: 2026-12-01
- Status: Accepted (Dave approved the plan, 2026-12-01, and the calls made while building, 2026-12-01)
- Decided by: Claude
- Area: data, app, recorder
- Decision: How D-300 is built.
  - Two tables: `flight_track` (one row per flight: `distance_m` summed over every sample before thinning,
    `max_alt_ft` from telemetry) and `flight_track_point` (`seq`, `lat`, `lon`, `alt_ft`). No row means no track
    (log not found): the map draws the two airports, as now.
  - Thinning: Douglas–Peucker at 10 m on lat/lon; the ends and both sides of every altitude-band change are always
    kept so the map's colours change where they did; over 2,000 points, the tolerance doubles until it fits. The
    25 m spacing filter goes.
  - The backfill runs at startup in `SettlementCoordinator::check` after `recordDeboardings`, one transaction per
    flight, idempotent; a flight whose log is missing is looked up again each start.
  - Flights reads tracks from the database; `loadFlightHistory`, its worker thread and `flight_history.*` go. This
    supersedes the "tracks come from the log" part of D-060 and D-111.
  - `LiveFlight` lives in `RecorderBridge`, fed first in every `apply*`; `FlightSource`'s base constructor connects
    its own `changed` to the bridge first; the summary-at-startup lookup moves to the bridge.
  - Out of scope: review 3.4, `FlightWatcher`'s and `FlightStages`/`StatusLines`' phase copies, and the recorder's
    known ordering and durability gaps (pinned by tests as they are, not fixed).
  - `RecorderObserver` and `ConnectionState` move to core (`recorder_observer.h`); `EventSink` and `FlightSession`
    are in `blocktime-core`. The `LiveFlight` Qt test fixture is renamed `YourFlightRig`. Version 0.24.0.
  - Claude, while building (Task 5): the backfill runs once at startup in `app_main.cpp`, just before Flights first
    reads its rows, not in `SettlementCoordinator::check`: the list reads each flight's distance with its row, so the
    tracks must be there first.
  - Claude, while building (Tasks 1-12), changing or adding to the calls above (approved by Dave, 2026-12-01):
    - **The highest point is also kept** when thinning: the map's bands are shares of the highest point, so dropping it
      would recolour the whole line. A track under two points is stored as no track (one point can't be drawn).
    - **The bridge follows one source** set with `RecorderBridge::setFlightSource`, which each Live model calls from its
      constructor (setting the same one again does nothing), instead of `FlightSource`'s base constructor connecting
      itself: in `--demo` the demo flight and the planned flight share one bridge, and both forwarding views would
      overwrite the demo flight. The models refresh on the bridge's `plannedFlightChanged`, sent after LiveFlight has
      the view.
    - **LiveFlight's predictions use its own phase** (from `phase_changed`) and fuel (from samples) rather than the
      bridge's `FlightStages` phase and fuel: `predict` only tests for cruise, and both are cleared at block out.
    - **The in-flight panel re-checks the predictions on its own 1 s timer** while a flight is open, in place of the
      header's tick it used to follow, and **keeps its own display key** (planning time and origin) for restarting its
      lamps, gauge face and ATC card, so a re-imported plan doesn't blank the lamps' cockpit state.
    - A track that can't be written while settling goes to errors.log, and the startup backfill tries it again.
- Why: the smallest designs that answer review 2.3, 3.3 and 3.5 without changing behaviour Dave sees, apart from
  the thinner tracks; a separate track row keeps "no track" distinct from "no points" without NULLs.
- Alternatives considered: points only, with distance computed from the thinned points; the backfill as a migration
  step (the runner has no log directory); a Qt `LiveFlightFeed` object beside the bridge (its signals would race the
  bridge's, the ordering problem 3.3 is about); fixing the recorder's ordering gaps in the same change.

## D-302 — The 737-800 Two-class is 12 first, 148 economy; its holds are 7,846 / 9,799 lb
- Date: 2026-12-01
- Status: Accepted
- Decided by: Dave (the seats and the hold split); Claude (first rather than business, the ratio kept, the fix for N800CR)
- Area: data
- Decision: `data/aircraft/pmdg-737-800.yaml`'s Two-class layout is `{ first: 12, economy: 148 }` (160 seats, as
  before) and its hold shares are `forward 7846`, `aft 9799`: Dave's 17,645 lb max cargo as PMDG splits it. "FC" is
  read as first class, so the front cabin sells at `first_times_economy` (5×) instead of business (3×). The loading
  ratio stays 4:5 (44.4% forward against 44.5%). The All-economy layout keeps its 7,500 / 9,500 estimate: Dave gave
  the split for the two-class airframe. N800CR, leased before, keeps its 16 business / 144 economy and 7,784 / 9,861 lb
  until a one-off SQL replaces them (backup first), as for N771CR in D-269; settled flights keep their `flight_cabin`.
- Alternatives considered: `business: 12` (the US domestic "first" product is closer to business); a migration or a
  UI to re-seat airplanes; the same hold split for All-economy.

## D-303 — Journeys are planned in full, then flown; the remaining legs can be edited
- Date: 2026-12-01
- Status: Accepted; completed by D-307 (milestone 19's brainstorm)
- Decided by: Dave
- Area: design
- Decision: A journey is planned in full before its first leg, then flown a leg at a time. Its remaining legs can be
  edited when a change is needed. Journeys are mainly a way to build a template for rotations, and to group a series of
  flights (around the world, say). Supersedes D-298's "legs added as he goes". Whether a journey must be a loop
  (D-298) is open for the brainstorm; D-298's own screen and Continue Journey stand.
- Why: Dave rethought it on 2026-12-01: a planned journey is what a rotation can be built from.
- Alternatives considered: D-298's legs added as you go.

## D-304 — Ships: one SimBrief profile and livery per layout; airplanes named "Ship N (layout)"
- Date: 2026-12-01
- Status: Accepted
- Decided by: Dave
- Area: design, data
- Decision: Milestone 18c (`docs/ships.md`), before Journeys. The registration belongs to the layout: one livery and
  one SimBrief profile per layout, the profile's registration being the livery's default. Each airplane is
  "Ship N (layout)", N its `airplane_id` (airline-wide, from 1, never reused, nothing stored). BlockTime neither shows
  nor stores registrations. Layouts renamed 737-800 Premium (Two-class) and 737-800 Economy (All-economy); the 737-600
  removed. Add Aircraft needs a screenshot only for a layout's first airplane; New screenshot updates the layout's
  profile. Existing airplanes become Ships 1–7 by their ids. The layout owns the seats per cabin, the holds and
  everything read from the SimBrief screenshot, so an aircraft file edit or a re-read changes every ship of the layout;
  a ship keeps only its own state (location, fuel, delivery, free flight number, dates) and its lease rate.
  Supersedes D-087's one SimBrief airframe per airplane, the registration parts of D-242, and D-082's copy at lease
  for everything but the lease rate.
- Why: Dave wants 3 liveries and 3 SimBrief profiles for 20 airplanes and never to use the sim's customize section. A
  plan registration that differs from the sim's makes SayIntentions rewrite the sim's registration, and PMDG's saved
  configuration is filed under the registration, so it would be lost.
- Alternatives considered: a registration per airplane sent with SimBrief's `reg=` (SayIntentions rewrites it); one
  livery per airplane (D-087's objection); cheaper per-airplane profiles; ship numbers per layout or a separate counter.

## D-305 — Claude's calls in the ships design (milestone 18c)
- Date: 2026-12-01
- Status: Accepted (approved by Dave on 2026-12-01)
- Decided by: Claude
- Area: data, app
- Decision: (`docs/ships.md`, "Claude's calls") A `layout` table written from the aircraft files with a SimBrief
  profile row per layout, replacing `airplane_cabin`, `airplane_hold`, `airplane_limits` and `airplane_simbrief`; the
  import check compares only the plan's Internal ID with the layout's profile; the app keys airplanes by `airplane_id`;
  `flight_accepted` writes `airplane_id` instead of `registration` (nothing reads the old field back); the tail number
  (Fin Number) dropped with the registration; a ship never changes layout (a screenshot whose seats don't match is
  refused); the migration seeds profiles only from leased ships and drops the returned ships' rows (kept in the
  backup); version 0.25.0.
- Why: a shared profile is one row with a foreign key, not copies to keep in step (D-078); the rest follows from
  D-304.
- Alternatives considered: per-ship copies rewritten on each re-read; keeping the Fin Number per ship, typed by hand;
  seeding the BBJ2's profile from returned Ship 5.

## D-306 — Building milestone 18c: the airplane row and the screens
- Date: 2026-12-01
- Status: Accepted (approved by Dave on 2026-12-01)
- Decided by: Claude
- Area: data, app
- Decision: The `airplane` table drops `aircraft_type_id`: a ship's type is its layout's, read through
  `layout.aircraft_type_id`, so the two can't disagree. The aircraft screen's New screenshot has no layout picker
  (the layout can't change, D-305); a ship whose layout has no profile shows "—" for its weights and can't be flown
  until New screenshot fills it. Add Aircraft's button reads "Lease a 737-800 Economy". `resetFlightMoney` stays on the
  schema-16 tables it was written for (it runs only inside migration 16). The feed's "STARTED RECORDING" line names
  the ship when the marker has `airplane_id`; older markers read as before, without their registration.
- Why: one place for a fact (D-078); the rest is what D-304 and D-305 leave for the screens.
- Alternatives considered: keeping `aircraft_type_id` on the airplane with a CHECK trigger matching it to the layout's;
  keeping the reread picker for layouts of the same seats.

## D-307 — Journeys are rotations in the making (milestone 19's design)
- Date: 2026-12-01
- Status: Accepted
- Decided by: Dave
- Area: design, data
- Decision: `docs/journeys.md`. A journey and a rotation are one object in two states. A journey is a loop in one
  **layout** (at least 4 legs and 2,000 nm, ending back at its start), planned in full, flown by Dave a leg at a time at
  **full load** so every measurement is worst case; when every leg is flown it's complete and later becomes assignable
  as a rotation. Measurements stay in the flights (approach A: no copied rows). A leg missing a GSX service still
  counts; the gap is filled from the journey's other legs (refuelling as a rate) or a per-type fallback, marked
  estimated. **Connecting legs** (fuel stops) keep the previous leg's load and only cater and refuel between them; their
  cargo limit for a rotation is the chain's lowest; the curfew applies only to a chain's first departure; they're priced
  like any flight. SimBrief's passenger and cargo cuts are accepted on journey legs. Rotation ground time: deboarding +
  the longer of catering and refuelling + boarding. Pausing and resuming with any ship of the layout; start at any
  non-connecting leg's origin; delete keeps the flights and leaves the ship parked. **Flight numbers** generated from a
  starting number (3–4 digits) and skipped last digits, odd for courses 000–179° and even for 180–359° (FAA 91.159),
  fixed, unique across the airline (free flights can't use them). A range per type for the form's warning (737-800 and
  BCF 2,900 nm, BBJ2 5,500, 777-200ER 7,000, 777-300ER 7,350, 777F 4,900). No extra money. Screens per mockup
  `docs/mockups/m19-journeys.html` (v4). Three milestones, one after another: 19a foundation, 19b the list and New
  Journey, 19c a journey's page.
- Why: Dave: a rotation built from a journey flown in full has real, worst-case times and fuel for its background
  legs; connecting legs let narrowbodies cross oceans; unique numbers so two flights never share a callsign in the air.
- Alternatives considered: journeys and rotations as separate things (D-075's per-leg unlock, D-144); a frozen
  measurement row per leg; separate journey and rotation tables; mixed-type journeys; re-flying a leg with a missing
  GSX service; through fares for connecting legs; journeys by type rather than layout; 19b and 19c in parallel
  worktrees.

## D-308 — Claude's calls in the Journeys design
- Date: 2026-12-01
- Status: Accepted (approved by Dave, 2026-12-01; the GSX fallback minutes after comparing his flights' times)
- Decided by: Claude
- Area: design, data
- Decision: A diverted leg isn't counted: the journey pauses at the leg's origin, the ship stays at the diversion
  airport. A connecting chain is entered at its first leg. No deleting a journey while a leg is planned. BBJ2 journey
  legs are VIP flights with every seat. Flight numbers use the leg's initial great-circle course, true. Free flights
  keep D-102's 1–4 digits. A service run twice on one leg counts its total time. List order: flying, paused,
  planned, complete; Journeys after Fleet in the sidebar. GSX fallback minutes (737: catering 5, refuelling 5,
  boarding 10, deboarding 8; 777: 5, 8, 20, 10), rounded up from Dave's flights to 2026-12-01.
- Why: the simplest rule that keeps measurements honest; diversions are rare, so pausing is reused instead of new rules.
- Alternatives considered: a recovery flight that counts; magnetic course; the first fallback minutes (15–40), which
  were far longer than Dave's GSX times.

## D-309 — Milestone 19a's plan: link tables, derived next leg, economy trimmed first
- Date: 2026-12-01
- Status: Accepted (approved by Dave, 2026-12-01)
- Decided by: Claude
- Area: data, app
- Decision: Plan `docs/plans/2026-12-01-milestone-19a-journeys-foundation.md`. Migration 19 adds tables and changes
  none: `journey`, `journey_skipped_digit` (a row per skipped digit rather than a list or a bit mask),
  `journey_leg` (flight numbers TEXT like every other flight number, `UNIQUE`), `journey_leg_flight` (the leg ↔
  flight link) and `planned_flight_journey_leg` (a planned flight's leg). A journey's state and next leg are derived:
  with nothing flown, the first non-connecting leg whose origin is the ship's location; after that, the first unflown
  leg after the most recently flown one, wrapping. When SimBrief cuts a journey leg's passengers, economy loses seats
  first, then business, then first. A ship on a journey can't be returned until the journey is paused. 19a ends with an
  empty Journeys page in the sidebar and a demo journey.
- Why: link tables keep `flight` and `planned_flight` as they are (no rebuild, no nullable columns on history); a
  derived next leg can't disagree with the flights; premium passengers pay most, so they're the last off.
- Alternatives considered: `flight.journey_leg_id` and `planned_flight.journey_leg_id` columns; a stored next-leg
  pointer; a 10-bit mask for skipped digits; trimming every cabin in proportion.


## D-310 — Claude's calls while building milestone 19a
- Date: 2026-12-02
- Status: Accepted (approved by Dave, 2026-12-02)
- Decided by: Claude
- Area: app, data
- Decision:
  - **A diversion on the journey's first flown leg** leaves nothing flown, so the journey is Planned again with no
    ship (it can start at any chain's start). The settle notice still says "Fly a <layout> to <leg origin> to resume".
  - **Refuelling gaps** are filled at the other legs' mean minutes per lb of fuel added, times this leg's fuel added
    (`docs/journeys.md` said "fuel added ÷ minutes … × fuel added", which has the wrong units). A missing refuelling on
    a leg that added no fuel is 0 and not estimated. Gaps are filled from the journey's flown legs only.
  - **Fuel added** on a leg is `fuel_out_lb − fuel_on_record_lb`, floored at 0 (what settling charges for).
  - **A journey leg's flight number is guarded in code** in leasing (a ship's free-flight number), planning and
    Change flight. The aircraft screen has no free-flight-number field to guard.
  - **"Cancel the planned flight XLY 1205 first."** needs the airline code from `airline.yaml`, so pause and delete
    take it as an optional parameter.
  - **The settle notice** for a journey leg goes in Live's notice line, where "interrupted and discarded" goes, until
    the next block out.
  - **Journeys is page 3** in the sidebar, after Fleet (D-308); Money moves to `--page 4`. Its glyph is Segoe Fluent's
    World (E909).
  - **`--demo` seeds two journeys** into its scratch copy, with two made-up settled flights (no money lines) for the
    flying one's flown legs, numbered from the first free hundred from 8000.
- Why: each is the smallest step that keeps to D-307–D-309; none changes stored history.
- Alternatives considered: a diversion on the first leg leaving the ship on the journey; refuelling as a fixed
  per-type time when some legs have it; a demo built from Dave's own flights.

## D-311 — Start, Resume, Pause, Delete and Edit legs' buttons wait for 19c
- Date: 2026-12-02
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: milestone 19b adds no buttons for a journey's actions to the Journeys list's cards; they come with a
  journey's page in 19c, as `docs/journeys.md` designs. 19b builds the list, New Journey, and Edit legs' core and
  form mode (opened by 19c's page). Until 19c a journey can be created but not started or flown.
- Why: Dave, asked while planning 19b: keep the design's screens rather than add stand-in buttons.
- Alternatives considered: a button row on each card by state in 19b, moved to the journey's page in 19c.

## D-312 — Milestone 19b's plan: one draft check, numbering in flying order when editing
- Date: 2026-12-02
- Status: Accepted (approved by Dave, 2026-12-02)
- Decided by: Claude
- Area: app, data
- Decision: Plan `docs/plans/2026-12-02-milestone-19b-journeys-list-and-new-journey.md`. One core check
  (`checkDraft`, `journey_draft.h`) behind the form's preview, `createJourney` and the new `updateJourney`.
  **Editing:** flown and planned legs are locked; the unlocked legs are renumbered in loop order from the leg after
  the locked run, wrapping past the last leg, each above the one before (so a journey started mid-loop rises in the
  order it's flown). With nothing locked everything can change but the ship; once a leg is locked only the name and
  the unlocked legs (layout, start, starting number and skipped digits fixed); with a ship on it and nothing flown,
  the ship's airport must still start a non-connecting leg. **Journey names** are unique ignoring case (a code check,
  no migration). **The card's mini map** draws the loop as lines with no map tiles, longitudes unwrapped leg by leg
  across the antimeridian. No migration in 19b; version 0.27.0. `--new-journey` opens the form at startup (filled
  with the mockup's draft under `--demo`) for checking it with `--grab`.
- Why: one check can't disagree with itself between preview and save; renumbering "from the last flown leg" only
  makes sense in flying order once a journey can start mid-loop.
- Alternatives considered: renumbering by leg order (could leave no room between locked numbers); a schema
  `COLLATE NOCASE` on `journey.name` (needs a table rebuild); tiles behind the mini maps (a tile fetch per card).

## D-313 — Claude's calls while building milestone 19b
- Date: 2026-12-02
- Status: Accepted (Dave confirmed 2026-12-02)
- Decided by: Claude, confirmed by Dave
- Area: app, data
- Decision:
  - **Order of a refused create:** an unknown airport first, then the rules (legs, loop, leg 1, distance), then the
    refusals (name, layout, numbers). One fault alone gives the same message as in 19a.
  - **Refusal texts the plan left open:** "Leg N was flown; it can't change.", "The flown legs can't be put in another
    order.", "The skipped digits can't change once a leg is flown." ("… once a leg is planned." when only a planned leg
    locks it), "The layout can't change while Ship N is on the journey.", "Leg 1 was flown from X, so the journey must
    start there." Two warnings on one leg are joined with "; ".
  - **The card:** the model's role is `journeyState` (a QML `state` would shadow `Item.state`); legs to fly are dark
    filled, as the mockup draws them, not outlined; a planned card has no coloured edge; a paused card shows "X of Y nm"
    like a flying one; `JourneyLegView` gains each airport's city (or name) for "At BIKF Keflavik".
  - **The form:** a code is applied on Enter or leaving the field, not per keystroke; the starting number offered is the
    hundred above every journey leg's number, from 1000; every refusal is a ✕ line in the checks (the `refusal`
    property is the first of them, not drawn twice); Close the loop shows only once there's a leg.
  - **The demo:** "Demo Rockies" paused after one leg and "Demo Pacific" complete, so every state can be looked at. The
    mockup's range warning on LFPG–OMDB doesn't show with real data (about 2,829 nm, under the 737-800's 2,900);
    tests cut the range to 2,500 nm.
  - **From the review:** locked legs must stay one run ("New legs can't go between flown legs: keep them one after
    another."), so legs can't be appended after a start that wrapped past leg 1; the legs still to fly are numbered
    above every locked number, not just the run's last (a wrapped run ends on leg 1's low number); after a code is
    applied the next row's field takes the keyboard.
- Why: small calls needed to build the plan; each is cheap to change.
- Alternatives considered: per-keystroke codes (a half-typed "K" would become a leg); a separate refusal line under the
  footer (the same text twice).

## D-314 — Milestone 19c's plan: a journey's page
- Date: 2026-12-02
- Status: Accepted (Dave, 2026-12-02, with two changes: gates at both ends; a journey line in Live's header); its in-place Delete question superseded by D-316
- Decided by: Claude, changed and approved by Dave
- Area: app
- Decision: Plan `docs/plans/2026-12-02-milestone-19c-journey-page.md`. A core read (`journey_page.h`) gathers a
  journey's flown legs' flights and measurements, each leg to fly's load and money preview at full load (the ship on
  it, else the layout at the type's lease rate), and the ships that could fly it; `JourneyPageModel` makes the texts
  and runs the store's actions. **Buttons by state:** planned Edit legs, Delete, Start; flying Edit legs, Pause,
  Delete, Continue Journey (Your flight, with Pause and Delete hidden, while its next leg is planned); paused Edit
  legs, Delete, Resume; complete Delete only (**Edit legs hidden on a complete journey**). Start and Resume pick the
  ship in a row on the page and only attach it; with none, the row says where each ship of the layout is or why it
  can't. Delete asks first in place. **The fold:** the run of all-flown leg groups (a chain counts as one) right
  before the next leg's folds all but its last 2 groups when it has more than 3; planned and complete journeys don't
  fold. The page opens on the next leg, or on Whole journey. A flown leg's line shows the gates at both ends (Dave;
  `origin_parking` and `arrival_parking`), and the cruise level only with a plan row. Money grouped as the mockup groups it. The demo's flown legs get
  phases, services and money lines in the scratch copy. `--journey <name>` and `--leg <n>` for checking with `--grab`.
  **Live's header** shows "Around the World · leg 14 of 32" under the cities for a journey leg, planned, flying or
  replayed (Dave). No migration; version 0.28.0.
- Why: the smallest page that does everything `docs/journeys.md` puts on it, with every text testable in C++.
- Alternatives considered: Start opening the dispatch form at once; Edit legs on a complete journey (appending legs);
  a modal dialog for Delete; folding by a fixed count from leg 1 (breaks for a journey started mid-loop).

## D-315 — Claude's calls while building milestone 19c
- Date: 2026-12-02
- Status: Accepted (Dave, 2026-12-02)
- Decided by: Claude
- Area: app, tests
- Decision:
  - **No new struct for Live's journey line:** `PlannedFlightView` already had `journeyName`, `legNumber` and
    `legCount` for a planned leg (19a); `flownFlightView` fills the same fields for a settled one.
  - **A connecting leg's preview** before the leg right before it is flown looks further back up its chain for the
    load as flown, then takes a full load (`journeyLegLoads(..., fullIfUnflown = true)`); Continue Journey still
    refuses until the previous leg is flown.
  - **`AirlineSession::journeyPage(id, rates)`** takes the rates from the app (the session doesn't hold them).
  - **The buttons** sit on a row under the tiles (the mockup has them beside), so the ship choice and the delete
    question fit in their place.
  - **Clicking the fold row unfolds;** a chain heading isn't selectable.
  - **A flown leg's date** is its block in, in local time (D-264).
  - **The page re-reads its journey** after a settle, after New Journey or Edit legs saves, and when Journeys is shown;
    not on every change of the planned flight, which fires often.
  - **`--demo` picks a ship whose layout has a SimBrief profile** first, so its legs have money.
  - **The journey page's model tests** are in `tests/journey_page_model_test.cpp`: `qt_models_test.cpp` reached MSVC's
    object-file section limit (C1128).
  - **Both test programs link `tests/no_crash_dialogs.cpp`** (Dave asked): a failed assert in a debug test prints to
    stderr and fails, instead of the debug runtime's Abort / Retry / Ignore dialog blocking ctest.
- Why: small calls needed to build the plan; each is cheap to change.

## D-316 — Milestone 19d: journey fixes and conveniences; free flights stay free, legs in order
- Date: 2026-12-02
- Status: Accepted
- Decided by: Dave (Claude's proposals approved in conversation)
- Area: design, app
- Decision: Milestone 19d (`docs/journeys.md`, "Milestone 19d"). **Free flights are never journey legs**, and **legs
  are flown in loop order** (D-307, D-309 stand; Dave asked for Claude's opinion and kept them). The changes:
  - Clicking **Journeys** in the sidebar always shows the list (closing a journey's page or the form; an unsaved form
    is dropped, as Cancel drops it).
  - **Clone This Journey** on each card opens New Journey with the journey's layout, start, legs, connecting legs and
    skipped digits; the name is blank and the starting number is the one New Journey offers (numbers are unique).
    The loop is already closed.
  - New Journey: a **Save Airport** button beside the next airport's field (Enter still works); once the loop is
    closed the add-a-leg row and Close the Loop are hidden, and they come back when the last leg no longer ends at
    the start; **Reverse Legs** (loop closed) flies the loop the other way from the same start, connecting chains kept
    (KBOS → CYYR → BIKF → EIDW becomes EIDW → BIKF → CYYR → KBOS).
  - A journey's page: the **whole journey's map on the dark tiles**; an **unflown leg shows a map** with a dotted gray
    great-circle line on the tiles; each unflown leg lists the **eligible ships** parked at its origin, in the list
    and in its panel, and a ship that can fly that leg now is clickable: it starts (or resumes, or continues) the
    journey and opens Your Flight's form for that leg.
  - **Cancel and Delete buttons are red** everywhere, Return airplane too; **Delete asks in a popup**. Supersedes
    D-314's in-place Delete question.
- Why: Dave, after using 19c: fewer steps from a journey to a flight, cloning a loop instead of retyping it, and
  destructive buttons that look it. Counting free flights would rarely work (free flights are rarely full and fly
  under the ship's own number) and out-of-order legs would undo the one-ship, next-leg model for little gain.
- Alternatives considered: free flights counted as legs ("Apply Free Flights to Journey"); legs flown in any order
  (a journey as a checklist, ships attached per leg); tiles behind the list cards' mini maps (D-312 stands).

## D-317 — Milestone 19d's plan: Claude's calls
- Date: 2026-12-02
- Status: Accepted (approved by Dave, 2026-12-02)
- Decided by: Claude
- Area: app, data
- Decision: Plan `docs/plans/2026-12-02-milestone-19d-journey-fixes.md`. No migration; version 0.29.0.
  - **Starting on a clicked leg:** with nothing flown, a planned leg is the journey's next leg; Continue Journey's
    plan (`nextLegPlan`) and planning (`createPlannedFlight`) accept a chosen leg that starts a chain at the ship's
    airport while nothing is flown or planned. So clicking a ship on leg 4 of KSAN–KSLC–KABQ–KSLC–KSAN starts at leg
    4, not leg 2. If the form is closed without dispatching, the ship stays on the journey and its next leg falls back
    to the first chain start at its airport (as Start does today).
  - **Which ships a leg lists:** ships of the layout in the fleet, delivered, parked at the leg's origin, either on no
    journey with no planned flight, or the journey's own ship; a connecting leg lists only the journey's own ship;
    flown legs list none. **Clickable:** planned journey, any leg that isn't connecting, idle ships; paused, the next
    leg, idle ships; flying, the next leg, its own ship, while the leg isn't planned. Others show dimmed.
  - **A click does it all:** start / resume / continue, then the dispatch form for that leg. The Start and Resume
    buttons keep attaching only (D-314).
  - **Maps:** `RouteMap` gains journey legs: flown legs a solid line in the journey colour (on the whole
    journey's map, superseded by D-327: their tracks in the altitude colours), unflown legs dots in gray, along great circles worked out in C++ (`greatCirclePoints`, `geo.h`). With no CARTO key the whole journey
    keeps the LoopMap and an unflown leg shows the no-key line. Card mini maps stay tile-less (D-312).
  - **Reverse Legs** is offered only when no leg is locked (nothing flown or planned). Reversed leg k (k ≥ 2) is
    connecting when old leg n − k + 2 was.
  - **Save Airport** sits on the add-a-leg row only (the other rows apply on leaving the field) and takes no focus, so
    a click can't apply the code twice.
  - **Red:** `SecondaryButton`'s `tone: Theme.bad` for every Cancel and Delete; a new `DangerButton` (filled
    `Theme.bad`) for the confirming button in a popup; one `ConfirmDialog.qml` for Delete and Cancel flight; the
    other popup button reads "Keep it" (not a red Cancel next to a red Delete). Return airplane keeps its in-place
    question (it's not a Delete), already red.
  - **The sidebar** emits `navClicked(index)` on every click, even on the page already shown.
- Why: each is the smallest change that does what D-316 asks without a migration.
- Alternatives considered: a stored start leg (a migration); a dashed `MapPolyline` (Qt Location has no dashes);
  projecting a `Shape` over the map (breaks at the antimeridian); Save Airport on every row.

## D-318 — Claude's calls while building milestone 19d
- Date: 2026-12-02
- Status: Accepted (approved by Dave, 2026-12-02)
- Decided by: Claude
- Area: app, tests
- Decision:
  - **A paused journey whose next leg is connecting** lists the idle ships parked there (clickable). The plan lists
    only the journey's own ship on a connecting leg, but a paused journey has none, and Resume accepts any idle ship
    at the next leg.
  - **A flying journey started on a clicked leg** keeps that ship clickable on any chain start at its airport while
    nothing is flown or planned (`canStartAtLeg`). Closing the form without dispatching and clicking again works.
    Found in review.
  - **A click refuses before it writes** while another flight is planned: "Flight XLY 77 KSAN–KBFI is already planned:
    cancel it before flying a leg." Without this, the journey started and the form silently didn't open. Found in
    review; the page's `Actions` gained `plannedFlight`.
  - **The panel's line and leg index come from C++:** a leg to fly's detail has `leg` and `shipsText` ("Parked at
    KBOI:", "" with no ships).
  - **The list's ship links** use a `MouseArea` so a click doesn't also select the row. A leg row that lists ships is
    taller (`journeyLegShipsRowHeight`, 70).
  - **`RouteMap` fits a journey with a `QGeoRectangle`** over longitudes unwrapped along the loop, not
    `QtPositioning.path`, so a loop across the antimeridian is framed across it.
  - **`ConfirmDialog`:** any close other than the red button (Keep it, Esc) is keeping it. Journey page opens and
    closes it from `confirmingDelete`.
  - **The release build's `tests/no_crash_dialogs.cpp`** warned (C4189: the CRT calls vanish in release); its loop
    variable is `[[maybe_unused]]`.
- Why: small calls needed to build the plan or to fix the review's findings; each is cheap to change.


## D-319 — A connecting tick names where its chain boarded
- Date: 2026-12-02
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: In New Journey and Edit legs, a ticked Connecting box shows "FROM <ICAO>" under it in small amber text
  (`Theme.journeyChain`): the origin of the chain's first leg, where its passengers boarded, the same airport the
  journey page's "Carried from" names. The tick keeps its meaning (D-307: the leg keeps the previous leg's load, so it
  goes on the leg after the fuel stop). The row model gives `connectingFrom` ("" when not ticked).
- Why: Dave ticked the legs into the fuel stops (KBOS→CYYR, CYYR→BIKF) meaning KBOS→EGCC, and the page showed the chain
  starting a leg early, at KPIT. Seeing "FROM KPIT" under the tick shows the mistake where it's made.
- Alternatives considered: changing the tick to mean "lands at a fuel stop" (a migration moving every stored tick);
  the previous leg's origin under each tick (Dave's first idea: leg 7 would say KBOS while its passengers boarded at
  KPIT); red text (red means danger in the app; chains are amber everywhere).

## D-320 — Hovering a leg lights it up on the whole journey's map
- Date: 2026-12-02
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: On a journey's page, with Whole journey selected, hovering a row in the leg list draws its legs on the map
  in `Theme.journeyHighlight` (white): flown legs as a thicker line (5 px), legs to fly as larger dots (6 px). A leg in
  a connecting chain, or the chain's heading, lights up the whole chain. Each row carries `group` (its 0-based legs)
  and each `routeLegs` entry its `leg`; the hover state stays in QML. A selected single leg's map shows only that leg,
  so nothing changes there; the no-key LoopMap isn't lit. `--leg 0` opens `--journey` on Whole journey, for `--grab`.
- Why: Dave asked, to see where a leg or chain is on a long loop.
- Alternatives considered: the accent blue (it already marks the selected row); lighting the LoopMap too (Dave has a
  map key).

## D-321 — Free flights take SimBrief's passenger cut too
- Date: 2026-12-02
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: Import from SimBrief accepts a plan with **fewer** passengers than the flight on every flight, not only on
  journey legs (D-307). The import takes SimBrief's count the way a journey leg does: economy loses them first (D-309),
  their bags go with them, the fares fall, and the report says "SimBrief offloaded N passengers…". More passengers
  than the flight are still refused, and so is a cut after Accept (the money is locked, D-222). `ExpectedLoad` loses
  its `journeyLeg` flag. Reverses D-297's "taking fewer passengers the same way (still refuse)".
- Why: Dave: some airports have a low maximum takeoff weight and SimBrief cuts passengers to stay under it; on a free
  flight the plan couldn't be imported, and regenerating cut them again every time (the same dead end D-297 fixed for
  cargo).
- Alternatives considered: keeping the refusal for free flights (D-297); an "accept anyway" that keeps the rolled
  passengers (paid for people not flown).

## D-322 — The dashboard redesign is a spike on its own branch
- Date: 2026-12-03
- Status: Accepted (the spike was dropped, and the branch kept, by D-325)
- Decided by: Dave
- Area: build
- Decision: Milestone 20, the dashboard redesign (`docs/dashboard-redesign.md`), is built as a spike on the branch
  `dashboard-redesign-v1`, cut from `main` after the design's commit. If Dave keeps it: a code review, then `main` is fast-forwarded
  to the branch (rebased onto `main` first if `main` moved) and pushed. If not: back to `main` and the branch is
  deleted. An exception to D-038's "no feature branches", like D-051's test builds. The design (its doc, these
  decisions and the mockups) is on `main`, so the next session finds it; the plan and the build go on the branch.
- Why: Dave wants to try the new look in real flights and be able to drop it without leaving any of its code on `main`.
- Alternatives considered: building on `main` (hard to undo); a second Live page behind a flag on `main` (both kept
  working side by side, and dead code if dropped).

## D-323 — The dashboard redesign changes only what Live shows
- Date: 2026-12-03
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: The redesign (D-322) removes things from the screen only: what BlockTime collects, logs, fetches and
  scores stays as it is. ATC and the ATIS are still fetched and logged, the debrief still scores every check
  (the altimeter checks 7 and 9 included, though the ALT STD lamp goes), and the predictions are still computed. Code
  that only fed something removed from the screen stays in the spike.
- Why: Dave: "this is a visual change to the UI only, not to anything that actually happens under the hood."
- Alternatives considered: trimming the fetches and readers that no longer show (left for later, if ever).

## D-325 — The dashboard redesign spike is dropped; its branch is kept
- Date: 2026-12-03
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Dave flew the milestone 20 spike (0.30.0 on `dashboard-redesign-v1`) in replays and doesn't want any of
  it. `main` stays on the dashboard as built (0.29.0); nothing from the branch is merged. Unlike D-322's plan, the
  branch is **not deleted**: it stays local and on `origin` as a record. Its own decision, D-324 (Claude's building
  calls), lives only on the branch, so the next new decision on `main` is D-326. `docs/dashboard-redesign.md` and
  the m20 mockups stay on `main` as the record of what was tried.
- Why: Dave saw it working and hated all of it; he wants to test the journey work (milestone 19) on `main` instead.
- Alternatives considered: keeping parts of it (Dave said no to all of it); deleting the branch, as D-322 planned
  (Dave asked to keep it).

## D-326 — CCR1308 KOAK–KPDX credited by hand after a PMDG cockpit freeze (a one-off exception to D-072)
- Date: 2026-12-03
- Status: Accepted
- Decided by: Dave
- Area: data
- Decision: On 2026-12-03 the PMDG 737's cockpit froze about 50 s after touchdown at KPDX: the cockpit ignored clicks,
  the displays stopped, and the flaps stopped at 77.8% while the airplane still taxied. Dave taxied to Gate D14 and the
  sim logged the parking brake set at 21:55:57Z, but he couldn't shut the engines down, so block in never fired and the
  main menu discarded the flight (D-072). Dave asked to credit it. Two lines were inserted into that flight's log
  after the 21:55:57.647Z telemetry sample: a `block_in` (brake set time and fuel from that sample, `shutdown_fuel_lb`
  = that fuel, parking "Gate D14", the SayIntentions gate) and `phase_changed` arrived, both with
  `"credited_by_hand": true` and a note. The `flight_interrupted` line stays: settling and the Flights screen stop at the
  block in. The untouched log is kept in `%LOCALAPPDATA%\BlockTime\originals\`, and the database as it was in
  `blocktime.before-credit-1308.db`. The app settles it the normal way at its next start.
- Why: The flying happened; only the shutdown was lost to a sim/aircraft fault. D-072 is about not crediting flying
  that didn't happen. Inserting the missing event reuses every normal path (money, the route, the debrief, the
  journey leg), which a hand-written settle wouldn't.
- Alternatives considered: refly the leg (Dave said no); a "credit an interrupted flight" feature in the app (not
  worth building for a rare fault; if it happens again, decide then); settling straight into the database (skips the
  debrief and the Flights screen's route, which read the log).

## D-327 — A journey's whole map draws flown legs as flown, in the altitude colours
- Date: 2026-12-03
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: Dave asked for it. On a journey's page, the whole-journey map draws each flown leg as its stored track
  (`flight_track`) split into altitude bands, the same colours as Flights' map (D-263), in place of D-317's solid line
  in the journey colour. Hovering a row still lights its legs in `Theme.journeyHighlight` (D-320), track and all. A flown
  leg with no stored track keeps the great-circle line, which also still frames the map. Claude's calls:
  `journeyPageFacts` reads each flown leg's track and thins it again to at most 400 points (Flights keeps up to 2,000,
  D-301), so a 30-leg loop draws about 12,000 points, not 60,000; `routeLegs` gains `runs: [{band, path}]` per leg.
  `qt_models_test.cpp` now builds with `/bigobj`: the extra include pushed it past MSVC's object-section limit.
- Why: The flown route is what happened; a straight line hides it, and the colours match the rest of the app.
- Alternatives considered: the full 2,000-point tracks (heavy on a long loop's map for no visible gain); keeping the
  altitude colours when a leg is lit, with a halo underneath (more map items; the plain highlight matches the dots).

## D-328 — Rotations and background flying: the design (milestones 21–25)
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave (Claude's calls in D-337)
- Area: design
- Decision: `docs/rotations.md`, with mockups `docs/mockups/m21-flight-board.html` (v4) and `m21-live-view.html` (v3). A
  complete journey with ships assigned is a rotation (at most legs − 1 ships). A dispatcher makes each ship's day once
  a day and freezes it; ships fly their day in the background with varied times, delays and rare events, settle with
  the usual money plus admin fees, and can be watched on the Flight Board (a map of every ship over Now, Later today
  and Earlier today) and in a live view (Your Flight's header, a map, the leg and money cards, the ship's day). Dave
  takes over legs as if he flew that leg of the rotation. Five milestones, numbered 21 to 25 (Dave): the engine, the
  Flight Board, the live view, delays and events, taking over. Not in it: something to spend money on (its own
  brainstorm later, D-290 still open), early and late penalties (parked until after rotations), one-off background
  flights (later), crew and maintenance tracking, editing a running rotation.
- Why: Dave wants the background airline to feel real and be worth watching, each ship a living thing, not just money
  arriving.
- Alternatives considered: see D-329 to D-336.

## D-329 — Daily schedules: a dispatcher makes each ship's day and freezes it
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Once a day (5:30 AM local where the ship spent the night, D-337) the dispatcher schedules each ship of each
  rotation: each leg's block time from Dave's journey flight, the measured ground time (deboarding + the longer of
  catering and refuelling + boarding; connecting stops only the longer of the two), 20 minutes of slack per leg, the
  curfew, and spacing: within a rotation no two ships on the ground at one airport within 30 minutes of each other (the
  later one held at its previous airport). Load sheets are rolled for every leg. Scheduled times never change on the
  day; estimates move, and a late inbound carries into the next legs until the slack absorbs it, as real airlines mark
  flights delayed. Dispatch re-plans the rest of a ship's day only when it can't fly its next leg as written (a
  cancellation, a diversion, the curfew dropping legs, a ship assigned or resumed mid-day), from where it is and when
  it's free, in loop order, the other ships untouched. Every leg has a fresh crew. At most legs − 1 ships per rotation.
  Supersedes D-011.
- Why: Dave: cascading delays, missed curfews and on-time measures only mean something against a schedule; a day made
  fresh each morning avoids D-011's drift, and dispatch amending a schedule only when it breaks is how a real airline
  works. Legs − 1 ships keeps schedules from overlapping.
- Alternatives considered: D-011's back-to-back loops with no timetable (Claude's option A: delays cost legs but nothing
  is ever early or late); re-planning after every flight (it moves the promise with the plane, so nothing looks late).

## D-330 — The background engine: one thread, one timer, ship objects; paused while Dave records
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave + Claude
- Area: app
- Decision: One worker thread with one timer moves every ship object to now once a minute; catch-up is the same call
  however long the gap, so live running and catch-up can't disagree. Each ship has a "complete the flight" mode. Rolls
  are seeded from the ship, the leg and its scheduled departure. Nothing moves from Start Recording until the flight
  ends (`flight_accepted` to `flight_finished`); catch-up runs after, each leg's money dated when it happened. The
  engine talks to the screens through queued calls, like the recorder.
- Why: Dave wanted each ship to be its own living thing, first as a thread per ship; Claude argued for one thread
  (one code path for catch-up and live, settlement by one hand, ordinary unit tests, one more thread not twenty beside
  the Qt rule), and Dave agreed: "either threaded with independent timers or 1 thread with 1 timer and a collection of
  ship objects it manages". Pausing while recording keeps the sim PC free when it matters.
- Alternatives considered: a thread per ship with its own timer (Dave's first idea); timers per ship on one worker
  thread (Dave: "sounds like chaos").

## D-331 — A background leg is a stored timeline replayed through Dave's recording (approach A)
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: design, data
- Decision: At departure a ship rolls the leg's whole timeline (phase start times, delays and events with their causes
  and the weather used, gates, load, fuel) and stores it once: that record is the leg's log, never deleted, so its
  money can be priced again later. Where the plane is comes from mapping the leg's clock onto Dave's recording of that
  leg phase by phase, through the replay code (`ReplayTimeline`, `offsetOf`, seek). Holding pauses before the descent;
  a diversion leaves the recording and flies a straight line.
- Why: a small, honest record that can be re-priced, and a live view that follows Dave's real flight.
- Alternatives considered: B, a full recorder-style log per background leg (about 4 MB each, around 500 MB a day at
  20 ships, kept forever, and logs would stop meaning "happened in the sim"); C, a simple great-circle model with a
  standard profile (the header would show numbers that never happened).

## D-332 — What's guarded is the event logs, not the money (revises D-174)
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: process
- Decision: Money gets the same easy-going treatment as any other bug: fix the rule, then price again from the logs (as
  migration 16 did). Careful tests stay for what can't be rebuilt: Dave's event logs (nothing lost, never deleted,
  D-008, D-224) and each background leg's stored rolls (D-331). Revises D-174's "except money and history": settling
  and the ledger no longer get extra care for their own sake; migrations keep theirs where they could lose a log's
  meaning. The database design rules (D-078, D-090) are unchanged. CLAUDE.md's working style changes with it.
- Why: Dave: "money is no longer the driving force of the app... the only thing that would really bother me is losing
  those logs because that was real time that I invested."
- Alternatives considered: keeping D-174's careful tests on settling and the ledger.

## D-333 — Background money: D-292's per-leg nets govern; growth gates keep it in check
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: The admin fees are pinned to D-292's per-leg nets (about $250–500 a leg at first, rising to about $1,200 by
  about 500 h), not to its yearly ceiling. With full days (about 7 legs a ship) a 20-ship network would earn more than
  the ceiling, but that's the worst case: 20 slots take 180 hours of Dave's flying, and every rotation is a journey he
  flew in full first.
- Why: Dave: "money's just a reward, something to make all the time you put in feel worth it but not too easy, not the
  ultimate goal of the game."
- Alternatives considered: the yearly ceiling governing (about $100–250 a leg; Claude's pick); fewer legs a day.

## D-334 — Delays and events, real weather, and a calibration target
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave + Claude
- Area: design
- Decision: Rolled at each departure from rates in a config file (starting values in `docs/rotations.md`): small
  variation on every leg, mostly late (taxi out near Dave's median at the airport with a long tail, taxi in and ground
  services within minutes, time in the air ± about 5%); ATC ground holds, technical delays (Dave), crew ill or timed
  out (Dave), holding at the destination; weather cancellations and diversions; the curfew dropping legs. Weather from
  NOAA's Aviation Weather Center API (free, no key): the destination's TAF and the origin's METAR while the app is open,
  past METARs during catch-up (at least 3 days back), base rates beyond. No money penalty for a delay; a cancelled leg
  earns and costs nothing; a diversion's leg on to the destination carries its passengers without fares. A test runs a
  simulated month: about 4 in 5 legs within 15 minutes of schedule, most lateness carried over from earlier legs.
- Why: Dave wanted variation, delays that cascade and rare events; real airlines see about 4 in 5 flights on time
  with late incoming aircraft the biggest cause, and taxi times that rarely run short. A target lets the rates be tuned
  without touching code.
- Alternatives considered: Claude's first, looser variation (taxi times × 0.8–1.5); mechanical problems left out
  (Dave added the technical delay).

## D-335 — Taking over a rotation leg (adjusts D-144)
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: design
- Decision: Fly this leg (parked), Claim (in the air: it lands, then waits at the gate) and Reset (in the air, more than
  40 nm out: undone, earns nothing, back at its origin for Dave) from the Flight Board, the live view or the Fleet card.
  Dave flies the leg's number with the load sheet the dispatcher rolled; it's his flight (hours, logbook, recording, no
  admin fees), compared on Your Flight with the leg's schedule, free of the curfew. At Gate Turnaround keeps the ship
  his with the rotation's next leg queued; Done for now hands it back where it's parked, and the next leg's estimate
  moves (a re-plan only if the curfew now drops legs). Parked elsewhere, he flies it to a rotation airport first.
- Why: Dave: "I want to feel like you literally flew that leg of the rotation instead of blocktime doing it." Handing
  back at block in would take the ship while he's still turning it around at the gate.
- Alternatives considered: re-planning at block in; removing the ship from the rest of its day (Claude's first
  proposal).

## D-336 — The Flight Board and a background flight's live view
- Date: 2026-12-04
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: The Flight Board comes with rotations (milestone 22), as a sidebar screen after Journeys: a full-width map of
  every ship (a solid plane along the great circle to its destination in the air, an outlined one at the gate pointing
  to its next destination), then three split-flap boards of one width with the same columns (SHIP, FLIGHT "CCR 1306",
  FROM, TO, GATE, DEP, ARR, a status and a time, the rotation): Now (one row per ship, Dave's journey legs first; at the
  gate DEBOARDING, AT GATE or BOARDING), Later today, and Earlier today folded; times in AM / PM. Clicking a ship opens
  its live view (milestone 23): Your Flight's header unchanged, the map with the track so far, the leg card, the money
  card under it, and under the map all of the ship's flights today in order, flown ones clickable to the same screen
  finished (whole track, no plane, the header at block in). Refines D-144's board.
- Why: Dave picked one row per ship ("easier to read and understand"), then asked for the rest of the day below it, the
  gate column, the at-gate statuses, the board as wide as the map and his own legs on top; for the live view, the
  header and a map rather than lamps and gauges replayed from his own cockpit.
- Alternatives considered: an airport-style departures and arrivals board for the whole airline (pages at 20 ships, a
  ship spread over rows); Later today beside the map; the whole Your Flight dashboard replayed (lamps would be Dave's
  switches and the fuel his).

## D-337 — Claude's calls in the rotations design
- Date: 2026-12-04
- Status: Accepted (approved by Dave with the design, 2026-12-04)
- Decided by: Claude
- Area: design, data
- Decision: A ship's day starts at 5:30 AM local where it spent the night, first departure no earlier; a freighter's
  day runs 24 hours from its dispatch; a ship flying or held by Dave at 5:30 gets its day when it blocks in or is handed
  back. Spacing is read strictly (one ship's whole time on the ground at an airport 30 minutes clear of another's) and
  applied only when a day is made or re-planned, so ships stay independent while they fly. Gates are those Dave parked
  at on his journey flight of the leg. Fuel is the journey flight's fuel used, varied with the time in the air, charged
  as fuel added. Loads never exceed what the journey flight carried, per cabin and in cargo. BBJ2 rotations fly VIP.
  Belly cargo is a rotation option, on by default. A journey can't be deleted while ships are assigned or once it has
  flown background legs. Handing a ship back after deboarding in the sim counts only catering or refuelling and
  boarding. On time means within 15 minutes of schedule. Money groups background legs as one line per rotation per day;
  background legs don't appear in Flights. A crew delay waits 2–3 h for a reserve crew. A diversion's leg on to the
  destination is a straight line.
- Why: the simplest rules that keep a rotation's day realistic and the record honest; most came from the builder check.
- Alternatives considered: one global dispatch moment (rotations cross time zones); spacing applied live (ties ships
  together during the day); charter BBJ2 rotations; deleting a rotation with its history, or copying its names onto it.

## D-338 — Claude's calls in milestone 21's plan (the rotation engine)
- Date: 2026-12-04
- Status: Accepted (approved by Dave with the plan, 2026-12-04)
- Decided by: Claude
- Area: app, data
- Decision: The plan `docs/plans/2026-12-04-milestone-21-rotation-engine.md` ("Findings and Claude's calls"):
  - Version 0.31.0, skipping the dropped spike's 0.30.0. Migration 20.
  - A new config file, `rotations.yaml`, copied by hand like `rates.yaml`. It holds the dispatcher's numbers, the
    variation and the admin fees (and milestone 24's delay rates). Without it the engine doesn't run.
  - The engine is stateless between ticks. It advances as one ordered stream of events (dispatch, depart, settle), the
    earliest first and ties to the lower ship number, each in its own transaction.
  - Rolls are splitmix64, seeded by an FNV-1a hash of the purpose, ship, leg and scheduled departure, with no `std::`
    distributions. Taxi medians are read as of the leg's scheduled departure, and Dave's hours as of its block in.
  - Schedules sit on a 5-minute grid.
  - Spacing leaves out overnights: a day's first departure counts as an instant, and a candidate departure moves later
    in 5-minute steps.
  - The curfew drops a departure (and the day's rest) when its actual block out falls in it.
  - Every dispatch writes a `ship_day` row, even an empty one.
  - The milestone 21 variation (taxi out −1/+3 min with a 1 in 10 tail of +10–20, airborne ±5%, taxi in −2/+3, ground
    services ±3 each). Phases are mapped segment by segment from the journey flight.
  - Fuel goes out at the journey flight's block-out fuel, and is used in proportion to the time in the air.
  - The admin fees are `(per block hour × h + per nm × nm) × a ramp to 500 h`, with rates by family, tuned until the
    reference legs net $250–500 at 0 h and $1,000–1,400 at 500 h.
  - Money groups background legs by Dave's local day.
  - The rotation's page is the complete journey's page with a Rotation section. A rotation ship's Fleet card is teal
    and has no fly button unless the ship is paused.
  - The worker pauses while the newest flight file is open (`recordingOpen`).
  - `blocktime-rotations` runs a scratch copy forward.
- Why: these are the simplest rules that make live running and catch-up write the same rows, and that keep Dave's own
  settling and config untouched.
- Alternatives considered: new keys in `rates.yaml` (Dave's copy would stop reading); ship state held in memory between
  ticks; `std::` distributions; spacing that counts overnights (two ships at one airport would never both fly);
  marking dropped legs instead of deleting them.

## D-339 — Claude's calls while building milestone 21
- Date: 2026-12-04
- Status: Accepted (Dave, 2026-12-05)
- Decided by: Claude, accepted by Dave
- Area: app, money
- Decision:
  - **Admin fees tuned at 85% loads,** not the plan's 95%: narrowbody 3435/h + 10.67/nm, share 0.9315 at 500 h;
    widebody 6856/h + 19.63/nm, share 0.9655. Rolled loads average about 85%, and at 95% Dave's West Coast Hops lost
    about $1,900 a leg; now about $440.
  - **Ledger dates are local** (the PC's zone) for every line, so a rotation's day row matches its "4 Dec" text (D-264).
  - **Money's group stays open** across the worker's minute refresh (kept by rotation and day).
  - **Fleet:** the ribbon reads ROTATION, the leg line "Flying <name>" or "Paused on <name>"; a flying ship's button is
    a disabled "On Rotation" until milestone 22's live view.
  - **The rotation section** shows the latest 14 days; a day's legs in the order flown; on-time (rotations.yaml's
    `on_time_min`) read at app start.
  - **Page actions write through the main connection** and ask the worker to run at once; the worker's problems show
    on the section.
  - **`--demo` leases a ship** of Demo Pacific's layout in the scratch copy when the demo journeys took the only one.
  - **`blocktime-rotations --lines`** prints money by category and average loads.
  - **The next morning** is the first 5:30 local at least 6 h after the latest day began (0 h after an empty day), and
    never before the ship's last block in.
  - **`share_at_ramp_end` per family** (narrowbody and widebody each have one), not one shared share.
  - **A paused ship still in the air can't be flown** until its leg parks ("Ship 3 is flying KSLC–KPHX: it parks at
    6:15 AM."); its Fleet card stays On Rotation till then (from the milestone review).
  - **Pause, Remove and belly cargo take effect when the engine next runs:** clicked during a recording, catch-up
    applies them from the recording's start, so legs that would have flown before the click are dropped. Known and
    accepted for now (the store could save the click time, as Resume does).
- Why: each makes the built screens agree with the spec and with each other at the least cost; the admin retune follows
  D-333 (the per-leg nets govern).
- Alternatives considered: keeping 95% loads (every leg loses money); UTC ledger dates (a group's date could disagree
  with its text); a Fleet ribbon with the rotation's name (longer than the card's corner).


## D-340 — Claude's calls in milestone 22's plan (the Flight Board)
- Date: 2026-12-05
- Status: Accepted (approved by Dave with the plan, 2026-12-05)
- Decided by: Claude
- Area: app
- Decision: The plan `docs/plans/2026-12-05-milestone-22-flight-board.md` ("Findings and Claude's calls"):
  - Rotation ships only. Journey ships ("YOUR LEG") wait for milestone 25. The sidebar entry is greyed until a
    rotation has a ship.
  - A row or plane click opens the rotation's page until milestone 23's live view.
  - On the board's map an airborne ship sits along the journey flight's stored track, at the share of its distance
    equal to the share of airborne time gone (a great circle when there's no track). The recording is 23's.
  - Ground statuses come from the next leg's measured services: DEBOARDING after block in, BOARDING before the
    estimated departure, AT GATE between, PUSHBACK until taxi out. Air statuses come from the stored phases, CLIMB and
    CRUISE with the journey flight's planned level.
  - Two extra statuses: PAUSED (a paused ship, parked) and NIGHT STOP (no legs left today).
  - Estimates: in the air, the stored block in. Each later leg departs at the later of its schedule and the previous
    estimated arrival plus the measured ground time. Late is more than 15 min.
  - "Today" is each ship's latest `ship_day`. Now is ordered by ship; Later and Earlier by scheduled departure.
  - GATE is the parking name's last word in 4 tiles. Rows are diffed by key: a changed row flips its changed cells,
    and added or removed rows rebuild the board without flips. No refresh while recording.
  - A 60 s refresh on the UI thread plus the engine's `advanced`. The map fits the rotation airports once and has a
    plain fallback without tiles. The tile plugin is shared as `DarkTiles.qml`.
  - "CCR 1306" from `airline.yaml`'s ICAO. Version 0.32.0; the Flight Board is `--page 4`, Money `--page 5`.
- Why: they fill what the design and mockup left to the builder at the least cost, using only what milestone 21
  stores; nothing is written.
- Alternatives considered: replaying the recording for board positions (23's job, heavier for many ships); a plain
  great circle always (doesn't fly Dave's route); full rebuilds every minute (nothing would flip); journey ships now
  (milestone 25's scope).

## D-341 — Claude's calls while building milestone 22 (the Flight Board)
- Date: 2026-12-05
- Status: Accepted (Dave, 2026-12-05)
- Decided by: Claude
- Area: app
- Decision:
  - The row type is `FlightBoardRow`: `dispatch_report.h` already has a `blocktime::BoardRow`, and the plan's name
    crashed the tests (an ODR clash, `docs/notes/cpp-gotchas.md`). The model's role is `rotationName`: `rotation`
    shadows `Item.rotation`.
  - A departed leg whose block in has passed counts as arrived (Earlier today, at the gate on Now), settled or not.
  - GATE at the gate is the arrival parking of the leg that brought the ship there, else the next leg's origin parking.
  - Tones: an on-time ARRIVED is dim (the mockup's), late ones amber; ON TIME remarks plain, DELAYED amber.
  - A plane is filled and labelled from block out to block in (taxiing included), outlined at the gate. A night-stopped
    or paused plane is labelled "Ship 3 · NIGHT STOP" and points along the leg that brought it.
  - Map segments cross the date line the short way, and the airports' box is unwrapped across it.
  - A level below FL180 reads in plain feet ("CRUISE 17000"), so it fits STATUS's 12 tiles (review).
  - The board's map is a plain `Map` you can drag but not zoom with the wheel, so the wheel scrolls the page (mockup
    v4; MapView's wheel zoom can't be turned off).
  - Below 1,564 px the page scrolls sideways (the default 1300 px window); it fits a maximized 1920×1080 window.
  - `lastLogLine` reads only the log's last 64 KB (the whole file when no whole line fits): the board's minute check
    cost about 143 ms of UI time on a 4.4 MB log; now about 2 ms (review).
  - The Flight Board's sidebar glyph is BulletedList (E8FD); a disabled entry is drawn at 40% opacity.
- Why: each fills a gap the plan or mockup left, or fixes what the review found, at the least cost.
- Alternatives considered: the recording for plane positions (23's); MapView with its wheel zoom (fights the page's
  scroll); RecorderBridge's `flightOpen` for the recording check (would differ from the worker's own check).

## D-342 — The gate check in the journey builder is milestone 26
- Date: 2026-12-05
- Status: Accepted
- Decided by: Dave
- Area: app
- Decision: New Journey and Edit legs warn about an airport where a 777 (777-300ER, 777-200ER, 777F) can't park,
  checked from the sim's parking data; Save stays allowed. A spot fits only when it is at least the wingspan across
  (heavy gates included); passenger 777s may use gates or large GA ramps, the 777F cargo ramps only; no check for the
  737s; unflown legs of a saved journey are checked, flown legs never. Dave asked for past lookups to be kept for
  when the sim isn't connected; Claude's proposal (stored spots per airport in the database) waits for the plan.
  The spike's Size Test screen stays as a permanent screen named Gate Check, listing the spots that fit by their sim
  names, so the same spot can be set in SayIntentions. Planned as milestone 26, after 25, starting from the
  Size Test spike on the branch `size-test` (`aea0ff1`), which stays unmerged. Details and the open questions are in
  `docs/roadmap.md` item 12.
- Why: the spike showed the sim answers facility requests at its main menu, so the check works while planning.
- Considered: building it now (Dave doesn't need it yet); merging the spike as it is (its slot and lack of a timeout
  are throwaway code).
