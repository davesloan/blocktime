---
name: flight-audit
description: Audit Dave's most recent BlockTime flight(s) for bugs and errors. Reads the event logs, the airline database and any screenshots, checks every event type and subsystem against what was stored and shown, and reports a coverage table with verified findings. Use this whenever Dave asks to review, audit or check his latest flight(s), test flights or logs, asks whether anything looked off after flying, or sends flight results together with a list of requests or bugs, even if he never says "audit". Not for reviewing a code diff (code review) or chasing one bug that's already known (systematic-debugging).
---

# Flight audit

Dave flies BlockTime in MSFS and comes back with event logs, screenshots and usually a list of requests. This skill
is the "check the logs for anything that seems off" part of that. It's the one job where finding things is the
whole point, so it's worth spending time and usage on.

## Why this skill exists

On 2026-11-29 an audit like this missed three real bugs that another tool found: a service that went missing
between the log and the database, a readout left blank, and a picture that didn't show what it should. The cause wasn't laziness. It was the
shape of the work:

- **The request list took over.** Sixteen concrete requests pulled every look at the logs towards them, and the
  open-ended "anything off" shrank to the background of those requests. Subsystems Dave didn't mention got no look.
- **"As designed" was judged by the code's intent.** An event was read, the code was read, they agreed, and the case
  was closed. Nobody asked what Dave saw on screen as a result, which was a blank.
- **Nothing recorded what wasn't checked.** A gap felt exactly like "checked, fine".

The other tool's audit found more but got a basic fact wrong: it blamed a landing measurement on the departure
airport's runway. So the cure is breadth *and* verification. The steps below are built to stop each of these
failures.

## Inputs

