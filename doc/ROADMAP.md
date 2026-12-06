# Roadmap

What is open, roughly by priority. What already works is described in the
[overview](index.md); this page says how well it has been tested and what comes next.
Help is welcome, especially where marked.

## Where things stand

| Area | State |
|---|---|
| Sensors, main screen, logging, web interface | in regular use |
| Navigation from OsmAnd | ridden |
| GPX route navigation and climb screen | ridden once (2026-10-04). After that ride the elevation profile was changed to a rolling window and the climb screen reworked; that version is only tested with the host test, not on the device |
| Ride states and statistics | ridden once (2026-10-04, [cheat sheet](RIDE-TEST-CHEATSHEET.md)). Fixed since: without a cadence sensor the whole ride counted as coasting |
| Log sessions, clock from GPS | ridden once. Fixed since: a wrong GPS time moved the clock by hours; a session now also ends when the ride is ended. Both fixes are untested on the device |
| [Road quality](ROADQUALITY.md) and manual road labels | two rides; the thresholds are still the first guesses |
| WiFi setup on the device, hotspot ([doc](WIFI.md)) | tested on the device; choosing the network by signal strength is new and untested |
| Settings pages, BLE device page, log service | working |
| Log upload from the bike computer (push to Nextcloud, [doc](LOGSERVICE.md#uploading-from-the-bike-computer-push)) | new: uploads from the device to a real Nextcloud (about 15 s per file) and the service collects them (2026-12-01, 109 files). [Push and pull together](LOGSERVICE.md#push-and-pull-together) (no file transferred twice): in the service since 2026-12-01, the report checked against the device; marking a file new to the device and a push waiting for a pull with new files not seen yet |
| Planned and regular routes in the log service, offered to TrailBridge ([doc](LOGSERVICE.md#planned-and-regular-routes)) | new: service side with tests, checked against the BRouter test files; the app side (TrailBridge: address setting, polling every 15 min, loading) is built and tested on the JVM, not yet on the phone |
| Map of visited tiles and heatmap in the log service, overlays in BRouter-Web ([doc](LOGSERVICE.md#map-visited-tiles-and-heatmap)) | in use since 2026-11-22: Komoot import run once against the real account (manual button only), phone trips corrected by hand (see known bugs); faster heatmap and zoom-tile layer live since 2026-11-22, seen in BRouter-Web in a headless browser, not tried on a phone; period filter live since 2026-11-22, tested in a headless browser (also phone size), not on a real phone; switchable tile colour (cluster or kilometres per tile) live since 2026-11-22, tested the same way; next squares (tiles missing for the next three sizes above the max square, layers "Quadrat +N") written 2026-12-06, tested on a copy of the real data and in a headless browser, not yet in the running service |
| [Route overview](ROUTE.md) (destination, waypoints, climbs of the GPX route) | new, not run on the device: host test, simulator build and a host rendering of the screen exist; the long read of the 512-byte frame over a real BLE link is untried |
| Height calibration ([doc](HEIGHT.md)) | presets, manual entry and web page tested on the device; the GPS button shows the phone's GPS height; calibrating with it has not been tried yet |
| Progress display during a firmware update (fill level rising from the bottom) | shown on the device; the picture still shifts and drops out while the flash is written, a property of the hardware ([pitfalls](PITFALLS.md)) |
| Forumslader variant | builds, rarely tested; its screen is the last one from the old SquareLine UI |
| SD logging after a write error (fixed DMA buffer, reopen, red icon, [pitfalls](PITFALLS.md#sd-card-one-failed-write-kills-an-open-file-for-good)) | new (2026-12-06) after a ride without data log: DMA buffer and reopen (`sim sdfail`) tested on the device; the red icon for a lasting fault only with the build, not provoked; not ridden yet |
| GPS speed when the wheel sensor drops out (orange number) | new (2026-12-06): host test, on the device with the simulator build (`sim gps`: switch over, distance at GPS speed, back to the wheel without counting twice, GPS lost); not ridden with real GPS yet |

## Known bugs

Open, to be fixed.

- **Crash when setting off with the home WiFi** (2026-10-24): WiFi still connected and four BLE
  peers connecting at once -- after that nothing more reached the SD card (last `MEM` line:
  12.5 KB internal free, DMA 4.9 KB), a panic about 12 minutes later. The SD part is explained
  and fixed since 2026-12-06 (the same happened on that ride: SD write errors for lack of DMA
  memory, which FatFS keeps per file, see [pitfalls](PITFALLS.md#sd-card-one-failed-write-kills-an-open-file-for-good)).
  Still open: the panic (out of memory?). Proposal: keep the write error counters across a reset
  (RTC RAM or NVS).
- **A climb's category can drop again in the rolling profile**: it is computed from the steep
  core inside the current window, so it can sink once the rider is past the core. It should
  be held per climb (id).
- **The map's phone filter misjudges trips** (`Tools/bikelog/tripmode.py`): on the first import it
  dropped 16 cycling trips or parts (descents over 55 km/h for a minute, climbs under 10 km/h,
  a change from train or walking to bike within one recording) and kept 5 drives in the camper;
  corrected by hand. It needs the gradient, judging by segment and time-weighted percentiles.
  Uploading the same recording again brings deleted trips back (only Komoot tours stay deleted).

## Next: usable on the road

Once the device is in its case there is no USB and usually no WiFi, so everything a
ride needs must work on the display. Details: [usability backlog](USABILITY-TODO.md).

- Road labels that can be hit on a rough road, and a rule for mis-taps.
- Detect "bike upright" (lift) and "bike on the car" and leave them out of the ride.
- Average speed and the other statistics on the display. They are computed and shown
  in the web interface; the main screen has no widget for them.
- Remaining distance and time to the destination on the navigation screen itself (they are
  on the [route overview](ROUTE.md) screen now, one swipe to the left).
- Configuration on the device (wheel circumference, sensor pairing) -- today only in
  the web interface.
- BLE sensor battery levels on the display (they are read already).

## Planned features

Not designed yet.

- **Several bikes per bike computer** (the log service already knows bikes and which bike
  computer rides on which bike, see [log service](LOGSERVICE.md#bikes)): one bike computer
  moved between bikes, the bike recognised by its sensors (cadence/speed sensor address),
  with statistics, odometer and settings (wheel circumference, accelerometer calibration)
  per bike on the device.
- **Service intervals**: a page that remembers when chain oil, chain, sprockets,
  derailleur and tyres were last serviced, and shows the distance ridden since.
  Builds on the per-bike odometer.
- **Route overview, the rest** ([done so far](ROUTE.md)): the height still to climb in a
  climb that has begun (needs a protocol extension, see the TrailBridge roadmap); a way to
  the screen from the main screen (today only a swipe to the left on the navigation screen);
  and a pop-up shortly before a waypoint, as the navigation screen does before a turn.
- **Direction back to the route**: off the route TrailBridge sends only the distance
  to it. Wanted: the bearing as well, shown as an arrow. Needs a protocol extension.
- **Pairing with the phone**: TrailBridge's BLE services can be read without pairing
  or encryption, so any BLE device in range can connect and read the position. With
  bonding the link would be encrypted, and the bike computer could recognise its phone
  despite the changing address (see the known limitations below). Needs changes in
  the app and in the firmware.
- **Backup and restore** of odometer, statistics and settings over the web interface.
  They live only in the device's flash and are lost when it is erased.
- **Touch lock** against ghost touches from rain drops.
- **Map, the rest** ([done so far](LOGSERVICE.md#map-visited-tiles-and-heatmap)): a heat
  overlay that suits the CARTO dark base map; the max cluster is the largest connected group of
  cluster tiles, not a neighbour count, so on the zoom-tile grids 7-9 equal one-tile groups and
  which one is marked dark is arbitrary (options offered 2026-11-22, not decided); "In BRouter
  bearbeiten" on a route's page still uses the saved LAN `planner_url`, also through the SSH
  tunnel ("In BRouter planen" on `/map` already switches to `brouter.localhost`).
- **FIT export** in the log service, next to GPX.
- **Evaluating the logs further** in the log service (builds on the session report and
  the training pages and the ride in words from the local LLM): training suggestions for
  the target events and a weekly review from the local LLM, fed only with the JSON of report
  and training; road
  quality matched onto OSM ways (map matching) and a JOSM file with `smoothness`/`surface`
  suggestions to check by hand.

## TrailBridge app

The Android app has its own roadmap (in German):
[TrailBridge ROADMAP.md](https://github.com/euphi/TrailBridge/blob/main/ROADMAP.md).
It lists the app's side of the features on this page and what concerns only the app
(English translation, time lapse for the simulated ride, reports to OsmAnd).

## Later

- Power on the main screen: the widget exists, there is no data source (BLE cycling
  power service or an estimate). The binary log has no free field for it either.
- Distance ring on the main screen (the speed ring's mechanism is reusable).
- Charts on the device; the old chart screen is gone and will be designed anew.
- A road-quality screen with more than the coloured line, and tuning the thresholds
  on recorded rides.
- Forumslader screen in the Rim & Ridge design; Forumslader distance in the statistics.
- Route line on the display: the course of a GPX route around the current position,
  to see turns coming and to find the way back. Needs a new BLE service for the
  geometry.
- Back channel from the bike computer to TrailBridge (there is no writable
  characteristic today): buttons on the device for the app, ride data to the phone,
  WiFi settings from the phone.
- Binary log replay on the device (only the Forumslader text log can be replayed).
- New case for the Canyon CP0007 gravel cockpit -- parametric model in [`cad/`](https://github.com/euphi/TRGB-BikeComputer/tree/main/cad),
  measurements from photos still to be checked with a caliper.
- Case for the Forumslader build on the Diamant Nhoma (oval display, ESP32 gateway, sits on
  stem and drop bar): first draft in [`cad/fl/`](https://github.com/euphi/TRGB-BikeComputer/tree/main/cad/fl),
  nothing printed yet, open measurements are listed in its `FL_GEHAEUSE.md`.

Low priority:

- Reminder to eat and drink, by time or distance.
- Radar (Garmin Varia over BLE).
- Making the remaining battery runtime **dependable**. It is shown: a tap on the battery or the
  WLAN icon of the main screen opens the WLAN page, which carries the percentage and the
  estimated time left. The icon itself only changes colour (green from 80%, orange, red below
  20%, a bolt while charging) -- 14x8 px of fill is too little for a bar. The estimate comes
  from `src/BatteryGauge.*`: it counts the runtime and lets the measured discharge curve
  correct it (data in
  [`battery-discharge-20261013.csv`](https://github.com/euphi/TRGB-BikeComputer/blob/main/Tools/TestData/battery-discharge-20261013.csv)
  and
  [`battery-discharge-20261016.csv`](https://github.com/euphi/TRGB-BikeComputer/blob/main/Tools/TestData/battery-discharge-20261016.csv),
  host test `test/native_batterygauge/`). Two things are missing before the time really holds
  up: the runtime constant comes from two lab runs (display on, no sensors, room temperature), and
  there is no temperature compensation -- cold shortens the runtime and depresses the voltage at
  the same time. The BME280 for that is already on the board, but it mostly measures the
  display's heat: in the closed case while charging a few kelvin above ambient, on a ride in the
  airstream close to it. The offset has to be found per situation (speed serves as a measure of
  the airflow). Tuning from real rides means
  checking `Config::fullRuntimeMin` against the logged remaining minutes.
- Real sensor values passed on by TrailBridge (e.g. a heart-rate strap paired with the
  phone). The protocol tags are reserved; the bike computer pairs its sensors itself,
  so the benefit is small.

On the back burner:

- Several riders: rider data, goals and training per person in the log service, rides
  assigned by bike computer or bike.
- Elevation profile and route line during OsmAnd navigation (today only with a GPX
  route). OsmAnd's AIDL interface provides neither the route geometry nor altitudes,
  so this needs an extension in OsmAnd itself.
- Starting TrailBridge automatically when the phone boots. Not needed at the moment.

## Help wanted

- Better / more 3D-printable mounts, also for other handlebars.
- Animations on the display (driving state, heart rate).
- More use of the logged road quality, e.g. surface maps / heatmaps from many rides.

## Known limitations

- The bike computer connects to the first TrailBridge instance it finds. Android
  rotates its BLE address, so the phone cannot be locked like the sensors. Pairing
  would solve this, see the planned features.
- A log session ends with a restart or when the ride is ended on the device. A break
  with the device switched off therefore splits a ride into two sessions.
- Climbs longer than 5 km come in a coarser raster, see [climbs](CLIMB.md).
