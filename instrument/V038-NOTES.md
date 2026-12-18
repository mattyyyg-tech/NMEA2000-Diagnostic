# Marine Instruments V0.38
- Aligned local IMU may drive the estimated best-course/VMG arrows when heading, wind, and waypoint reference are fresh and valid; unaligned and held heading remains ineligible. No automatic steering output.
- Four-quadrant heading uses the same source selection as the compass rose. Factory mount +Y up, +X starboard; valid saved orientation and alignment preserved.
- Retain real sample freshness through isolated IMU read failures, report max poll gap, magnetic sample age and I2C errors. Steady recovery warnings and separate depth/SOG status; competing invalid or alternate depth talkers cannot displace a fresh selected source. Do not treat held readings as fresh or bridge depth-history gaps.
- Receive heel/roll from NMEA PGN 127257 when there is no live local heel. Continue sending local (not received) attitude with transmit switch enabled; diagnostic TX counts. Corrected magnetic heading broadcast maintained.
- Existing weather, calibration offsets and waypoint behavior retained. SD preset backup deferred at user request. Bench-test before navigation use.

- Local host regression tests passed; trigger full firmware CI.
