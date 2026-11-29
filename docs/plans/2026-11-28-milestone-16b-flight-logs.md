# Milestone 16b — One log file per flight (plus two dispatch report fixes) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans (CLAUDE.md skips subagent-driven
> development, D-033). Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** each flight's log lines live in a file of their own, from Start Recording to an explicit `flight_finished`,
every reader reads that one file, and the old daily logs are split once and kept; plus the dispatch report's ring
gets a way back to the summary and per-passenger fares round to $5.

**Architecture:** `EventLog` stays the only writer (D-008) and routes each line by its type: a `flight_accepted` opens
a new file under `events/flights/`, a `flight_finished` is written and closes it, and everything in between goes to
that file; lines outside a flight go to a daily file under `events/between/`. A new `flight_logs` module names, lists
and finds the flight files. Readers swap "scan the last N daily files" for "read this flight's file". The one-time
split of the old daily logs is not app code (Dave, 2026-11-28): Claude does it by hand during the build, with a
throwaway script kept in the scratchpad, never in the repo, checking each flight's file before writing Dave's.

**Tech Stack:** C++20, nlohmann/json, GoogleTest, Qt 6 / QML.

**Spec:** D-237 (one file per flight, the old logs split once and kept), D-250 (block out accepts), D-253 (Start Recording, the end
marker, the deboarding warning), `docs/recorder.md` (event log format), `docs/dispatch.md` (the report). Dave's two
additions (2026-11-28 conversation): clicking the ring's centre returns to the summary; a per-passenger fare is
rounded to $5 so the line needs no rounding.

## Global Constraints

- Nothing is lost (D-008): every line `EventLog::write` accepts lands in exactly one file, flushed before it returns.
- The old daily logs `events/events-YYYY-MM-DD.jsonl` are never written, moved or deleted again (D-224, D-237).
- No warnings at `/W4 /permissive- /utf-8`; `qmllint` reports only ReplayBar's old info line; every QML file keeps the
  GPL header and `import BlockTime`.
- No database migration in this milestone (schema stays 13).
- Version 0.19.0 (`project(blocktime VERSION 0.19.0 …)` in `CMakeLists.txt`).
- Debug and release (`x64-release`) both build and pass the tests before the milestone is called done.
- Money lines stay multiples of $5 (D-080); a fare line now gets there by its per-passenger rate.

## Calls made in this plan (log as D-259, Status: Proposed, for Dave)

- **Layout.** `events/flights/flight-YYYY-MM-DDTHHMMSSZ[-pN].jsonl` (start time of the file's first line, the planned
  flight id when known) and `events/between/between-YYYY-MM-DD.jsonl` (UTC day). The old daily logs stay in `events/`.
- **The routing lives in `EventLog`,** keyed on the line's type, so a held `flight_accepted` (D-049) switches files
  when it is finally written and no line can fall between two files.
- **Block out keeps D-250's rule** (the marker only when the planned flight wasn't accepted): Dave has no flight
  planned at the upgrade, so no flight accepted on 0.18.x can reach block out on 0.19.0.
- **A flight file is open** when its last parsable line isn't `flight_finished`; `EventLog` reopens the newest such
  file at startup, so a crash or restart between Start Recording and block out keeps writing to the same file.
