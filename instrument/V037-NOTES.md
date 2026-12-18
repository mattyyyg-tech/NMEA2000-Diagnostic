# Marine Instruments V0.37 — heading priority

- Retains V0.36 weather, timezone, calibration presets, and broadcast controls.
- A valid local or network heading stays visible when a waypoint uses a different heading reference. A waypoint is plotted on a rotating compass only if its reference is known and convertible; otherwise its raw bearing is labelled separately. Unaligned local IMU preview remains explicitly uncalibrated and is not a navigation or transmission source.
- No actual heading: retain north-up fallback; no estimated magnetic variation. Held data warnings on compass identify the relevant source and suppress VMG guidance when heading or variation is held or waypoint references disagree.
- Regression tests cover local and network headings, a true west waypoint, magnetic/true mismatches, known variation, unaligned local preview, and no-heading fallback. Hardware bench test required before using this experimental release for navigation.

- Local C++11 heading/waypoint regression suite passed; trigger full ESP32 build and all CI tests.
