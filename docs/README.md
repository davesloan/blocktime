# Docs index

| File | What it's for |
|---|---|
| [design.md](design.md) | Full product design: how the airline works, rules, numbers |
| [recorder.md](recorder.md) | Spec for the flight recorder inside the app: events, phases, milestones, event log format |
| [database.md](database.md) | The airline database: tables, keys, rules and the entity diagram (D-078) |
| [debrief.md](debrief.md) | The debrief (milestone 10): procedure checks, landing stars, the score and Claude's review (D-156 to D-162) |
| [dashboard.md](dashboard.md) | The dashboard (Live Flight Screen) redesign after the MVP, with sketches in `images/` (D-150 to D-154; the instrument panel look, D-179) |
| [fleet.md](fleet.md) | Milestone 15b: the Fleet slots screen, Add Aircraft from a SimBrief screenshot, the aircraft screen, return and instant delivery (D-239 to D-246; mockups in `mockups/fleet/`) |
| [dispatch.md](dispatch.md) | Dispatch on Your Flight, the dispatch report, the flight summary and the debrief, after the MVP (D-233 to D-235; mockups on the design canvas) |
| [ships.md](ships.md) | Milestone 18c: one SimBrief profile and livery per layout, airplanes named "Ship N (layout)", the layout owning seats, holds and weights (D-304, D-305) |
| [money.md](money.md) | Milestone 18: the money's targets, the rates, the lease per block hour, free deliveries and the one-time reset of Dave's airline (D-283 to D-294) |
| [journeys.md](journeys.md) | Milestones 19a–19d: journeys, rotations in the making, planned in full and flown at full load (D-307, D-308) |
| [rotations.md](rotations.md) | Milestones 21–25: rotations and background flying, the dispatcher's daily schedules, delays and events, the Flight Board and a background flight's live view (D-328 to D-337; mockups `mockups/m21-*`) |
| [replay.md](replay.md) | Flight replay (milestone 11): a read-only window that plays a recorded flight on Live at 1×–10× to check the dashboard (D-163 to D-168, D-175, D-176) |
| [roadmap.md](roadmap.md) | Milestones from here to the MVP (the complete flight flow) and after |
| [decisions.md](decisions.md) | Append-only log of decisions and why they were made |
| [progress.md](progress.md) | Session-by-session progress log (newest first) |
| [qt-ui-test-context.md](qt-ui-test-context.md) | Why the Qt UI test builds were run, what Dave wanted, and the result: Qt won (D-050, D-063) |
| [plans/](plans/) | Implementation plans, one per milestone or test build |
| [reviews/2026-11-27-technical-review.md](reviews/2026-11-27-technical-review.md) | The in-depth technical review of 0.16.0: the Principal Engineer's assessment and grades, findings by area, and a suggested fix order |
| [notes/](notes/) | Small how-to and quirk notes discovered while building |

## Notes

_Add a link here for every file created in `notes/`._

- [simconnect-setup.md](notes/simconnect-setup.md) — where the SDK lives, linking (/MD!), pack(1), dispatch quirks
- [little-navmap-reference.md](notes/little-navmap-reference.md) — what we learned from Little Navmap's SimConnect code
- [msfs-observed-behaviour.md](notes/msfs-observed-behaviour.md) — facts from our own sim tests (loading, pause, scenery freezes, PMDG fuel/brake, AGL quirks)
- [msfs-junk-data.md](notes/msfs-junk-data.md) — junk samples while loading / at 0,0 and the filter for them
- [cpp-gotchas.md](notes/cpp-gotchas.md) — C++ traps the compiler doesn't catch: two structs with one name (an ODR crash)
- [qt-setup.md](notes/qt-setup.md) — Qt install, build quirks (C4702, windeployqt), map tiles, QML gotchas, hot reload, remembering the window across monitors
- [airport-data.md](notes/airport-data.md) — the airport import's sources, licences, columns and filter results
- [simbrief-airframes.md](notes/simbrief-airframes.md) — what a SimBrief airframe holds, where its ID is, and N814SX's (BBJ2) checked weights
- [pmdg-variables-from-spad.md](notes/pmdg-variables-from-spad.md) — PMDG 737/777 data values and switch events from Dave's SPAD.neXt profiles; the milestone 6 probe's target list
- [simbrief-api.md](notes/simbrief-api.md) — the dispatch page's parameters, the OFP fetch (don't poll it), JSON v2 fields, the page's freight Auto overriding `cargo`
- [sayintentions-api.md](notes/sayintentions-api.md) — the two keys, getWX's real answer, assignGate and the ATC log for later
- [claude-debrief.md](notes/claude-debrief.md) — the first real review calls: tokens, time, cost (about $0.05), and what the timeline must carry so Claude doesn't guess
- [event-log-layout.md](notes/event-log-layout.md) — the event log's folders from 0.19.0, how the old daily logs were split by hand, and how to redo it
- [aviation-weather-api.md](notes/aviation-weather-api.md) — NOAA's free TAF and METAR API for background weather: URLs, what came back, how far back METARs go
- [probe-flight.md](notes/probe-flight.md) — `--probe`: GSX, PMDG switches and airport facility data for milestones 7–10; how to build it with the PMDG SDK headers
