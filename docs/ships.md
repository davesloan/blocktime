# Ships: one SimBrief profile and livery per layout (milestone 18c)

Designed with Dave on 2026-12-01, while starting milestone 19's brainstorm (D-304). It comes before Journeys
(milestone 19) because it changes Add Aircraft and the airplane table that rotations built from journeys will use.

## Intent

Dave wants to fly a fleet of up to 20 airplanes with **one livery and one SimBrief profile per layout**: three of
each for a fleet of 737-800 Economy, 737-800 Premium and 777-300ER airplanes. He never touches the sim's
customize section. He loads the right aircraft and livery and flies.

BlockTime today makes that impossible. Each airplane needs its own SimBrief profile (a unique Internal ID and its
registration, read from a screenshot; D-087, D-242, migration 11's unique indexes), and the SimBrief import refuses a
plan made with any other profile. So 20 airplanes mean 20 SimBrief profiles. Every lease means making a new profile
first, and a weight change means editing every profile of that layout.

Per-airplane registrations can't be kept by sending them to SimBrief either. The registration in the plan must match
the sim's (the livery's default). Otherwise SayIntentions rewrites the sim's registration to the plan's about a
minute after loading. PMDG keeps each airplane's saved configuration in a file named after the registration, so the
rewrite loses it (Dave, 2026-12-01).

So **the registration belongs to the layout, not the airplane.** BlockTime identifies its airplanes by a ship
number instead.

## Goals

- One SimBrief profile per layout, shared by every airplane of that layout. Its registration is the livery's
  default, so SayIntentions never rewrites it.
- Each airplane is known as **Ship N (layout)**, e.g. "Ship 4 (737-800 Economy)". N is the airplane's database id
  (`airplane_id`): it counts across the whole airline, starts at 1, and a returned ship's number is never reused.
  Nothing extra is stored: the name is built from the id and the layout.
- BlockTime no longer shows or stores registrations. Everywhere the app shows one today, it shows the ship's name
  instead (or "Ship N" where the layout is already on screen).
- Layouts renamed: **737-800 Premium** (today's Two-class: 12 first, 148 economy) and **737-800 Economy** (today's
  All-economy). The other layouts keep their names.
- The **737-600 is removed** entirely: its aircraft file, its catalog type and its tests. Dave won't fly it, and none
  was ever leased.
- **Add Aircraft:** the first airplane of a layout needs the SimBrief profile screenshot, as today. After that, adding
  one is picking the layout: no screenshot and no new SimBrief profile.
- **New screenshot** (aircraft screen) updates the layout's profile, so it changes every ship of that layout.
- **The layout owns everything that describes the airplane:** the seats per cabin and the hold shares (from the
  aircraft file), and everything read from the SimBrief screenshot (weights, max cargo and so each hold's limit, the
  runway, landing weight, passenger and bag weights). Editing an aircraft file or re-reading the profile changes every
  ship of that layout at once. A ship keeps only what is its own: where it is, its fuel, its lease rate per block hour
  (frozen at lease, D-284), its delivery state, its free flight number and its lease and return dates. Settled flights
  keep their own `flight_cabin` and money lines, so history doesn't change. This replaces D-082's copy at lease for
  everything but the lease rate (Dave, 2026-12-01).
- **Dave's airline moves over in the migration:** its 7 airplanes keep their ids, so they become Ships 1–7, returned
  ones included, and their flights stay with them. Each leased airplane (Ship 4, 737-800 Economy; Ship 6, 777-300ER;
  Ship 7, 737-800 Premium) is today the only one of its layout, so its current SimBrief profile becomes that layout's
  shared profile.

## Non-goals

- Journeys (milestone 19).
- One livery per airplane (D-087 already turned it down: too much work to keep 20 liveries in step).
- Checking that the sim's registration matches the layout's profile (D-088's matching check stays: the type's sim
  folder and the origin).
- Picking or editing ship numbers.

## Anti-goals

- **Anything that makes SayIntentions rewrite the sim's registration.** BlockTime never sends a registration to
  SimBrief (no `reg=` in the dispatch link). The profile's own registration is what goes on the plan.
- Losing or relabelling history: settled flights, the ledger and the event logs keep pointing at the same airplane
  rows. Old event logs (never deleted, D-224) must still read.
- Renumbering ships: a migration that rebuilds `airplane` keeps every `airplane_id`.

## Constraints

- Ship numbers rest on `airplane` rows never being deleted (returned airplanes stay, flights point at them). Without
  `AUTOINCREMENT`, SQLite only reuses an id if the highest row is deleted, which never happens. A lease rolled back
  doesn't use up a number.
- The database rules (CLAUDE.md, D-078, D-090): a shared profile is a row of its own with a foreign key, not a value
  copied onto every airplane that must be kept in step.
- The debug build and `--demo` have their own databases, so their ship numbers differ from Dave's. That's fine.

## Approaches considered

1. **One SimBrief profile per layout; each airplane gets a ship number** (picked by Dave). The registration lives
   only in the livery and the profile; BlockTime names airplanes by ship.
2. **One profile per layout, a registration per airplane sent to SimBrief with `reg=`.** Rejected: SayIntentions
   would rewrite the sim's registration to the plan's and PMDG would lose the saved configuration.
