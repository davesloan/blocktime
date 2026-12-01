# SayIntentions API (SAPI)

Researched 2026-11-23 for milestone 5's ATIS runways (design.md §13.2, D-070) and later milestones. Not yet tried
with Dave's keys.

Sources:
- The official SAPI reference: https://p2.sayintentions.ai/p2/docs/
- Help-center articles on kb.sayintentions.ai (the old freshdesk articles are gone)
- Unauthenticated test calls on 2026-11-23

## Keys

- Two keys. The **developer key** identifies the app and goes in an `X-Developer-Key` header, never in the URL, "so it
  doesn't end up in URLs, logs and browser history". The pilot's **`api_key`** identifies the pilot (portal account
  page, or `api_key` in `http://localhost:43117/flightJSON`).
- Developer keys come from https://p2.sayintentions.ai/p2/#developer-key. A **personal** key is issued at once and
  works only with your own `api_key`. A **distribution** key, for other pilots, is reviewed first.
- The developer key may not go in public source code, and each app needs its own. Keys must not be logged. BlockTime
  keeps both in `settings.json`, like the CARTO key.
- The docs say SAPI needs a subscription and is "in PREVIEW and Free". The test calls without any key returned data,
  which is undocumented: build with both keys.

## getWX

- `GET https://apipri.sayintentions.ai/sapi/getWX?api_key=<key>&icao=KBFI,KSAN` with the header. `icao` takes a
  comma-separated list; `with_comms=1` adds frequencies.
- Documented shape: `{"airports":[{airport, atis, atis_cpdlc, metar, taf, active_runway, wind_direction,
  wind_speed}], "comms":[...]}`.
- **The live answer differs from the docs**: no `active_runway`, but `active_runways_departing` ("16L,16R,17"),
  `active_runways_arriving`, `closed_runways`, `preferred_runway_ga_departing`/`_arriving`, `currently_operating`,
  `runway_source`, wind fields, `altimeter`, `current` (the ATIS letter). Undocumented, so parse it loosely and fall
  back to no runway.
- **`active_runways_departing` / `_arriving` can run one ATIS ahead of the spoken text** (KMEM, 2026-11-29): the
  spoken Bravo said "DPTG RWY 27" while the fields already held Charlie's "36L,36R,27", and taking the first gave 36L
  in a 250° wind. BlockTime reads the runways from the `atis` text first (D-270).
- Loose types: a field can come back as a number in one call and a string in another (wind 240 vs "130"). Runways
  come as "9R" in one field and "09R" in another.
- An airport without an ATIS: `"atis": ""`, runway and METAR fields still filled. An unknown ICAO: HTTP 200 with
  `{"airports":[]}`.
- Errors: `{"error":"..."}` with 400, 401, 403 or 500 ("The provided API key is invalid.").
- No strict rate limits; they ask apps to cache weather and avoid rapid-fire calls.

## Later milestones

- **assignGate** (milestone 9): `GET .../sapi/assignGate?api_key=&gate=A21&airport=KSAN`. Gate is letters and digits,
  up to 30. Needs an active SayIntentions flight. Returns `{"assigned_gate_name":"A21"}`; errors "Unknown gate: Z99",
  "No active flight could be found."