- **The split, done once by hand** (Task 4 for the fixtures, Task 8 for Dave's logs). A file per old block_out: from
  30 min before it (`kFlightLeadIn`, the rule the stored checks were measured with) to the earliest of the next
  flight's lead-in, its `flight_accepted` line, or 2 h after the flight's block_in or interruption, so its deboarding
  comes along. Windows may overlap; lines are copied, so a line may sit in two files. Each file ends with an added
  `flight_finished` of reason `split` (its ts the last copied line's), so it counts as closed by the same rule. Only
  `events/flights/` is written; the daily logs are read, never changed.
- **Forgot Start Recording (D-253's fallback):** the marker at block out first copies the between-flights lines
  written after the newest flight file's last line. Between-flights files only exist from 0.19.0 on, so the first
  such flight after the upgrade simply gets what was logged since then; no special case for the split.
- **The ATC log fetch at block in needs no guard** (D-253 asked): it is one call made at block in that returns in
  seconds, and the summary's buttons only appear after settling; after block in nothing else polls for that flight.
- **`flight_finished` from next_start** (Start Recording with a flight still open) is written by `EventLog` itself
  into the old file, with `planned_flight_id` from that file's name and the last `flight_id` written since it was
  opened ("" after a reopen).
- **Flights screen** reads every flight file (D-237 drops the 30-file limit), per file, keeping the first record of
  each `flight_id` (overlapping split windows repeat a short interrupted attempt).

## Review Focus

1. Killed between Start Recording and block out, then restarted: lines continue in the same file. Test in Task 6
   (`ReopensUnfinishedFlightFile`).
2. A crash leaves a torn last line in a flight file: reopening starts a fresh line, `lastLogLine` skips the torn one,
   `findOpenFlight` still finds the open flight. Test in Task 6 (`ReopenAfterTornLine`) and Task 5 (`ReadsPastTornLine`).
3. Forgot Start Recording after a flight finished yesterday: the lead-in comes from two between-flights files, in
   order, and nothing from before the `flight_finished`. Test in Task 6 (`LeadInAcrossMidnight`).
4. Start Recording on a new flight when Dave never pressed Done for now on the last one: the old file gets its
   `next_start` end and the new lines don't land in it. Test in Task 6 (`AcceptWhileOpenFinishesTheOld`).
5. A pre-flight of hours (Start Recording long before pushback) instead of the 30 min lead-in: the debrief's checks
   don't change. Test in Task 4 (`LongPreFlightMeasuresTheSame`).

---

### Task 1: Per-passenger fares rounded to $5

**Files:**
- Modify: `src/pricing.cpp` (fares in `pricePreview`, ~lines 129-139)
- Test: `tests/pricing_test.cpp`; any other test whose money follows from fares
- Docs: `docs/decisions.md` (D-257; mark D-080 "partly superseded by D-257"), the fare rule in `docs/design.md` and
  `docs/dispatch.md` wherever they describe rounding

**Interfaces:** produces `double fareToFiveDollars(double dollars)` (file-local in `pricing.cpp`): nearest multiple of
$5, halves up, through `roundToFiveDollars(std::llround(dollars * 100))`.

- [ ] **Step 1: Update the tests to the new rule**

```cpp
// VipFlight: 180 + 0.48 × 900 = 612 → $610 a seat, × 46
EXPECT_EQ(lines(p.income), (Lines{"VIP fares 28060"}));
EXPECT_EQ(p.totalCents, 2'227'500);
// AirlinerWithBellyCargo: economy 90 + 0.075 × 900 = 157.50 → $160, × 140; business 3 × 157.50 = 472.50 → $475, × 15
EXPECT_EQ(lines(p.income), (Lines{"Economy fares 22400", "Business fares 7125", "Cargo 1205"}));
// its totalCents goes up by 38,500
```

Add `TEST(Pricing, FareWorkingShowsWholeFare)`: the airliner's economy line has `rateDollars == 160` and
`workingText(line) == "140 passengers × $160"`.

- [ ] **Step 2: Run, expect the new values to fail**

Run: `ctest --preset x64-debug -R Pricing` → FAIL on the four expectations above.

- [ ] **Step 3: Round each fare rate before it's used**

Business and first are worked from the unrounded economy fare (`3 × 157.50`, not `3 × 160`), then rounded. Cargo is
unchanged. `centsOf` stays as it is (its rounding is now a no-op for fares).

- [ ] **Step 4: Run the whole suite; update other fare-derived expectations**

Run: `ctest --preset x64-debug`. Change an expectation only where the difference is a fare line (or a total, profit
or ring sweep that contains one); anything else failing is a bug.

- [ ] **Step 5: Commit** — `Fares: round each passenger's fare to $5, not the line (D-257)`

### Task 2: Clicking the ring's centre goes back to the summary

**Files:**
- Modify: `qml/MoneyRing.qml` (the `MouseArea`), `qml/WorkingCard.qml` (a hint line in the selected card)
- Test: `tests/qt_models_test.cpp`
- Docs: D-258 in `docs/decisions.md`; the ring's paragraph in `docs/dispatch.md`

**Interfaces:** consumes `DispatchModel::select(const QString&)`; `select("")` already clears (`dispatch_model.cpp:488`).

- [ ] **Step 1: Pin the model side** — `TEST(DispatchModel, SelectEmptyReturnsToSummary)`: after `select("fuel")`,
  `select("")` gives `selectedId() == ""`, `centerLabel() == "Profit"` and `selection().isEmpty()`. Run it (it should
  already pass; it guards the QML relying on it).
- [ ] **Step 2: The centre is a target.** In `MoneyRing`, a click whose distance from the centre is less than
  `Theme.ringRadius - Theme.ringStroke / 2` calls `ring.picked("")` when `ring.selectedId !== ""`. The cursor is
  the pointing hand there while something is selected.
- [ ] **Step 3: Say so.** At the bottom of WorkingCard's selected card, muted small text: "Click the centre of the
  ring to see the whole flight again." Clicking the selected row or slice again still clears it too.
- [ ] **Step 4: Check it** with the debug build: `BlockTime.exe --demo --fly <a registration in the demo>`, import,
  pick a board row, click the centre: the hint card and the profit centre come back. `qmllint` clean.
- [ ] **Step 5: Commit** — `Dispatch report: the ring's centre returns to the summary (D-258)`

### Task 3: `flight_logs` — naming, listing and finding flight files

**Files:**
- Create: `src/flight_logs.h`, `src/flight_logs.cpp` (in `blocktime-core`; add to `CMakeLists.txt`)
- Test: `tests/flight_logs_test.cpp`

**Interfaces — produces:**

```cpp
using Time = std::chrono::system_clock::time_point;
struct FlightLogFile {
    std::filesystem::path path;
    Time started;                                // from the name
    std::optional<std::int64_t> plannedFlightId; // the -pN suffix
};
std::filesystem::path flightsDir(const std::filesystem::path& eventsDir);  // eventsDir / "flights"
std::filesystem::path betweenDir(const std::filesystem::path& eventsDir);  // eventsDir / "between"
std::string flightLogName(Time started, std::optional<std::int64_t> plannedFlightId);
std::string betweenLogName(std::string_view utcDate);                     // "between-2026-11-28.jsonl"
std::optional<FlightLogFile> parseFlightLogName(const std::filesystem::path& file);
std::vector<FlightLogFile> flightLogFiles(const std::filesystem::path& eventsDir);  // oldest first
std::vector<std::filesystem::path> betweenLogFiles(const std::filesystem::path& eventsDir);  // oldest first
// Newest file started at or before the id's time whose text has the block_out with this flight_id.
std::optional<FlightLogFile> flightLogFor(const std::filesystem::path& eventsDir, std::string_view logFlightId);
// Newest file with this planned flight id started at or after plannedAt (ids are reused after a delete).
std::optional<FlightLogFile> flightLogForPlanned(const std::filesystem::path& eventsDir, std::int64_t plannedFlightId,
                                                 std::string_view plannedAt);
std::optional<LogLine> lastLogLine(const std::filesystem::path& file);  // last line that parses; nullopt if none
```

`LogLine` moves from `flight_events.h` into a small `src/log_line.h` that both include.

- [ ] **Step 1: Failing tests** (temp folder per test):
  - `NameRoundTrips`: `flightLogName(parseUtc("2026-11-28T14:03:07.456Z"), 12) == "flight-2026-11-28T140307Z-p12.jsonl"`;
    without an id `"flight-2026-11-28T140307Z.jsonl"`; `parseFlightLogName` gives the second back and the id.
  - `ListsOldestFirstAndIgnoresOthers`: three flight files, an `events-2026-11-20.jsonl` and `notes.txt` in
    `flights/` → only the three, by time.
  - `FindsFlightById`: two files; the id's block_out is in the older one → the older one.
  - `SkipsOverlappingNewerFile`: the newer file started before the id but lacks its block_out → the older one.
  - `FindsPlannedButNotAReusedId`: `-p5` before plannedAt and `-p5` after → the later; none after → nullopt.
  - `LastLineSkipsTorn`: a file ending in `{"ts":"2026-11-28T14:0` → the line before.
- [ ] **Step 2:** run → FAIL (no such functions).
- [ ] **Step 3:** implement. Names are matched on wide strings like `isDailyLog` (`event_log.cpp`) does.
- [ ] **Step 4:** run → PASS.
- [ ] **Step 5: Commit** — `flight_logs: name, list and find per-flight log files (D-237, D-259)`

### Task 4: The one-file reader, and the fixtures split by hand

**Files:**
- Modify: `src/flight_events.h/.cpp` (the reader), `src/debrief_main.cpp`, and every caller of `loadFlightEvents`
  (`review_writer.cpp`, `flight_settlement.cpp`, `settlement_coordinator.cpp`)
- Fixtures: `tests/data/flight-kbfi-kpdx/`, `flight-klas-ksan/`, `flight-ksan-ksjc/` become events folders with a
  `flights/` subfolder (the daily file moves out; Dave's own logs keep the originals)
- Create: `tests/log_fixture.h` (`writeFlightFile(eventsDir, started, plannedId, lines)` for synthetic flight files)
- Test: `tests/flight_events_test.cpp`, the fixture-based tests listed under `tests/` that read `tests/data/flight-*`

**Interfaces — produces** (replacing both old overloads):

```cpp
std::vector<LogLine> loadFlightLines(const std::filesystem::path& flightFile, std::string_view logFlightId,
                                     bool startAfterOtherFlights = false, bool withBlockInInstant = false);
std::vector<LogLine> loadFlightEvents(const std::filesystem::path& eventsDir, std::string_view logFlightId,
                                      bool startAfterOtherFlights = false, bool withBlockInInstant = false);
```

`loadFlightLines` is the old algorithm on one file without the 30 min trim: every line from the file's start (another
flight's `flight_id` dropped; with `startAfterOtherFlights`, cleared at another flight's block_in or interruption) to
the flight's block_in (plus its instant with the flag); empty without a block_in. `loadFlightEvents` is `flightLogFor`
then `loadFlightLines`. A file split by the old window reads exactly as the old reader did.

- [ ] **Step 1: Baseline before anything changes.** With the 0.18.1 build, run `blocktime-debrief` on each fixture
  and save the output in the scratchpad. Run the fixture tests and note they pass.
- [ ] **Step 2: Split the three fixtures by hand** with the scratchpad script, using the window in "Calls made in this
  plan". Read each file's first and last few lines and its block_out/block_in pair before committing it.
- [ ] **Step 3: Failing tests**
  - `ReadsWholeFileBeforeBlockOut`: a flight file with 2 h of gate lines before block_out → all of them come back.
  - `DropsOtherFlightsLines`; `ClearsAtOtherBlockInForReplay` (`startAfterOtherFlights`); `BlockInInstant`;
    `EmptyWithoutBlockIn` — the existing `flight_events_test` cases, moved to flight files.
  - `LongPreFlightMeasuresTheSame` (Review Focus 5): the KBFI → KPDX lines with an hour of earlier gate lines
    prepended (its first 20 non-flight lines, ts shifted −1 h) measure to the same check results
    (`debrief_measure`) as the fixture's file.
- [ ] **Step 4:** run → FAIL.
- [ ] **Step 5:** implement. The third parameter changes from a file count to a bool, so a caller still passing
  `kFlightHistoryFiles` or `kAllFiles` would compile as `true`: remove the count from every caller in this task. Point
  the fixture-based tests at the new folders.
- [ ] **Step 6:** run → PASS. `blocktime-debrief` on each split fixture prints exactly the Step 1 baseline (diff it).
- [ ] **Step 7: Commit** — `Read a flight from its own file; fixtures split into flight files (D-237)`

### Task 5: Settlement, deboardings, Flights, the replay and the review read flight files

**Files:**
- Modify: `src/flight_settlement.h/.cpp` (`findFlownFlight`, `recordDeboardings`, `findCurrentFlown`),
  `src/flight_history.h/.cpp`, `src/flight_list_model.cpp`, `src/flight_replay.h/.cpp` (`replayLogFiles`,
  `replayLogAvailable`), `src/review_writer.cpp`, `src/open_flight.h/.cpp`, `src/settlement_coordinator.cpp`
- Test: `tests/flight_settlement_test.cpp`, `tests/flight_history_test.cpp`, `tests/flight_replay_test.cpp`,
  `tests/open_flight_test.cpp`, `tests/qt_models_test.cpp` (whatever writes daily logs today)

**Interfaces:** consumes Task 3 and Task 4. Produces (signature changes, `maxFiles` parameters removed):

```cpp
std::optional<FlownFlight> findFlownFlight(const std::filesystem::path& eventsDir, std::int64_t plannedFlightId,
                                           std::string_view plannedAt, const std::set<std::string>& alreadySettled);
int recordDeboardings(db::Database& db, const std::filesystem::path& eventsDir);  // the newest 3 flight files
std::vector<FlightRecord> loadFlightHistory(const std::filesystem::path& eventsDir, std::stop_token stop = {});
std::optional<std::filesystem::path> replayLogFile(const std::filesystem::path& eventsDir, std::string_view flightId);
std::optional<std::string> findOpenFlight(const std::filesystem::path& eventsDir);  // the newest flight file only
```

`kFlightHistoryFiles`, `kOpenFlightLookbackFiles`, `replayLogFiles`, `replayLogAvailable` and `dailyLogFiles` go.

- [ ] **Step 1: Failing tests** (synthetic flight files via Task 4's `writeFlightFile`):
  - Settlement: `FindsFlownInItsFile` (the planned flight's file), `RetryInSameFileSettlesTheRetry` (attempt A
    interrupted, retry B blocks in, one file → B), and the existing settlement cases, moved to flight files.
  - `RecordsDeboardingFromFlightFile`; `DeboardingAfterFinishedIsNotRecorded` (D-253: its lines are in a between file).
  - History: `ListsEveryFlightFile` (more than 30 files), `RepeatedAttemptListedOnce` (two files both holding A).
  - Replay: `ReplayFileForFlight`; `NoReplayWithoutFile`.
  - Open flight: `OpenWhenNewestFileHasBlockOutOnly`; `ClosedWhenBlockIn`; `ReadsPastTornLine`.
- [ ] **Step 2:** run → FAIL.
- [ ] **Step 3:** implement: each reader runs its existing per-line code over the one file (`findFlownFlight`,
  `findOpenFlight`), the newest 3 files with a fresh `GsxTimeline` each (`recordDeboardings`), or every file, one at a
  time, keeping the first record per `flight_id` (`loadFlightHistory`).
- [ ] **Step 4:** full suite → PASS; `blocktime-debrief` on each fixture still prints Task 4's baseline.
- [ ] **Step 5: Commit** — `Readers take the flight's own file: settling, deboarding, Flights, replay (D-237)`

### Task 6: `EventLog` routes lines to flight and between-flights files

**Files:**
- Modify: `src/event_log.h/.cpp`
- Test: `tests/event_log_test.cpp`

**Interfaces — produces:**

```cpp
class EventLog {
public:
    explicit EventLog(std::filesystem::path eventsDir);  // reopens the newest unfinished flight file
    bool write(std::string_view type, const nlohmann::json& data = nlohmann::json::object());
    bool inFlight() const;                                // a flight file is open
    const std::filesystem::path& currentPath() const;     // the file the last line went to (tests, messages)
    const std::filesystem::path& dir() const;
    static std::filesystem::path defaultDir();
};
// The between-flights lines a flight accepted at block out starts with (D-253): raw text, oldest first, every line of
// the between files written after the newest flight file's last line (all of them when there are no flight files).
std::vector<std::string> leadInLines(const std::filesystem::path& eventsDir);
```

`write` by type: `flight_accepted` — if a flight file is open, first write `flight_finished`
`{reason:"next_start", planned_flight_id, flight_id}` into it and close it; create
`flights/flightLogName(<first line's ts>, data.planned_flight_id)`; when `data.at_block_out` is true, write
`leadInLines` into it first (their own ts kept, so the name takes the first one's); then the line. `flight_finished`
— write it to the open file and close it (no file open: to the between file). Anything else goes to the open flight
file, or to `between/between-<UTC day>.jsonl`. A failed create or write returns false and leaves the routing as it was,
so a retry of the held line (D-049) does the switch.

- [ ] **Step 1: Failing tests**
  - `BetweenFlightsGoesToDailyBetweenFile`; `AcceptOpensFlightFile` (name with `-p7`, first line is the marker);
    `FinishedClosesFile` (the next line is in the between file); `AcceptWhileOpenFinishesTheOld` (old file ends in
    `next_start` with planned id 7 and the last flight_id written); `FlightFileDoesNotSplitAtMidnight`.
  - `ReopensUnfinishedFlightFile` (Review Focus 1): write the marker, destroy the log, construct a new one → `inFlight()`
    and the next line in the same file.
  - `ReopenAfterTornLine` (Review Focus 2): a flight file ending mid-line → reopened, the next line starts on its own
    line and parses.
  - `LeadInSinceLastFinished`; `LeadInAcrossMidnight` (Review Focus 3: between files of two days, only lines after the
    `flight_finished`'s ts, in order); `LeadInWithNoFlightFiles` (every between line); `AtBlockOutStartsWithLeadIn`
    (`flight_accepted` with `at_block_out: true` → the file's first lines are the lead-in, then the marker, and the
    name is the first lead-in line's time).
  - `FailedCreateKeepsRouting`: `flights/` made read-only (or a file named `flights`) → `write("flight_accepted")`
    returns false, `inFlight()` stays false.
- [ ] **Step 2:** run → FAIL.
- [ ] **Step 3:** implement; the torn-line guard (`ensureOpenFor`'s fresh-line check) applies to every file it opens.
- [ ] **Step 4:** run → PASS.
- [ ] **Step 5: Commit** — `EventLog: a file per flight from flight_accepted to flight_finished (D-237, D-253)`

### Task 7: Start Recording, the end marker and the deboarding warning

**Files:**
- Modify: `src/your_flight_model.h/.cpp`, `src/app_main.cpp` (pass the `AppEventQueue`), `src/feed_text.cpp`,
  `src/recorder.cpp` (~line 353: echo `flight_finished` to the feed like `flight_accepted`),
  `src/dispatch_model.cpp` (`hint`), `qml/WorkingCard.qml`, `qml/FlightSummary.qml`, `qml/YourFlightPage.qml`
- Test: `tests/qt_models_test.cpp`, `tests/feed_text_test.cpp`

**Interfaces — produces on `YourFlightModel`:**

```cpp
YourFlightModel(db::Database&, RecorderBridge&, FlightTargetSlot&, AppEventQueue& appEvents,
                std::filesystem::path logDir, std::filesystem::path ratesFile, QObject* parent = nullptr);
Q_PROPERTY(QString endWarning READ endWarning NOTIFY changed)  // "" unless the first press was held back
```

`flight_finished` data: `{planned_flight_id, flight_id, reason}`; `reason` is `done_for_now`, `turnaround` or
`cancelled` (`next_start` is `EventLog`'s). The planned flight id of the summary is kept at settle
(`summaryPlannedFlightId_`), since the planned flight is deleted then. Deboarding is unfinished from a `gsx_service`
deboarding `requested` or `performing` until `completed`, `available`, `not_available` or `bypassed`, reset at block out.

- [ ] **Step 1: Failing tests**
  - `DoneForNowWritesFinished` (`reason "done_for_now"`, the summary's ids); `TurnaroundWritesFinished`.
  - `DeboardingWarnsFirst`: deboarding `performing`, `doneForNow()` → no marker, `endWarning` ==
    "This stops recording. GSX deboarding hasn't finished, so it won't be part of this flight. Press again to go
    ahead."; `doneForNow()` again → the marker, warning cleared, summary cleared.
  - `WarningIsPerButton`: warned by Done for now, then At Gate Turnaround → warns again (D-253: "the same button").
  - `NoWarningWhenDeboardingDone`: `completed` → one press.
  - `CancelAcceptedWritesFinished` (`reason "cancelled"`, `flight_id ""`); `CancelUnacceptedWritesNothing`.
  - feed text: `flight_accepted` → "Started recording …" (keep the rest of today's text); `flight_finished` →
    "Stopped recording".
- [ ] **Step 2:** run → FAIL. **Step 3:** implement. WorkingCard's "Accept flight" becomes "Start Recording"; the hint
  says "… Start Recording unlocks then."; FlightSummary shows `endWarning` in `Theme.warn` under its buttons.
- [ ] **Step 4:** run → PASS; `qmllint` clean.
- [ ] **Step 5:** check with `--demo` (debug build): Start Recording on the report; the feed line; a `--grab` of the
  summary with the warning showing.
- [ ] **Step 6: Commit** — `Start Recording, and Done for now / turnaround / cancel end the flight's file (D-253)`

### Task 8: Docs, version, the split of Dave's logs, review

**Files:** `docs/recorder.md` (event log format: the layout, routing, `flight_finished`, how the old logs were split;
drop "Readers ignore it until milestone 16b"), `docs/dispatch.md` (Start Recording), `docs/design.md` where it names
Accept, `docs/roadmap.md` (16b built), `docs/decisions.md` (D-259; D-237's and D-253's status "Built"), `README.md`
if it mentions the log folder, `docs/notes/` (a note on the log layout and the hand split: when, the window, where
the originals are), `docs/progress.md`, `CMakeLists.txt` (0.19.0).

- [ ] **Step 1:** docs and version as listed.
- [ ] **Step 2:** debug and `x64-release` build with no warnings; `ctest` passes in both; `qmllint` clean.
- [ ] **Step 3: Baseline Dave's airline** (read-only): the Flights list from 0.18.1 (count, ids, interrupted ones),
  each settled flight's stored score from the database, file sizes and hashes of every `events-*.jsonl`. Confirm
  Your Flight is empty (no planned flight) and the app isn't running.
- [ ] **Step 4: Split a scratch copy first** (D-226): the scratchpad script into the copy's `events/flights/`.
  Review each flight's window by hand (first and last lines, block_out/block_in, deboarding included, nothing from
  the next flight). With the release build on the copy: Flights lists the same flights; `blocktime-debrief` on each
  settled flight gives its stored score; flight 9's replay opens.
- [ ] **Step 5: Split Dave's real logs** the same way: it writes only `%LOCALAPPDATA%\BlockTime\events\flights\`.
  Check the daily logs' hashes are unchanged and the file count matches the copy. Do the debug build's `BlockTime-dev`
  folder too, if it has daily logs.
- [ ] **Step 6:** `superpowers:requesting-code-review` (one fresh reviewer on the milestone's diff), then
  `superpowers:receiving-code-review` and one fix pass.
- [ ] **Step 7:** progress entry with what Dave sees on his next flight (Start Recording; the file closing at Done for
  now; the warning with deboarding running), and that 0.18.1 must not be run again (its lines would go to the daily
  logs); commit, push `main` (D-121).
