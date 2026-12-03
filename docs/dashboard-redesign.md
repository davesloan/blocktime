# Dashboard redesign v1 (milestone 20, a spike)

> **Dropped (2026-12-03, D-325).** Built as 0.30.0 on `dashboard-redesign-v1`, which is kept; Dave didn't want any
> of it, and nothing was merged. Live is as `dashboard.md` describes. This file stays as the record of what was tried.

The design for a lighter Live dashboard, from the brainstorm with Dave on 2026-12-02 and 2026-12-03. It is built as a
**spike on the branch `dashboard-redesign-v1`** (D-322): if Dave doesn't like it, he switches back to `main` and the
branch is dropped; if he does, `main` is fast-forwarded to it. The design itself is on `main`. `dashboard.md` describes Live as built on `main`; this
file describes what the spike changes. If the spike is merged, this file is folded into `dashboard.md` and removed.

Mockups (made-up numbers; open them in a browser at full window width):
- `mockups/m20-header-map.html`: the whole page in cruise. **This is the approved look.**
- `mockups/m20-counters.html`: the counters on their own, with a step-climb button to watch the wheels roll. Its panel
  layout is an earlier step; take the layout from `m20-header-map.html`.

## Why

Live shows too much, and most of it Dave already sees in SimBrief, the PMDG EFB, Navigraph or SayIntentions. He likes
the header, and some readouts are worth keeping, but he wants a **map that updates live** with his progress along the
planned route. Making room for it means smaller gauges and fewer readouts.

## Goals

- A live map beside the header, showing the planned route, the track flown so far in altitude colours, and the
  airplane. It replaces the header's route line as the progress view.
- The four steam gauges replaced by small **odometer counters**, like an old car's mileage counter, which are still fun
  to watch.
- Only the readouts Dave chose (below). The ATC card goes.

## Non-goals and anti-goals

- **Display only (D-323).** Nothing about what BlockTime collects, logs, fetches or scores changes. ATC and the ATIS
  are still fetched and logged, the debrief scores every check (the altimeter checks included), and the predictions
  are still computed. Code that only fed something removed from the screen stays; it isn't deleted in the spike.
- No vertical speed, plan bugs (cruise speed, VREF, plan fuel), taxi speed face or radio altimeter: when Dave needs
  those he is flying and reads the cockpit (Dave).
- No radio frequencies, as before (D-191).
- Anti-goal: a map that needs clicks or pans by itself. It always frames the whole route.
- Anti-goal: continuous animation beyond what's allowed today. The counters' wheels and the map's airplane glide from
  one 1 Hz sample to the next, like the gauge needles and the route line (D-205, D-255); nothing moves between changes.

## Approaches

1. **Change Live in place, on a branch** (chosen, Dave). The spike edits the real Live page, its models and the
   readout lists. Switching back to `main` undoes all of it; a fast-forward keeps all of it.
2. **A second Live page behind a flag on `main`.** Both would be kept working side by side, and `main` would carry
   code that may be thrown away. Rejected: the branch does the same job with nothing left behind.
3. **QML only.** Not possible: the phase readouts are chosen in C++ (`inflight_readouts.cpp`), and the map needs the
   flown positions and the route's coordinates, which no model gives Live today.

## The page, top to bottom

```
┌ header (no route line) ─────────────┐ ┌ live map ───────────────────────────┐
│ XLY 8      Soxxly Airlines   0:41:07 │ │  route to fly: grey dots            │
│ KSAN ✈      Flight 8       ✈ KSJC   │ │  flown track: altitude colours      │
│ San Diego…  San Diego to…  Mineta…  │ │  airplane: the route line's marker  │
│ Departed…   212 NM flown…  Arrival…  │ │  TOC / step / TOD ticks             │
│             FL370 · M.78   On time   │ │                        © CARTO      │
└──────────────────────────────────────┘ └─────────────────────────────────────┘
( Pre-Flight | Departure | Climb | Cruise | Descent | Arrival )   ← full width, marker under it
                     Cruising at FL370                            ← the three status lines
                Climbing to FL370 · 10:51 AM
┌ inset panel ─────────────────────────────────────────────────────────────────┐
│ ┌BEACON ┐  IAS  [0268] KT     ALT  [037000] FT    ┌SEAT BELTS┐               │
│ │STROBE │  MACH [0.78]        FUEL [014210] LB    │APU       │               │
│ └LANDING┘  GS   [0452] KT     TIME [002:57] H:MM  └GEAR DN   ┘               │
│ CRUISE                                                                        │
│ [SOULS] [CRUISE] [TOP OF DESCENT] [LANDING] [FUEL AT LANDING] [ARR GATE]      │
└───────────────────────────────────────────────────────────────────────────────┘
```