- **Gate names SayIntentions uses (seen, for milestone 9):**
  - 2026-11-24, KLAS, 777-300ER from KSLC, in cruise: SayIntentions' status window showed the arrival gate as
    **"Terminal 3 Gate E7A"**. Its status window fills in the STAR, landing runway, runway transition and arrival gate
    as soon as its AI decides them, before top of descent; ATC only says the gate on the ground, when you're ready to
    taxi.
  - 2026-11-24, KSLC arrival: ground's "Gate Bravo Two via Alpha-Five" was in an `atc_exchange` `incoming_message`,
    so spoken gates are in the phonetic alphabet ("Bravo Two" for B2), not the short form. (`incoming_message` is the
    pilot's side, here the readback: see getCommsHistory below.)
- **The local `flightJSON` has the status window's data** (`http://localhost:43117/flightJSON`, read 2026-11-24 in
  cruise to KLAS, no key needed). The fields that matter:
  - `flight_details.current_flight`: `assigned_gate` ("Terminal 3 Gate E7A"), **`assigned_gate_lat` /
    `assigned_gate_lon`** ("36.0853653715", "-115.136728607269", as strings), `flight_plan_star` ("CHOWW4"),
    `flight_plan_arriving_runway` ("26L"), `destination_arriving_runways` ("26L,19L,19R"), `flight_destination`.
  - `flight_details.atc.route`: `star`, `filed_star`, `runway_transition` ("PRINO"), `approach_transition` ("STEWW").
  - `flight_details.atc.approach`: `type` ("ILS"), `variation` ("Z"), `runway` ("26L").
  - `flight_details.atc.altitude`: `miles_to_tod` ("32"), `minutes_to_tod` ("4"), `cruise_ft`,
    `transition_altitude_ft`. Dave: SayIntentions' TOD is always 40-80 nm earlier than the FMC's, so don't use it
    for predictions.
  - `flight_details.arrival_wx`: the destination's ATIS, METAR, TAF and active runways, like getWX.
  - Stale values: `atc.ground.on_runway` still said "34R" in cruise.
  - **The same JSON holds the pilot's `api_key` and email**: never log or store the whole thing, only pick fields.
- **No TaxiTuner access (checked 2026-11-24).** TaxiTuner is SayIntentions' airport-layout editor (taxiways, gates,
  stands, with terminal, size and assigned airline per spot since v3). Dave cloned KPDX there so XLY always gets
  D14. SAPI has no endpoint that lists an airport's gates or reads or writes airline assignments. The only gate calls
  are `assignGate` (above) and **`getParking`**: the active flight's own parking, `{"parking": {"id", "name": "Gate
  A21", "lat", "lon", "heading"}}`. `importVAData` (POST) only takes free-text prompt data for crew and dispatch. So
  BlockTime picks from MSFS's parking data and asks with `assignGate` (D-074), which is what Dave wants: no per-airport
  TaxiTuner editing.
- **Timing (for milestone 9, D-141):** SayIntentions had already chosen E7A in cruise, well before D-074's "around
  top of descent". So BlockTime waits for SayIntentions' own `assigned_gate`, uses its landing runway to pick, then
  sends `assignGate` and reads the result back from `getParking` or the flightJSON `assigned_gate`. Still to test in
  the sim: that `assignGate` replaces a gate SayIntentions already chose (Dave expects it does, since the gate
  hasn't been broadcast yet; he checks SayIntentions' status screen).
- **For milestone 9:** the gate's position should map it onto an MSFS parking spot (nearest `probe_facility` parking),
  which avoids parsing "Terminal 3 Gate E7A". Still open: whether `assignGate` takes "E7A" or needs the terminal.
- **SayIntentions' names aren't always MSFS's (checked 2026-11-24).** KLAS "Terminal 3 Gate E7A" at its
  `assigned_gate_lat/lon` is 16.6 m from MSFS's Gate E7 (name 16, number 7, suffix 0); the next spot is a plain
  "Gate 46" 20 m away. Every KLAS spot has suffix 0, so the "A" is SayIntentions' own. BlockTime sends MSFS's short
  form ("E7") and, if `assignGate` answers "Unknown gate", keeps SayIntentions' own gate (D-147). Milestone 9's sim
  test shows which happens.
- **Gate numbers come from SayIntentions' own maps (Dave, 2026-11-30).** SayIntentions draws each airport's gates in
  its TaxiTuner maps, and their numbering rarely matches the sim's. At MMUN Dave parked at SI's "Terminal 2 Gate 18",
  which is the sim's Gate 15. He's making custom TaxiTuner maps for the airports he flies to, so SI assigns the same
  few gates with the sim's numbers. Until an airport has his map, expect ARR GATE to show SI's name (the fallback when
  no sim stand matches), not the stand's.
