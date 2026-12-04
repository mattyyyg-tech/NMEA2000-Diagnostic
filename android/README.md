# Android companion

Read-only, real boat data only. Preserve installed V0.18 firmware. Source of truth: instrument/marine_gateway.h and instrument/instrument.cpp at 962aa259775d7bc732633e80b0fe0cdc3ee2f91f.

Connect Android to the instrument in MASTER / TRANSMIT mode (WPA2, maximum four clients). HTTP GET http://192.168.4.1/data.json; UDP broadcast 192.168.4.255:10113 JSON at 5 Hz; raw UDP port 10112 for AIS and other PGNs. JSON protocol marine-instruments-1, null means unavailable, wind and SOG in m/s (multiply by 1.94384449 for knots), angles in degrees, depth in metres at transducer. Never substitute COG for heading. Raw frames little endian magic 0x32494d47, uint32 PGN, uint8 source/destination/priority/length, then length bytes (1–223). Sensor frames magic 0x53494d47. Bind network traffic to the boat Wi-Fi even when Android prefers cellular internet. Detect stale data and uptime resets; do not transmit CAN commands.

One responsive APK for phone, 7-inch and 10-inch screens, portrait and landscape. Reproduce release gauge geometry, retain circular roses, no simulated data mode. Verify build before sharing APK; live tests by user aboard boat. Preserve upstream license and notices: Copyright (c) 2026 Boating with the Baileys (https://github.com/Boatingwiththebaileys/Marine-Displays), PolyForm Noncommercial 1.0.0.

Status: protocol verified against pinned release source; app implementation and compilation pending.