### 1. The top row: the header and the map

Two cards side by side, half the width each, the same height.

**The header** keeps everything it shows today except the route line (Dave):
- The airline line: `XLY 8`, the airline name, the block clock.
- The origin on the left and the destination on the right: the code with its airplane glyph, the airport name, then
  `Departed 10:43 AM` and `Arrival 12:15 PM` with On time / Early / Delayed under it (D-192).
- Between them: `Flight 8`, the cities, the distance (`212 NM flown · 156 NM to go`), and the altitude and speed
  (`FL370 · M.78`) on a line of their own.
- **Both airport blocks are aligned at the top,** so the codes sit level. An airport name stays on one line and is cut
  with `…` when it doesn't fit (Dave: a wrapped KSJC name made KSAN look lower).
- The journey line (milestone 19c) stays where it is today.

**The map** (Dave: framed on the whole route):
- CARTO's dark tiles, as on Flights and Journeys (`RouteMap.qml`, D-059), with the credit line. Without a CARTO key,
  RouteMap's fallback (the lines on the dark background) is enough.
- **Framed on the whole route:** the origin, every navlog fix and the destination, with a margin. It reframes only when
  the flight changes or the map is resized, never as the airplane moves.
- **The planned route:** grey dots along the whole planned route, origin to destination, as a journey's legs to fly
  (D-317). They never move or disappear: the flown track is drawn over them, so where Dave follows the plan the
  track covers them, and where he leaves it (an ATC shortcut, vectors to final) the dots stay on the plan and the map
  shows him off course (Dave: "that's fine, it adds interest"). Without a SimBrief plan, the route is the straight
  line between the airports (as D-182).
- **The track flown:** lines in the four altitude colours of the other maps (`Theme.altitudeColours`: ground red, low
  yellow, middle green, cruise blue), in bands, not blended. The band is `track_bands.h`'s `bandOf` with the plan's
  cruise altitude as the top (35,000 ft without a plan), as the route line measured against it (D-182), so a climb
  turns blue as it nears the plan's level (Claude's call). Negative altitudes count as the ground.
- **After a restart mid-flight** (or a replay opened mid-flight), the track flown so far is read back from the flight's
  log (`readFlownTrack`), so it isn't lost (Claude's call).
- **The airports:** a small filled dot (about 7 px across, `Theme.textPrimary`) with the ICAO code beside it.
- **The airplane:** the route line's marker (D-255): a 20 px circle in the card's colour with a 3 px accent ring
  (`Theme.arcMarkerSize`, `Theme.arcMarkerBorder`). It shows from liftoff, as on the route line, and glides from one
  sample to the next. It sits at the airplane's **real position**, the end of the coloured track, whether or not
  that is on the planned route.
- **TOC, step climbs and TOD** (D-273) move from the route line to the map: a short tick across the route at each, with
  a small label, white while planned and green once flown, at the same places the route line used (`RouteMarks`).
- After block in, the whole track is coloured and the airplane sits at the destination.
- The map shows whenever the header does (a planned flight, an open flight or a summary); with nothing planned, Live
  has no header and no map, as today.

### 2. The pill and the status lines

The phase pill moves out of the header card and runs **the full width** of the page under the top row, with its marker
under it as today. The three status lines (and the shutdown checklist after block in) follow under the pill, centred,
unchanged.

### 3. The panel: counters and lamps

One band across the inset panel, centred, top to bottom matched to the counter rows:

| Left lamps | Left counters | Right counters | Right lamps |
|---|---|---|---|
| BEACON | IAS | ALT | SEAT BELTS |
| STROBE | MACH | FUEL | APU |
| LANDING | GS | TIME | GEAR DN |

- **The lamp strip across the top goes.** Each lamp sits beside a counter row, in a stack of three with a thin dark
  grey border (`#2A3038`, 1 px, rounded 6 px) so the lamps read apart from the counters (Dave). The lamps' look and
  flashing are unchanged (D-195, D-272).
- **ALT STD is no longer shown** (Dave). The debrief still scores checks 7 and 9 (D-323).

**The counters** (Dave), replacing the four steam gauges:

| Counter | Wheels | Example | White wheels | Value |
|---|---|---|---|---|
| IAS | 4 | `0268` KT | last 1 | indicated airspeed |
| MACH | 4, the second a fixed `.` | `0.78` | last 1 | Mach to two decimals |
| GS | 4 | `0452` KT | last 1 | ground speed |
| ALT | 6 | `037000` FT | last 2 | the altitude the altitude gauge shows today |
| FUEL | 6 | `014210` LB | last 3 | fuel on board |
| TIME | 6, the fourth a fixed `:` | `002:57` H:MM | last 1 | the fuel endurance (what FUEL REMAINING showed, `fuelRemainingMinutes`) |

