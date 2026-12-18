# V0.35 experimental waypoint fix
- Separate valid waypoint bearing and coordinates, hold for up to 120 seconds; incompletely populated messages no longer erase the last good bearing. Retain a route from its source only and invalidate it on a changed destination or that source's explicit termination. Display only; raw navigation gateway and safety feeds are not buffered.
- Select a same-reference heading for waypoint plotting, otherwise show the correctly labelled north-up rose rather than inventing magnetic variation or using unaligned local heading. The waypoint is always yellow, drawn after other canvas elements, with amber outline and HELD text for buffered data. VMG guidance remains suppressed while held or heading is unavailable.
- V0.34 setup and other buffering retained; physical testing remains required.

- Weather screen now includes approximate sunrise and sunset calculated offline from NMEA GPS position/date, using Melbourne time (UTC+10 standard, UTC+11 daylight saving) based on the GPS date; chartplotter timezone offsets are ignored. No prediction without valid position/date; standard apparent sea-level horizon.

- Melbourne daylight-saving transition rules tested at the exact first-Sunday transition in April and October. Sunrise/set use the offset for the day's solar events.

- Master setup has a saved Time Zone panel: default UTC+10 with Victorian DST enabled; choose any fixed UTC offset from -12:00 to +14:00 in 15-minute increments. Reset to Melbourne restores factory settings.
