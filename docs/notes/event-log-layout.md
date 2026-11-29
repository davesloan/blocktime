# The event log's folders, and the hand split of the old daily logs (milestone 16b)

## The layout from 0.19.0 (D-237, D-253, D-259)

In `%LOCALAPPDATA%\BlockTime\events\` (`BlockTime-dev` for the debug build, D-226):

| Path | What |
|---|---|
| `flights\flight-YYYY-MM-DDTHHMMSSZ-pN.jsonl` | One flight, from its `flight_accepted` line to its `flight_finished`. Named for the marker's time (UTC, to the second) and the planned flight's id. Files from the split are named for their first line, and the ones from before planned flights existed (22–23 Nov) have no `-pN` |
| `between\between-YYYY-MM-DD.jsonl` | Every line outside a flight, one file per UTC day |
| `events-YYYY-MM-DD.jsonl` | The daily logs from before 0.19.0: kept as they were, never written again (D-224) |

- **Who decides the file:** only `EventLog::write`, by the line's type (`src/event_log.cpp`). A `flight_accepted` opens
  a new flight file (ending an open one with `flight_finished` `next_start` first); a `flight_finished` closes it.
  Everything else goes to the open flight's file, or to today's between file.
- **A flight file is open** while its last readable line isn't `flight_finished`. The log reopens it at startup, so a
  restart after Start Recording keeps writing to it. Closing BlockTime on the summary ends the file (`app_closed`,
  D-260), so only a crash after block in leaves a flown flight's file open; the next Start Recording ends it.
- **Readers** find a flight's file by name: `flightLogFor` (the newest file started no later than an hour after the
  flight id, the brake release, whose text has that `block_out`: a flight accepted at block out gets its marker once
  the release is confirmed, after the id) and `flightLogForPlanned` (the newest `-pN` file started at or after the plan).
  `src/flight_logs.h` has both.

## The hand split (done 2026-11-28, Dave's choice: no splitter code in the app)

A throwaway script (not in the repo) read the daily logs and wrote `events\flights\` only. For each old `block_out`
(the first copy, if a held write was retried), one file:

- **Start:** the `block_out` line's ts minus 30 minutes: the window the stored debrief checks were measured with
  (D-162, D-177), so re-running a debrief on a split file gives the same result.
- **End:** the first of: the next flight's `block_out` line (not included), a `flight_accepted` line after the
  flight's `block_in` / `flight_interrupted` (not included), or 2 hours after that end. So the deboarding comes along
  and nothing of the next flight's own lines does, past its lead-in.
- Lines are copied byte for byte (a line may be in two files where windows overlap), then one added line:
  `{"ts":<last copied line's ts>,"type":"flight_finished","data":{"flight_id":…,"planned_flight_id":…,"reason":"split"}}`.
- Torn lines (no readable `ts`) were left out, as every reader skips them.

**Results:** Dave's airline, 8 daily logs (22–29 Nov, 32 MB) → 18 flight files (9 settled flights, the rest early test
flights and interrupted attempts). `BlockTime-dev`: 17 (its copy predates flight 9). The three fixtures in
`tests/data` were split the same way.

**Checked before Dave's files were written:** on a scratch copy, the 0.18.1 `blocktime-debrief` on the daily logs and
the 0.19.0 one on the split files printed the same output for all nine settled flights (scores 94, 94, 82, 88, 100,
74, 94, 86, 88); Flights found the same 18 flights and 18,285 track points; flight 9's replay opened. After the
split, Dave's files were byte-identical to the copy's and every daily log's SHA-256 unchanged.

**To redo it:** rename `events\flights\` away (don't delete: D-224), split again from the daily logs with the rules
above, and compare the debrief output the same way. Flights recorded on 0.19.0 exist only as flight and between
files, so move those back in afterwards.

## Store Python and `%LOCALAPPDATA%`

The `python3` on Dave's machine is the Microsoft Store build. It could read and write `%LOCALAPPDATA%\BlockTime`, but
`%LOCALAPPDATA%\BlockTime-dev` didn't exist for it (FileNotFoundError), though Git Bash and PowerShell list it. The
Store sandbox's view of AppData isn't the real one for every folder: copy files to a scratch folder with the shell
first, and check what a script wrote with PowerShell, not with the script itself.
