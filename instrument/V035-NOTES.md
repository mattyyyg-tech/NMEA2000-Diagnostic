# V0.35 experimental waypoint fix
- Separate valid waypoint bearing and coordinates, hold for up to 120 seconds; incompletely populated messages no longer erase the last good bearing. Retain a route from its source only and invalidate it on a changed destination or that source's explicit termination. Display only; raw navigation gateway and safety feeds are not buffered.
- Select a same-reference heading for waypoint plotting, otherwise show the correctly labelled north-up rose rather than inventing magnetic variation or using unaligned local heading. The waypoint is always yellow, drawn after other canvas elements, with amber outline and HELD text for buffered data. VMG guidance remains suppressed while held or heading is unavailable.
- V0.34 setup and other buffering retained; physical testing remains required.

- Weather screen now includes approximate sunrise and sunset calculated offline from NMEA GPS position/date, using chartplotter local offset (PGN 129033) when available, otherwise clearly labelled UTC. No prediction without valid position/date; standard apparent sea-level horizon.

- Host regression tests passed for partial/invalid waypoint packets, source-specific cancellation, changed destination, expiry, heading reference fallback, GPS clock, Melbourne summer times, UTC day boundaries, and polar no-event cases.