- **The SAPI reference, read 2026-11-24:** `assignGate`'s gate is "max 30 characters, alphanumeric only" (no spaces);
  errors `{"error": "Invalid airport code: ..."}`, `{"error": "Unknown gate: Z99"}`, `{"error": "No active flight
  could be found."}`, `{"status": "UNKNOWN ERROR"}`. `getParking` answers `{"parking": {"id", "name": "Gate A21",
  "lat", "lon", "heading"}}` or `{"error": "No parking found"}`: its name has "Gate " in front, `assignGate`'s answer
  (`assigned_gate_name`) doesn't. **`getAirport`'s answer isn't documented** ("comprehensive airport information
  including weather and communication frequencies", for the airports of the current flight plan); milestone 9 got
  `[]` from it (below).
- **How BlockTime uses it (`FlightWatcher`, D-155):** polls flightJSON every 30 s from block out; once
  `assigned_gate` is set for the planned destination (its position within 5 km of it) and the destination's spots
  are loaded, it keeps SayIntentions' gate unless a preferred spot or a larger one is needed, then sends
  `assignGate` and reads `getParking` back. One `arrival_gate` event per flight. Failures before the send are quiet
  (SayIntentions may not be running).
- **Seen in milestone 9's sim test (2026-11-24, N814SX KSFO→KLAS→KSAN, 0.10.0):**
  - Before pushback at KSFO, Dave found no `assigned_gate` in flightJSON. SayIntentions fills it in only once it picks
    the arrival gate (in cruise both legs: 22:45Z, 8 min after reaching FL390; 00:21Z, 30 s after reaching FL360).
  - **`assignGate` answers without an error even when it changes nothing.** KLAS: BlockTime sent "239" (MSFS's
    "Gate 239", a stand mid-field by 08R); no error, but `getParking` still read back "E7A" and ATC kept Terminal 3
    Gate E7A. KSAN: BlockTime sent "70" (MSFS's "Parking 70", a GA ramp); SayIntentions took it and named it
    "Gate 106" (`getParking` "106"), replacing its own Terminal 2 East Gate 27. So a send counts as accepted only when
    the read-back changes.
  - **MSFS's parking data lists spots the scenery doesn't have.** KSAN's Parking 70 (32.7320, -117.1900, type 4, radius
    24 m) sits in what the KSAN scenery shows as a construction zone: no stands, obstacles on the ground. The facility
    data gives no hint of this.
  - **`getAirport` returned `[]`** for both KLAS and KSAN: no gates, no frequencies. Not useful as called.