- **Event logs:** `%LOCALAPPDATA%\BlockTime\events\`. Each flight is in `flights\flight-<first line's time>-p<n>.jsonl`
  (D-237). Between-flight lines (runways, thresholds, cockpit while no flight is open) are in `between\` and, before
  0.19, in daily `events-YYYY-MM-DD.jsonl` files. The layout is in `docs/notes/event-log-layout.md`, and every
  event's fields are in `docs/recorder.md`. Never edit, move or delete a log (D-224).
- **The airline database:** `%LOCALAPPDATA%\BlockTime\blocktime.db`, opened **read-only** only. The schema is in
  `docs/database.md`.
- **Screenshots** Dave attaches, and his own description of what happened.
- **The latest `docs/progress.md` entry:** its "Unverified" and "on your next flight you should see" lists say what
  this version changed and what it expects. Every item there gets checked against the flights.
- Never print or copy the keys in `settings.json`.

"Most recent flight(s)" means the newest files in `flights\`, by name. When unsure how many, take every flight from
Dave's last day of flying and say which ones.

## The order of work

### 1. Read Dave's message, then park the requests

Note his requests and questions, then set them aside until step 6. They tell you where he looked. They don't tell
you where the bugs are. When the open audit is done, answer them, pointing at findings where they overlap.

### 2. Inventory

```
python -I .claude/skills/flight-audit/scripts/log_inventory.py --last N
python -I .claude/skills/flight-audit/scripts/log_inventory.py <events>\between\<the flight days' files>
python -I .claude/skills/flight-audit/scripts/flight_rows.py --last N
```

The first prints, per flight file, every event type with its count, times, and each field's empty, zero and
distinct values, plus the state, phase and result sequences. The second does the same for the between-flight lines
(runways, thresholds). The third prints every database row stored for those flights. Read all three in full: they're
small.

Don't `Read` a whole flight file (about 4 MB, mostly telemetry). To look closer, grep for an event type, or write a
short Python filter over the lines (run it with `python -I` from a scratch folder).

### 3. Build the coverage table before looking for findings

Make one row for each of these:
- every event type in the inventory;
- every database table the flights wrote, plus the tables they should have written but didn't;
- every screen in the screenshots (the panels, header, dispatch report, summary, debrief);
- every item from the latest progress entry's unverified or next-flight lists.

Each row ends with a result: **OK** (and what was compared), **F-n** (a finding), or **not checked** (and why). The
audit is finished when every row has a result, not when the findings list looks long enough.

### 4. Work through every row with these lenses

For each row, find who writes the data and who reads it (`grep -rn '"<event_type>"' src/`). Then check:

- **Log → stored.** Did the reader produce the rows it should, with the right counts and times? Compare each
  sequence in the inventory with what the reader accepts. A state order it doesn't expect (a skipped step, a repeat,
  an unusual order) is where data goes missing quietly.
- **Log → screen.** For each value Dave sees (a readout, tile, tick, map or board row), find the field it comes from
  and say what the screen shows for this flight's value. An empty, null or 0 field is a finding until you've followed
  it to the screen and the stored row and found it harmless. Without a screenshot, use
  `BlockTime.exe --replay <log flight id> --at <phase> --grab <scratch>.png` for the moments that matter. A replay
  works on a scratch copy and never touches the airline (D-226).
- **Constant where it should vary.** A field that has the same value on every line, every airport or every flight
  is either truly constant or never really read. Find out which.
- **Against the outside world.** Check numbers against a source that isn't BlockTime: the airport diagram, the
  METAR and ATIS text, the OFP, the aircraft's limits, the sim's own readout in a screenshot.
- **Where the value belongs.** Before drawing a conclusion from a value, establish which flight, airport, runway
  and phase it belongs to: the touchdown's lat/lon, the matched runway, the line's time against the phase changes.
  This is the check the other tool skipped.
- **Plan against actual.** Block time, fuel by phase (taxi out, airborne, taxi in), runways, cruise level, times
  against the OFP.
- **Out of step.** Two sources that should agree but change at different times (SayIntentions' fields against its
  own text, a readout lagging its event), gaps (`sim_unresponsive`, pauses) and anything logged twice.
- **Errors.** `simconnect_exception`, `error` fields, failed web calls, "unconfirmed" or "unknown" results. Known ones
  documented in `docs/notes/` are OK: say which note.
- **The debrief.** Run
  `build\x64-release\blocktime-debrief.exe --log-dir "%LOCALAPPDATA%\BlockTime\events" --flight <log flight id> --prompt`
  (it reads no database, writes nothing and costs nothing). Check the facts it gives Claude against the log. Read
  the stored review (`flight_review`) for claims those facts don't support.
- **Dave's experience.** If he flew something by hand that BlockTime should have noticed (a go-around, a
  diversion, a turnaround), check that it did.

### 5. Verify every finding before it goes in the report

For each candidate finding:
- quote the evidence: the log line's time and values, the database row, or the screenshot;
- say which flight and airport it belongs to;
- find the cause in the code (`file:line`), or say you couldn't;
- say whether stored history or money is wrong. If it is, list which flights;
- classify it: **bug** (confirmed); **suspicious** (needs a probe or a flight to confirm); **outside BlockTime**
  (the sim, SayIntentions, SimBrief, PMDG); **as intended**, but only with what Dave sees and why that's right.

Drop a candidate that doesn't survive this, and say in one line what killed it if Dave might wonder.

### 6. Then answer Dave's requests

Go through his parked list in order. Each one gets the answer, the evidence, and any finding it overlaps.

## The report

Put the report in the reply (CLAUDE.md: print it, don't point to it), in this order:

1. **The flights audited:** a table of the log file, airplane, route, GSX or not, and database flight id.
2. **Findings,** most serious first, each numbered F-n. Give a one-line title, then the evidence, cause, effect on
   stored data, class, and a one-line fix idea.
3. **Coverage:** the table from step 3, every row with its result. This is how Dave can see what *wasn't* checked.
4. **Dave's requests and questions,** answered.
5. **Still unverified,** and what the next flight should show.

The audit only reports. It doesn't change code, config or the database. If Dave wants fixes, offer to turn the
findings into a plan in `docs/plans/` in the task format (D-279). If a flight shows something no fixture has, suggest
copying it into `tests/data/` (CLAUDE.md, D-174) rather than doing it unasked.

## Effort

Thoroughness over speed here: Dave would rather the audit take longer and catch the bug than come back sooner with
a short list. Spend the effort on breadth and verification, not on re-reading raw telemetry: the scripts and
targeted filters keep it affordable. If the flights are many or long and the audit risks running out of context,
audit the most recent flight fully first, then the others against the same table.