- **Leading zeros** fill every wheel (Dave).
- **How the wheels turn:** the last wheel turns with the value; each wheel to its left turns only while the wheel on
  its right rolls from its top digit to 0, so each wheel moves slower than the one on its right. A fixed wheel (`.`,
  `:`) never turns. TIME's minutes are two wheels counting to 59 (the tens wheel has six digits).
- **Gliding:** the values glide linearly from one sample to the next over a second (D-205), so the wheels roll smoothly
  and are still between samples.
- **TIME shows whole minutes:** its wheels rest on a digit and roll over in about half a second when the minute changes
  (Claude's call: otherwise its last wheel would rest half-way between two digits for the whole minute).
- **The look** (Dave's reference: a car's odometer): thin wheels (about 21 × 38 px), dark grey (`#26282B`) with
  off-white digits, the white wheels cream (`#E6E1D3`) with dark digits; a lighter rim down each side of every wheel;
  shading top and bottom so it reads as a cylinder; a 7 px dark gap between wheels with a carry pinion's teeth just
  visible, which turn only while a carry happens; the wheels set in a dark recessed slot.
- **The counters and lamps show from planning to Finish Flight,** at the gate too (Dave). At the gate the band sits at
  the top of the panel with the Pre-Flight groups under it; from block out the phase readouts take their place. The
  lamps' flashing windows are unchanged, so none flashes at the gate (D-195).
- **No value** (TIME without a SimBrief plan's endurance, or anything before its first sample): the counter's wheels
  are blank, with no digits, never zeros: `000:00` would read as "no fuel left" (Claude's call).

### 4. The readouts (Dave)

**The ATC card goes.** **FUEL REMAINING goes** (TIME shows it). **SOULS stays first** in every phase.

| Phase | Readouts after SOULS |
|---|---|
| Departure (block out to liftoff) | RUNWAY, ALTIMETER |
| Climb | CRUISE, TOP OF CLIMB, TOP OF DESCENT, LANDING, DEST ALTIMETER (once the destination ATIS is in) |
| Cruise | CRUISE, TOP OF DESCENT, LANDING, FUEL AT LANDING, ARR GATE |
| Descent and approach | ALTIMETER, CONDITION, LANDING RWY, ARR GATE |
| Short final | WIND, RUNWAY, VREF, ARR GATE |
| Touchdown to block in | LANDING (stars, rate, G), ARR GATE |

At most six readouts, so one row. Each readout keeps today's content, aside and flags (D-189).

**The Pre-Flight panel** (at the gate, until block out):
- **Load sheet:** unchanged (block fuel, zero fuel weight, passengers by class, cargo by hold, the cruise level and
  transition altitude).
- **Departure:** only Gate, ATIS, OAT and Altimeter. Runway, heading, condition and wind go.
- **Clearance:** the whole group goes (SID, initial altitude, squawk, the countdown).

### 5. What doesn't change

- The status lines, the phase pill's sections and marker, the block clock, the predictions, the punctuality line.
- After block in: the Finish Flight button, then the Flight Summary in the panel's place (D-207). The map stays at the
  top with the whole track.
- The replay window shows the same page, as today.

## Settled with Dave after the first draft

- **The collapsing header goes** (D-187's collapse). With the route line gone the header is much shorter. A click on
  the pill does nothing, and the remembered setting is no longer read.
- **The counters and lamps show at the gate** (above).
- **Off the route, the planned dots stay put** (above).

Claude's call: the branch's first commit of app changes sets the version to 0.30.0, so a fast-forward lands it on
`main` as is.

## Spike rules (D-322)

- This design is on `main`. The plan and the build go on `dashboard-redesign-v1`, cut from `main` after this design's
  commit. No pull request.
- "Done" is as usual: it builds with no warnings, qmllint reports nothing, and all tests pass. Existing tests that
  check what Live shows (the readout lists, the panel models) change with it.
- New logic is plain C++ with tests, as everywhere: the wheels' positions for a value, the live track's runs and the
  route's coordinates and tick places. The QML only draws.
- Checked with `--demo` and replays of Dave's recorded flights with `--grab`; no sim test. Dave flies with it to decide.
- No code review while it's a spike. **If Dave keeps it:** a code review first, then `main` is fast-forwarded to the
  branch (rebased onto `main` first if `main` moved), this file folded into `dashboard.md`, and `main` pushed.
  **If not:** `git switch main`, then the branch is deleted.

## Left to the builder

Sizes, fonts and colours in `Theme.qml`; file and class names; how the live track reaches QML and how often the map's
lines are rebuilt (the thinning of `flight_track.h` may help); where the map's tick labels sit; the layout below
1920 × 1080 (smaller may scroll, D-248).
