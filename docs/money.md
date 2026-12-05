# Money: fares, the lease by the hour, and a fresh start (milestone 18)

Designed with Dave in the brainstorm of 2026-11-30, after milestone 17b. It settles the money item (D-216 to D-221):
the numbers were modelled against Dave's 12 settled flights and against made-up legs from 150 to 5,000 nm (the
scripts were throwaway; the figures below are their results).

## Intent

Flights earned too little. A 737-800 leg made about $9k before the lease, and the $235k monthly lease spread over
Dave's flights turned most of them into a loss. An airplane he wasn't flying drained cash until returning it felt
like the only sensible move.

BlockTime is a hobby, not a job. The money is there to make flying in the sim mean more:

- **Earned, but neither tight nor a windfall.** Each flight visibly moves the airline forward; a year of flying
  doesn't make it rich.
- **Never punished for flying less.** An airplane on the ground costs nothing. Two or three flights a week, on a
  Sunday, is a normal schedule.
- **Not a FlyHub clone.** No reputation score and no purchasable programs. Hours flown stay the one thing that grows
  (slots now; the admin fees' ramp with rotations).

### Goals

- The lease is charged per block hour flown (D-219), as one of the flight's own money lines. No monthly charge, no
  refund on return.
- Fares a step towards real ones: today's short-haul fares were already close to a real one-way fare per flight
  (BTS's $307 average ticket is a whole itinerary, connections included); long legs were low.
- The 777 earns about 2× a 737-800, not 3–4×: its ground crew, maintenance and lease cost more.
- The BBJ2 earns a little more than a 737-800 and less than a 777-300ER.
- Freighters pay their way, with a cargo rate per family.
- Delivery flights are free. Flying one yourself earns a $1,000 Self-Delivery Bonus; instant delivery is free too.
- Dave's airline starts again from $0: every settled flight is priced again under the new rules, once, and the
  balance is their total.

### Non-goals

- Rotations, background flights and their admin fees: the rules are recorded below for that milestone.
- Anything to spend money on (a money sponge): deferred to the rotations and Journeys brainstorm.
- The flights-per-month setting (D-220): dropped; it may come back if the money feels wrong after flying on the new
  rates.
- The pilot logbook (flights, hours by family, average block time): milestone 18b, with its own brainstorm and
  mockups first.

### Anti-goals

- Money that doesn't add up: every line is still $5-rounded, stored and summed (D-080); the reset is tested line by
  line.
- Anything recurring: no charge may ever fall due while Dave isn't flying.
- A floor on a flight's result. A flight may lose a little, rarely: a low load at night on a long leg. If one shows up
  in testing, the numbers are looked at again (Dave, 2026-11-30).

## The targets (what the numbers were balanced to)

Per-leg figures are balancing targets at an average leg (1:45 block, about 560 nm on a 737, 610 nm on a 777,
daytime loads of 95%, no belly cargo). Nothing pays per leg: every flight runs the usual calculation from distance,
weights and block time.

| | A 1:45 leg | A year of 12 legs a month |
|---|---|---|
| 737-800 | about $10–17k | about $1.5–2.5M (the first million around mid-year) |
| 777-300ER | about 2× the 737-800 | about $2.5–4M |
| BBJ2 | a little above the 737-800 | |
| A waste of a year | under about $3.5k | under about $500k |

D-216 still holds: on every type, profit per hour of Dave's time (block time plus an hour at the gates) is highest on
short legs.

### Rotations, later (the rules this milestone records)

- A fully built rotation network adds about **2–3× what Dave's own flying earns**, with a ceiling of about **$10–15M
  a year** for a 20-airplane fleet.
- Background flights run **exactly the same calculation** as Dave's flights, plus one extra cost line only they pay:
  **ADMIN FEES**, worked out from block hours and distance so it scales like everything else.
- The fee shrinks as Dave's hours grow (the same hours that open slots). An average background leg nets about
  $250–500 at first, rising to about $1,200; the ramp keeps going after slots fill, to about 500 h (confirmed with
  D-292).
- **The per-leg nets govern** (D-333, rotations brainstorm 2026-12-04): with full days (about 7 legs a ship) a full
  network would pass the yearly figure above, but slots and journeys flown in full before a rotation keep growth in
  check. Money is a reward, not the goal. The rotations design is `docs/rotations.md`.
- **As built (milestone 21, D-338):** ADMIN FEES = (`per_block_hour` × block hours + `per_nm` × distance) × a share
  that falls from 1 at 0 h of Dave's flying to `share_at_ramp_end` at 500 h, flat after; rates by family in
  `rotations.yaml`. Shown as one line, "1.8 h × $X", the distance part folded into the hourly rate. Dave's hours are
  read as of the leg's block in. The reference legs net: 737-800 $385 at 0 h and $1,185 from 500 h; 777-300ER $375 and
  $1,200; BBJ2 (VIP, narrowbody rates) $970 at 0 h (`tests/rotation_config_test.cpp`).

## The rates

All in `rates.yaml` (D-107) except the lease, which is a type's value in its aircraft file (D-243).

| Rate | Was | Now |
|---|---|---|
| Economy fare | $90 + $0.075/nm | **$90 + $0.10/nm** (business 3×, first 5×, unchanged) |
| Widebody ground crew (`handling`) | $2,800 a turn | **$7,500 a turn** |
| Widebody maintenance | $700 per block hour | **$2,500 per block hour** |
| VIP fare (BBJ2), per seat sold | $180 + $0.48/nm | **$300 + $0.45/nm** |
| Charter (BBJ2) | $7,500 per block hour, 2 h minimum | **$12,500 per block hour**, 2 h minimum |
| Belly cargo on passenger flights, per 100 lb | $15 + $0.028/nm | unchanged |
| Narrowbody freighter cargo (737 BCF), per 100 lb | $15 + $0.028/nm | **$42 + $0.042/nm** |
| Widebody freighter cargo (777F), per 100 lb | $15 + $0.028/nm | **$29 + $0.029/nm** |
| Self-Delivery Bonus | — | **$1,000** a flown delivery, whatever its distance or block time |

Every other rate (fuel, landing, gates, narrowbody ground crew, ATC, catering, cargo handling, crew, narrowbody
maintenance) stays as it is. The freighter rates differ by family the way real cargo does: small freighters fly
express and overnight parcels at a premium; big ones carry bulk freight at less per pound.

### The lease per block hour

Each type's old monthly rate ÷ 250 (a real airplane's block hours a month), except the 777s, which were raised with
their ground crew and maintenance:

| Type | Was (a month) | Now (per block hour) |
|---|---|---|
| 737-600 | $125,000 | **$500** |
| 737-800 BBJ2 | $150,000 | **$600** |
| 737-800 | $235,000 | **$940** |
| 737-800 BCF | $85,000 | **$340** |
| 777-200ER | $315,000 | **$3,270** |
| 777-300ER | $385,000 | **$4,000** |
| 777F | $500,000 | **$5,195** |

- The lease line is "Lease", working "1.9 h × $940". It's charged on every flight with a block time, delivery flights
  excepted (they're free), and worked out again at settlement from the real block time, like pilots and maintenance
  (D-109, D-222: its rate is locked when the flight is accepted).
- The rate is copied onto the airplane when it's leased, as the monthly rate was (D-082): editing an aircraft file
  changes future leases only.
- Leasing charges nothing; returning refunds nothing. An airplane that isn't flown costs nothing.
- Add Aircraft still refuses a lease while cash is below zero (design.md §5). With nothing charged at lease, nothing
  else about cash stops a lease, and a lease is never returned for being unpaid.

### Loads

Widebody passenger flights (the 777 airliners) departing at night (before 7 am or after 7 pm local) roll **60–90%**
instead of 40–80%: a 777 at night earns noticeably less but rarely loses money. Every other load rule is unchanged
(design.md §9).

### Delivery flights

- **Flown yourself:** every cost line goes (no fuel, landing, ATC, crew, maintenance or lease). The flight's only line
  is the **Self-Delivery Bonus**, $1,000. It still earns hours (D-114), and the fuel it lands with stays on record.
- **Instant delivery** (D-245): free. The airplane arrives with 0 lb on record, as today, and earns no hours. The
  Delivery fee line and its estimate go.

## How the airline sees it

- **New Flight, the dispatch report and the summary** show the Lease line with its working, and a delivery flight's
  bonus. The board needs a short label for each (LEASE, DELIVERY BONUS or shorter, as the board's width allows).
- **Add Aircraft** shows the lease as "$940 per block hour" and says nothing is charged until the airplane flies;
  instant delivery shows as free.
- **The aircraft screen's Return** asks once, with no refund to show.
- **Fleet's character sheet** drops "leases per month". Milestone 18b puts the logbook there.
- **Money** shows the ledger as before; after the reset it starts with flight 1's bonus.

## The reset (Dave's airline, once)

Dave chose a one-time migration (migration 16, schema 16), and a one-time exception to "history is facts": the ledger
is rebuilt, not corrected with reversing lines, so the Money page reads as if the new rules had always applied
(D-283's exception, Dave 2026-11-30). It runs like every migration: the airline is copied to
`blocktime.before-schema-16.db` first (D-226), and everything below is one transaction.

1. **Schema:** `airplane.monthly_lease_cents` becomes `hourly_lease_cents` (> 0, a multiple of 500), each airplane's
   value from its type's new rate, returned airplanes included (a rebuild). `lease_charge`, `lease_refund` and
   `instant_delivery_line` are dropped; `instant_delivery` stays as the record of where a plane was delivered. A new
   ledger category `self_delivery_bonus` ("Self-Delivery Bonus").
2. **The ledger is emptied:** the opening cash, every lease month, refund, delivery fee and flight line, with their
   `flight_money_line` rows.
3. **Every settled flight is priced again** with the new rates and the same pricing code the app uses, from what's
   stored about it: its kind, cabins (`flight_cabin`), cargo, the great-circle distance from its origin to its
   planned destination, its plan's block time (`flight_plan.est_block_s`) where a line is "as previewed", its real
   block time for pilots, flight attendants, maintenance and the lease, its fuel added (fuel out − fuel on record,
   never below 0) at the flight's own locked fuel price, and its airplane's seats and limits. Delivery flights get the
   bonus only. The lines are posted at the flight's block-in time with their `flight_money_line` rows.
4. **Accepted breakdowns are priced again too** (flights 9–12, Dave 2026-11-30, the same one-time exception). The
   Flight Summary rebuilds each line's working and its "vs the dispatch report" changes from the accepted breakdown
   (`settledMoney`, D-235); left at the old rates it would no longer match the ledger, and every line would fall back
   to "The working couldn't be rebuilt for this flight." So each accepted breakdown is replaced by the new rates'
   preview from that flight's own plan (its loads, plan block time and planned fuel, with its locked fuel price), as
   if it had been accepted under the new rules, and its settled lines are that breakdown re-worked by
   `settleAccepted` with the real block time and fuel, exactly as settling does. The summaries of flights 9–12 then
   show their workings and changes again. Flights 1–8 were settled before the dispatch report and keep "no working
   kept": an acceptance they never had isn't invented.
5. **The balance** is the sum of those lines. On Dave's airline the model gives about **$198,600** (a second,
   independent model got $5 less; the build's figure is checked against this table before the release):

| # | Flight | Airplane | Net, re-priced |
|---|---|---|---|
| 1 | Delivery KBFI–KPDX | BBJ2 N814SX | $1,000 |
| 2 | VIP KPDX–KSFO | BBJ2 N814SX | $14,175 |
| 3 | Passengers KSAN–KSLC | 777-300ER N916SX | $15,960 |
| 4 | Passengers KSLC–KLAS | 777-300ER N916SX | $23,345 |
| 5 | VIP KSFO–KLAS | BBJ2 N814SX | $13,130 |
| 6 | Charter KLAS–KSAN | BBJ2 N814SX | $19,040 |
| 7 | VIP KSAN–KSJC | BBJ2 N814SX | $12,585 |
| 8 | VIP KSJC–KSAN | BBJ2 N814SX | $13,580 |
| 9 | Delivery KBFI–KPDX | 737-800 N818SX | $1,000 |
| 10 | Passengers KSAN–MMSD | 737-800 N781CR | $10,840 |
| 11 | Passengers KMEM–KTPA | 777-300ER N771CR | $36,350 |
| 12 | Passengers KTPA–MMUN | 777-300ER N771CR | $37,605 |
| | **Balance** | | **about $198,600** |

The migration's rates are written into the migration itself, not read from `rates.yaml` or the aircraft files, so it
gives the same answer whenever it runs. The starting cash goes: `airline.yaml` loses `starting_cash` and nothing posts
an opening balance (a new airline starts at $0). A planned flight that hasn't flown when the migration runs loses its
acceptance and is priced again when Dave re-imports or accepts it; the upgrade steps say to settle or cancel any
flight first (D-099: the happy path).

**Tests:** an airline built through every migration with fixed flights (a passenger flight with business, first and
cargo, accepted on the dispatch report; a VIP flight; a charter shorter than its minimum; a flown delivery; an instant delivery; a returned airplane)
comes out with each flight's lines equal to hand-worked figures, an accepted flight's summary rebuilt with its
workings (not the "couldn't be rebuilt" fallback), the balance equal to their sum, no lease or refund
lines left, `foreign_key_check` empty. The migration on a copy of Dave's airline is checked by hand against the
table in step 5 before the release.

## Approaches considered

| Approach | Trade-off | |
|---|---|---|
| **The lease rate on `airplane`, hourly instead of monthly** | One column; the monthly tables go, since the reset leaves no monthly lease anywhere | **Chosen** (Dave) |
| A `lease` table with monthly-or-hourly terms (review 2.2) | Only needed if monthly leases lived on beside hourly ones; structure that guards nothing after the reset (D-090) | |
| **The reset as a migration** | Tested, runs once, atomic with the schema change | **Chosen** (Dave) |
| A one-off tool run by hand (like D-259's log split) | No migration code, but untested and repeatable by mistake | |
| Correcting lines instead of a rebuilt ledger | Keeps the rule that history is facts; the Money page would show the old history and its reversal | Dave chose the rebuild |
| A floor on a flight's result (a lease rebate up to $0) | Guarantees no loss; Dave preferred rare losses as variation | |
| A reputation score raising fares, programs to buy | FlyHub's mechanics; BlockTime keeps hours as its progress | |
| A deposit on each lease | A temporary sponge only; it can quietly push an idle plane back | Dropped by Dave |

## Left to the builder

- Where the lease line sits among the costs, and the board's short labels.
- How the migration runner runs a C++ step (the re-pricing) inside migration 16's transaction.
- The tests that pin the balance: a test with the shipped `rates.yaml` that the 737-800 and 777-300ER reference legs
  land in their target bands and that short legs pay best per hour (D-216), so a later rate edit that breaks the
  balance fails a test.
