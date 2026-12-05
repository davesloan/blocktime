# NOAA Aviation Weather Center API (TAF and METAR)

For background flights' weather (`docs/rotations.md`, D-334). Checked by hand on 2026-12-04; nothing built yet.

- **Free, no key, no account.** `https://aviationweather.gov/api/data/...`. Send a plain User-Agent (no personal
  details).
- **Forecasts (TAF):** `https://aviationweather.gov/api/data/taf?ids=KSLC&format=raw` (or `format=json`). Worldwide:
  EIDW (Dublin) answered too. A TAF covers 24–30 hours, is reissued about every 6 hours, and exists only at airports
  with scheduled service (every airport Dave has flown has one).
- **Observations (METAR):** `https://aviationweather.gov/api/data/metar?ids=KSLC&format=raw&hours=72`. 72 hours
  returned 73 reports for KSLC (hourly plus specials), so catch-up can read what actually happened at least 3 days
  back. How far `hours` goes beyond that wasn't tried.
- A KSLC TAF as it came back:

  ```
  TAF KSLC 042049Z 0421/0524 17010KT P6SM -SHRA SCT030 BKN070 OVC100
    PROB30 0503/0509 -SHRASN SCT015 BKN025
    FM050900 20007KT 5SM BR BKN015
    FM051300 28007KT 5SM -SHSN FEW010 BKN015
    PROB30 0515/0521 2SM -SN
  ```

- Other free sources seen, not used: CheckWX and AVWX (free tiers with a key, decoded JSON); Open-Meteo (keyless
  hourly forecasts for any latitude and longitude, not in aviation format).