3. **One livery per airplane** (today's model made to work). Rejected: 20 liveries and 20 profiles to keep in step,
   the work this removes.
4. **Keep one profile per airplane but make leasing cheaper** (copy a same-layout airplane's values). Rejected: still
   one SimBrief profile per airplane to make and maintain.
5. Ship numbers per layout, or a separate counter that never goes back. Dave chose the primary key instead: a natural
   count with no work to get it, airline-wide.

## Decided by Dave

- Approach 1; ship number = `airplane_id`, airline-wide, never reused; the name "Ship N (layout)"; nothing stored.
- Registrations neither shown nor stored by BlockTime.
- Layout names 737-800 Premium and 737-800 Economy; the rest unchanged.
- The 737-600 removed.
- Existing airplanes numbered by their ids, returned ones included.
- Add Aircraft: a screenshot only for a layout's first airplane; New screenshot updates the layout's profile.
- The layout owns the seats, holds, weights and limits; a ship keeps only its own state and lease rate.
- Its own milestone, 18c, before Journeys.

## Claude's calls (Proposed, D-305)

- **A `layout` table** (one row per layout in the aircraft files, written from them at start like `aircraft_type`,
  with its seats per cabin and hold shares), referenced by `airplane.layout_id` in place of `airframe_name` text. The
  SimBrief profile hangs off it, one row per layout with the Internal ID unique: what `airplane_simbrief` and
  `airplane_limits` hold today, and max cargo, from which each hold's limit follows with the layout's shares.
  `airplane_cabin`, `airplane_hold`, `airplane_limits` and `airplane_simbrief` go; the readers (New Flight, the loads,
  dispatch, the fleet cards) read the layout and its profile. A leased ship's layout always has a profile: the first
  lease of a layout writes it in the lease's transaction. Only returned ships can sit on a layout without one (the
  BBJ2 after the migration), and nothing about a returned ship reads the profile.
- **The import check** compares the plan's Internal ID with the layout's profile. The plan's registration isn't read
  or checked.
- **Inside the app airplanes are keyed by `airplane_id`**, not registration: `openForAirplane`, the Fleet and
  aircraft screen signals, `--fly <ship>`.
- **The event log:** `flight_accepted` writes `airplane_id` in place of `registration` from this version. Readers
  accept both (old logs carry `registration`). recorder.md's event table updated.
- **Wording:** "Return Ship 4?"; the Load card "LOAD · Ship 4 · B738 · passenger"; the Flights card "Ship 4 · B738 ·
  1:25 block"; the logbook's longest "Ship 6 (777-300ER Standard)"; error texts that named a registration name the
  ship.
- **The tail number (SimBrief's Fin Number) goes too**, like the registration: in a shared profile it would be the
  same for every ship, and the ship number replaces it. `airplane.tail_number` is dropped and the aircraft screen no
  longer shows it.
- **A ship never changes layout.** Today a re-read with a different Max Passengers moves one airplane to another
  layout; that goes. A screenshot whose Max Passengers doesn't match the layout's seats is refused with a line saying
  so. A different layout is a new lease.
- **The migration seeds a layout's profile only from a leased ship** (Ships 4, 6 and 7 today). Returned ships'
  `airplane_simbrief` rows are dropped (Ship 3's and Ship 5's): they describe no airplane Dave can fly, and the
  migration's usual backup keeps them. The BBJ2 and every other layout start with no profile, so their first lease
  asks for a screenshot.
- **After the upgrade Dave checks the three seeded profiles**: each one's registration must be its livery's default
  (otherwise SayIntentions rewrites it). If he makes new shared profiles instead, New screenshot on any ship of the
  layout replaces the seeded one.
- **Version 0.25.0.**

## Left to the builder

- The migration's exact steps (rebuild order, the existing per-airplane rows that become per-layout profiles, the
  layout renames on existing rows, dropping the registration column and its unique index), with a test on an empty
  database and a disabled test on a copy of Dave's airline.
- Where Add Aircraft asks for the screenshot (only when the layout has no profile yet) and how the form looks
  without one.
- Which tests change for the renamed layouts and the removed 737-600.

## As built (0.25.0)

- **`airplane` keeps no type either** (Proposed, D-306): its type is its layout's, so `aircraft_type_id` went with
  `airframe_name` in migration 18 (third normal form; the plan had kept it).
- **The schema:** `layout`, `layout_cabin` (seats), `layout_hold` (`share_lb`, `ratio`) and `simbrief_profile` (one
  row per layout, the Internal ID unique), in `database.md`'s milestone 18c section. `layouts.h` reads and writes them.
- **Add Aircraft** lists every layout with "160 seats · profile read 2026-12-01" or "needs a SimBrief screenshot". A
  layout with its profile is leased as it is; one without shows the screenshot drop, then the fields, checked against
  that layout's type and seats.
- **New screenshot** on the aircraft screen has no layout picker: its prompt names the layout and says every ship of
  it is updated. Refused while any ship of the layout has a planned flight.
- **Fly** on a ship whose layout has no profile says "Ship N needs its layout's SimBrief profile: use New screenshot on
  the aircraft screen."
- **The feed's** start line reads "STARTED RECORDING  Ship 2  KBFI → KPDX"; an old line's registration isn't shown.
- **`resetFlightMoney`** (migration 16) still reads the old per-airplane tables: it runs inside migration 16, before
  18 exists.

## Documents to update when it's built

design.md §3 (airframes and airplanes), fleet.md (cards, the aircraft screen, Add Aircraft), database.md (`layout`,
the profile, `airplane`), dispatch.md (the Load card, the import check), recorder.md (`flight_accepted`), roadmap.md
(18c), README (the upgrade step).