- **getCommsHistory** (milestone 10, the ATC log for D-040): `GET .../sapi/getCommsHistory?api_key=&since_id=`.
  Returns `flight_id` and `comm_history[]` (`stamp_zulu`, `frequency`, `station_name`, `incoming_message` from the
  pilot, `outgoing_message` from ATC, English versions, audio URLs). **Current flight only**: it can't be fetched
  after the flight ends, so it has to be collected during it. Unread report: a reply can be written a few seconds
  late, so `since_id` polling may skip it (https://github.com/psyraxaus/ProsimCompanion/issues/237).
  - **Reading an entry** (checked on the 2026-11-24 KLAS → KSAN log, milestone 10's debrief):
    - `incoming_message` is the pilot's side, spoken by Dave or by SayIntentions' AI co-pilot (`copilot: 1` marks
      the co-pilot's readbacks); `outgoing_message` is the station's (`station_name`: "SoCal Approach"). One entry can
      hold both: a call and its answer.
    - Cabin crew and PA messages (`station_name` "Cabin Crew", "Co-Pilot PA", "Co-Pilot") are on `INTERCOM1`/`2`
      channels; ATC is on `COM1`/`2`. The debrief keeps `COM` only.
    - Dave's own speech arrives as recognised text and can be garbled ("Compare Reservoir Insights, StockSate").
    - An instruction can come late: "maintain 5,300" arrived while Dave was already passing 5,262 ft on the
      published descent, so a level below it isn't necessarily a bust (why ATC compliance isn't scored, D-157).
  - **The clearance is in it** (checked 2026-11-24 on the same log, D-163): Las Vegas Clearance on 118.0, "Cleared to
    San Diego via the RADYR2 departure. Then as filed. Climb via the SID. Expect FL360 one-zero minutes after
    departure. Departure on 125.9. Squawk 2546. Expect runway 8L". Ground's taxi routes are there too ("Runway 8L,
    taxi via Yellow Taxilane, Spot 1, Charlie-2, Bravo, hold short runway 1R."). Spoken text, not fields.
  - **No local copy.** Checked 2026-11-23: SayIntentions' folders on Dave's PC hold no ATC text:
    - `%LOCALAPPDATA%\SayIntentions\SI-Telemetry\logs\si_telemetry.log` is the telemetry bridge's own log;
    - the rest is the client's WebView cache and a Stream Deck log.

    So a flight's ATC log exists for BlockTime only if it was polled during the flight. Milestone 6's flights
    (KBFI–KPDX–KSFO) have none.
- Also listed: getParking, getAirport, getTFRs, getVATSIM, setFreq, importVAData (for virtual airlines).

## Frequencies (for the dashboard's "now" and "next", dashboard.md)

Read from the SAPI reference on 2026-11-26; none of it tried with Dave's keys yet. The reference now lists 17
endpoints, more than above: also `sayAs`, `getTransponder`, `setTransponder`, `acceptLastHandoff`,
`getCurrentFrequencies`, `getAirSpaceFrequencies`, `setVar` and `setPause`.

**No documented endpoint gives the frequency the pilot should be on now and the next one.** What there is:

- **`getCurrentFrequencies`**: "Get the current frequency configuration for the active flight." The response isn't
  documented. It may be exactly what the dashboard needs: a probe on Dave's next flight (call it once in each phase,
  save the answer) settles it.
- **`getAirSpaceFrequencies?lat=&lon=`** (optional `flight_rules` IFR/VFR): the frequencies serving a position,
  including SayIntentions' **handoff ladder by altitude**. Fields per frequency: `type`, `callsign`, `frequency`,
  `frequency_khz`, `min_altitude_ft`, `max_altitude_ft`, `airport`, `facility`, `distance_nm`, `sector`, `surface`,
  `secondary`; top level `airspace`, `country`, `flight_rules`, `count`. Needs an active flight, limited to 1 call a
  second per account. The position needn't be the airplane's. It leaves out handoffs that depend on the flight (the
  origin's departure, the destination's approach). Useful for "next" en route.
- **`getWX?icao=...&with_comms=1`**: each airport's published frequencies in a `comms` array, `{"type": "GROUND",
  "freq": "121.900", "callsign": "JFK Ground", "airport": "KJFK"}`. Note `freq` here, `frequency` elsewhere. No
  active flight needed. Covers clearance, ground, tower and ATIS, so the OurAirports fallback (dashboard.md) may not
  be needed.
- **`getCommsHistory`**: each transmission has `frequency`, `channel`, `station_name`, `ident`. The latest COM entry
  is the frequency in use (an inference, not a field); a handoff is spoken text ("contact SoCal Approach on
  125.15") to be parsed for "next". The departure frequency is in the clearance (D-163).
- **`getAirport`**: documented as including frequencies, but no response fields are given, and it returned `[]` for
  KLAS and KSAN in milestone 9.
- **Don't call `acceptLastHandoff` or `setFreq`**: both tune the radio. `acceptLastHandoff` (for datalink apps, on
  WILCO) answers `status`, `accepted`, `station`, `frequency`, or `reason` (`copilot_not_on_comms`, `no_handoff`,
  `in_progress`, `already_taken`, `superseded`) and `message`. `setFreq` takes `freq` (MHz), `com` (1 or 2) and
  `mode` (`active` or `standby`).
- `flightJSON`'s documented fields have no frequencies.
- **From the sim:** `COM ACTIVE FREQUENCY:1` (SimConnect) is what's tuned. The SimAPI L:vars `L:SIAI_COM1_POSITION` /
  `L:SIAI_COM2_POSITION` give the kind of station tuned (3 ground, 4 tower, 5 approach/departure, ...), not a
  frequency.

A recipe that doesn't depend on `getCurrentFrequencies`: now = COM1, checked against the latest ATC entry; next =
the last handoff not yet tuned, else the airport's published frequencies on the ground or `getAirSpaceFrequencies`
in cruise.

## setVar (R13, D-277, D-296; built in 0.22.1, untried)

The SAPI reference appears to list `setVar` with the variable `L:SIAI_SEATBELT_LIGHT` (0 off, 1 on), which plays the
cabin crew's matching announcement. That part of the page couldn't be read verbatim, and SayIntentions already
announces the seat belts on its own at times (flights A and C of 2026-11-29), so BlockTime could double it.
`tools/si-setvar.ps1` sends `GET https://apipri.sayintentions.ai/sapi/setVar?api_key=…&var=SIAI_SEATBELT_LIGHT&value=0&category=L`
with the developer key in `X-Developer-Key`, as the other calls. Nothing in the app uses it until Dave has tried it in
cruise and heard what one call does. Result: not yet tried (a call with the sim closed wasn't run either).

**Read again 2026-11-30 (for D-296).** The SAPI page's setVar section, verbatim: "Set flight simulator variables or
system parameters." `GET https://apipri.sayintentions.ai/sapi/setVar`, needs the developer key, `api_key` and an active
flight. Parameters: `var` (required, "Variable name to set"), `value` (required, "Value to assign to the variable"),
`category` (optional, "Variable category (default: "L")"). No success or error response is documented for it; the
page's common errors apply (`{"error": "No active flight could be found."}` and the key errors). The LVAR reference at
the end of the page could only be read as a summary, so these are unconfirmed:
- `L:SIAI_SEATBELT_LIGHT` is settable, 0 off, 1 on; values 50 and 100 "sent by some aircraft such as PMDG" read as 0
  and 1. When it changes in flight, the cabin crew make the matching announcement; the first value seen in a session
  sets the starting state without one.
- `L:SIAI_CABIN_ANNOUNCEMENTS_DISABLE` (1 suppresses the automated phase announcements),
  `L:SIAI_COPILOT_ANNOUNCEMENTS_DISABLE`, `L:SIAI_CREW_ATTEND` (an increment asks the cabin crew for a reply on the
  intercom 7 to 20 s later).
- SimAPI's `input_variables.txt` (what an adapter sends SI) has no seat-belt variable, and nothing says whether SI's
  own MSFS client reads the switch.

**SI announces the seat belts on its own, sometimes (Dave's logs, 2026-11-27 to 29).** "Cabin Crew" on INTERCOM2:
- 2026-11-29 KSAN–MMSD (737-800): OFF at 16:48:53 got "the captain has turned off the seatbelt sign" in the next poll
  (16:49:28); ON at 17:52:25 got nothing.
- 2026-11-29 KTPA–MMUN (777-300ER): OFF at 23:15:48 got "the captain has switched off the fasten seatbelt sign"
  (23:16:12); ON at 00:00:30 got "the seatbelt sign is now on" (00:00:42).
- 2026-11-29 KMEM–KTPA (777-300ER): ON → AUTO 20:45:59, OFF 20:46:09, nothing; back to ON 20:50:14, then the
  co-pilot's PA "We're expecting some rough air ahead" at 20:52:02 (maybe its version).
- 2026-11-27 KSFO–KSAN (BBJ2): OFF 01:19:22 and ON 01:41:06, nothing. 2026-11-28 KBFI–KPDX: AUTO all flight, ON on
  approach, nothing.

So SI reads the PMDG switch somehow (perhaps PMDG's 50/100 values), but misses some moves. Times are when BlockTime's
30 s ATC poll saw the entry, not `stamp_zulu`.

**How BlockTime uses it (D-296, 0.22.1):** the prime at block out, then ON or OFF in the air once settled 3 s; every
decision, request and answer an `si_seatbelt` line; the sim's `L:SIAI_SEATBELT_LIGHT` logged as
`si_seatbelt_lvar`.
Rules in design.md §13.6b. Result: not yet flown.
