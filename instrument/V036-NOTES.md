# V0.36 lunar weather and calibration presets
- Includes V0.35 waypoint restoration, GPS sunrise/sunset, default Melbourne time and saved time-zone setup. Adds an approximate geocentric Moon phase, illuminated fraction and Southern Hemisphere schematic to the weather page using the GPS clock. No internet or location-specific lunar table needed. No Moon times are predicted.
- New/factory calibration defaults: keel depth correction −1.4 m, local air-temperature correction −10°C (local master broadcast uses corrected temperature; receivers do not apply a second correction). Previously saved offsets remain authoritative. Verify depth against actual transducer-to-keel geometry, and air temperature against a reference thermometer.
- Experimental: hardware testing required before navigation use. Lunar and solar calculations are approximate, based on a sea-level horizon and low-order astronomy formulae.

- Host tests passed against Melbourne December 2026 solar events and lunar new/full/first-quarter dates; illustrative preview calculates 05:53 sunrise, 20:40 sunset, waxing gibbous Moon (~61% illuminated).
