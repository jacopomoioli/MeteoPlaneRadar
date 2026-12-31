# MeteoPlaneRadar

A little round touchscreen for keeping track of various useful things:
- tracking nearby aircraft
- tracking the International Space Station
- checking the weather
- monitor AI usage (ChatGPT, Claude, OpenCode Go)
- following a Bambu Lab 3D print
- simple clock

<p align="center">
  <img src="media/radar.png" width="200" alt="Aircraft radar with callsigns and airline badges">
  <img src="media/iss.png" width="200" alt="ISS docking ports and ground track">
  <img src="media/opencode.png" width="200" alt="AI usage tracking (OpenCode Go)">
</p>

## Getting started

Use a **Waveshare ESP32-S3-Touch-LCD-2.1** or **ESP32-S3-Touch-LCD-2.8C** and a USB data cable. Both have a 480 × 480 display and run the same firmware.

1. [Build and flash the firmware](BUILD_AND_FLASH.md) over USB. Subsequent updates can use Wi-Fi.
2. Join the board’s **MeteoPlaneRadar** Wi-Fi network. Open <http://192.168.4.1/>, choose your Wi-Fi network and connect.
3. Rejoin your usual Wi-Fi. Open <http://meteoplaneradar.local/> or use the IP address shown in **Settings** on the device.
4. Set your location under **Location** and choose which screens to show under **Screens**. Restart when prompted.

Use **System → Export settings** to back up your configuration. Exports omit Wi-Fi passwords, the admin password, the printer access code and API keys.

## 3D-printed case

A two-colour case with a tilting stand for the **2.1** board is in [`case/`](case/README.md): a ready-to-print Bambu Studio project for the A1, plus STL files for other printers.

## Controls

- **Tap the top of the display** to open the circular selector. Tap a wedge to switch screens or the center clock to close.
- **Hold near the left or right edge** to go to the previous or next screen.
- **Hold the center on an empty area** to open brightness and day/night controls.
- **Switch the display off** with **Screen off** in those controls, or by pressing **BOOT** briefly. Touch the display or press **BOOT** again to switch it back on. Alerts do not light it, and downloads continue in the background. Do not hold **BOOT** while powering on: after about 3 seconds that erases all settings.

<p align="center">
  <img src="media/navigation_wheel.png" width="260" alt="Circular screen selector with the Aircraft screen highlighted and the clock in the center">
</p>

## Features

### Aircraft Radar

The default feed is [adsb.fi](https://adsb.fi). To use your own receiver, select **tar1090** under **Aircraft → Aircraft source** and enter its full `aircraft.json` URL, for example `http://192.168.1.10/tar1090/data/aircraft.json`. Swipe up or down on the radar to switch feeds until the next restart.

Swipe left or right on the map to change range, or double-tap it to restore the default.

Tap an aircraft to see its altitude, speed, registration, model, route and photo when available. Swipe left or right in the details to browse visible aircraft, or tap the photo to enlarge it. Hold an aircraft on the radar to follow it: the range expands as it moves away and returns to your previous setting when you close the details.

<p align="center">
  <img src="media/radar.png" width="220" alt="Aircraft radar with live positions, callsigns and airline badges">
  <img src="media/details.png" width="220" alt="Flight details showing the route, aircraft model, altitude, speed and photo">
</p>

- **Aircraft source → Radar refresh:** Set a fixed interval of 1–30 seconds, or use `0` to let the radar adjust by range.
- **Radar view:** Use **Radar detail** to control label density and **Aircraft trail** to show up to 15 minutes of recent positions.
- **Map layers and alerts:** Show airports, lake outlines, cities and airline badges. With a tar1090 source, **tar1090 range outline** (off by default) fetches `data/outline.json` next to `aircraft.json` and draws the receiver's 24-hour range outline subtly on the map. Watch a callsign or ICAO address, or enable nearby aircraft and emergency squawk alerts.
- **Aircraft labels:** In the web console under Aircraft, choose Off, Logo, Text labels or Logo + text. Mix callsign, flight number, route, registration, type, altitude and speed. Missing fields are skipped. The radar prioritizes nearby and highlighted aircraft, and hides labels that do not fit. Flight number and route enable background lookups for up to four priority or nearby callsigns at a time, starting at most one lookup every 15 seconds. Flight numbers require an IATA identifier from adsbdb. Routes use airport codes from adsbdb or adsb.lol.
- **Online map** (off by default): Get a [CARTO Basemaps API key](https://carto.com/basemaps/apikey/), enter it under **Aircraft → Map layers** on a trusted network and enable the online map. Use a key that allows direct device requests. [CARTO](https://carto.com/attributions) provides a label-free background with [OpenStreetMap](https://www.openstreetmap.org/copyright) data. Requests reveal the approximate radar area to CARTO. The current map stays visible during style changes. The built-in map is used when no matching view or key is available.
- **Map style:** Choose Dark Matter (default), Positron (light gray), or Voyager (color). Automatic follows the device’s day/night setting, using Positron by day and Dark Matter at night. This also follows manual day/night changes.
- The device caches a dark and a light snapshot per range in the `spiffs` partition if it is blank or already used for map snapshots. Positron and Voyager share the light slot. Changing location or bearing requires new snapshots. Matching snapshots work offline. The device checks the 30-day expiry once it has the time and refreshes expired views when online. Disabling the feature stops new requests and leaves snapshots in flash.

### ISS Tracker

The station diagram shows eight docking and berthing ports. Match each letter on the diagram to the list below it to see the port name and which spacecraft is there, or whether the port is **Open**. The device checks Launch Library 2 for docking updates every 30 minutes while the screen is active.

On the world map, the white dot marks the ISS, and a green ring marks your location if configured. The ground track shows up to 45 minutes behind the station in gray and 45 minutes ahead in white. The position and altitude update about every two minutes using NASA’s predicted orbit. If that orbit is unavailable, the screen uses Where the ISS at? and labels it **Backup position**.

Tap the expand button or the map itself for a larger view of the ground track. Tap the map again to return to the station diagram.

<p align="center">
  <img src="media/iss.png" width="220" alt="ISS tracker showing visiting spacecraft, docking ports and the ground track">
</p>

### Starship

Enable **Starship** under **Screens**. It shows the next Starship flight on the calendar, with a countdown once the launch has an exact time. In the web interface, the **Starship** tab can limit the screen to an ongoing launch or a defined launch date (day or better).

From an hour before liftoff the screen follows the flight on three pages; swipe left or right to change page:

- **Flight:** altitude, speed, current phase and a countdown to the next event. The ring fills up as that event approaches.
- **Engines:** which booster and ship engines are running, and the propellant left.
- **Globe:** the ship's position, its track over the last orbit and the next 26 minutes, with day and night on the ground.

Values marked **~** or **est.** are estimates: propellant is worked out from engine burn times, and the position from the track of flight 15 when no live position is published.

Tap **Past flights** to replay flights 13, 14 and 15, which are stored in the firmware. Tap to pause, swipe up or down to change speed (1x, 10x, 60x or 300x), and use **Exit** while paused to leave.

<p align="center">
  <img src="media/starship.png" width="180" alt="Next Starship flight">
  <img src="media/starship-flight.png" width="180" alt="Altitude, speed and next event during a flight">
  <img src="media/starship-engines.png" width="180" alt="Running engines and propellant">
  <img src="media/starship-globe.png" width="180" alt="Ship position and track on the globe">
</p>

### Weather Radar and Forecast

[RainViewer](https://www.rainviewer.com/) shows animated precipitation. Tap the timeline to pause or resume, and swipe it while paused to step through frames. Swipe left or right on the map to change range, or double-tap the center to restore the default. The widest range is a fixed view of Italy.

The map can show lakes, airports and city names, each with its own switch in the **Weather radar** tab. Airport codes follow the format chosen for the aircraft radar, and airports are left out of the Italy view.

Where the CHMI feed has coverage, you can have automatic rotation show the weather radar only when rain is nearby.

The separate **Forecast** screen shows a seven-day outlook, with air quality and pollen where available. Tap a forecast day for details.

<p align="center">
  <img src="media/weather_radar.png" width="220" alt="RainViewer precipitation radar centered on Bergen, Norway">
  <img src="media/weather_forecast.png" width="220" alt="Forecast screen showing near-term rain, a seven-day outlook and air quality">
</p>

### AI Usage

Enable **AI Usage** under **Screens**, then configure one or more providers in the **AI Usage** tab:

- **ChatGPT:** Run the [Codex quota bridge](helpers/codex-quota/README.md) on your Mac and enter the feed URL the board can reach, such as `http://192.168.1.20:8765/quota`.
- **Claude:** The same bridge serves your Claude plan limits when the Claude Code CLI is signed in on that Mac. Enter its `/claude` URL, such as `http://192.168.1.20:8765/claude`.
- **OpenCode Go:** Enter a Go API key and click **Save key**. The device stores the key and sends it only to `opencode.ai` over HTTPS.

Enable the providers you want to show. The outer ring shows weekly quota remaining; the inner ring shows remaining quota in the five-hour window. ChatGPT also shows banked resets; OpenCode Go shows monthly quota. If more than one is enabled, swipe up or down to switch providers. Claude has an orange title and orange rings that turn red when quota runs low.

<p align="center">
  <img src="media/opencode.png" width="180" alt="OpenCode Go quota and reset countdowns">
</p>

### Bambu Lab Printer

Enable **Printer** under **Screens**, then enter the printer's IP address and access code in the **Printer** tab. The access code is on the printer's screen: **Settings → LAN Only Mode** on A1 and A1 mini, the network settings on other models. LAN Only Mode does not need to stay on. Tick **Show only while printing** in the **Printer** tab to hide the screen unless a job is preparing, printing or paused.

The ring shows print progress: green while printing, amber when paused, red when stopped. Inside it are the time left, the estimated end time, the current layer, nozzle and bed temperatures, the loaded filament with its colour, the AMS slots, the part cooling fan and the speed mode. Printers with a chamber sensor also show its temperature.

The board connects directly to the printer over your local network (MQTT over TLS, port 8883) and only reads its status. It uses one printer at a time. The access code is stored on the device and left out of exports. The printer's certificate is not verified, so use this on a network you trust. Developed for the A1; the report format is shared by the other Bambu Lab models, but those have not been tested.

<p align="center">
  <img src="media/printer.png" width="220" alt="Printer screen showing progress, time left, layer, temperatures and filament">
</p>

### Clock

The clock shows local time, date and current weather, with a configurable seconds ring. Optional layouts show Sun and Moon times or the next few hours of weather. Up to three alternate time zones can be added under the clock.

<p align="center">
  <img src="media/clock.png" width="220" alt="Clock Screen">
</p>

### Management Web Panel

Configure Wi-Fi, display brightness, data sources and screen order from the browser. Under **Screens**, a per-screen duration of `0` uses the default interval; a default interval of `0` disables automatic rotation. **Settings** stays last and is skipped during automatic rotation.

Open **Preview → Start preview** to mirror and control the display with the same tap, hold and swipe gestures. Choose a refresh interval and a resolution of 120 × 120, 240 × 240 or 480 × 480. **Save PNG** captures a fresh frame at that resolution. The separate **Remote control** buttons can switch screens, change radar range and switch the display off or on with the preview stopped.

<p align="center">
  <a href="media/preview.png"><img src="media/preview.png" width="760" alt="Web interface showing the live aircraft radar, preview settings and remote controls"></a>
</p>

## Differences from original

This fork builds on Petr / chiptron.cz’s original clock, aircraft radar and weather display. It adds more ways to track what’s overhead and makes the display easier to control from a browser.

- **Aircraft radar:** Added local tar1090 feeds alongside adsb.fi, plus position trails, adjustable map detail, airline badges, lake outlines and airport labels with runway indicators. Flight details can show the full aircraft model, airline name and photo.
- **New screens:** Added the ISS tracker with its docking diagram and ground track, and AI Usage for ChatGPT, Claude and OpenCode Go quotas, a Bambu Lab printer monitor, and Starship flights with live data and replays.
- **Weather radar:** Made RainViewer the source for animated precipitation maps. CHMI still powers the optional rain-based screen rotation.
- **Controls and tools:** Added the circular screen selector, an interactive browser preview with PNG capture, and a [Docker build and flashing workflow](BUILD_AND_FLASH.md).
- **Removed features:** The interface is English-only. The electricity price and generation screens, exchange rates, cryptocurrency, the original 3D-print monitoring and the Home Assistant data endpoint were removed.

## Credits, licence and acknowledgments

Forked from [Petr / chiptron.cz’s MeteoPlaneRadar](https://github.com/petus/MeteoPlaneRadar) ([support Petr](https://buymeacoffee.com/chiptroncz)). Built on work by [MatixYo](https://github.com/MatixYo/ESP32-Plane-Radar), [Selbyl](https://github.com/Selbyl/ESP32-S30Touch-LCD-2.1_Plane-Radar), [CooLajz](https://github.com/CooLajz/waveshare-hodiny), [mylms](https://github.com/mylms/ESP-MeteoRadar), [OK1CDJ](https://github.com/ok1cdj/MeteoPlaneRadar) and [Pájeníčko.cz](https://pajenicko.cz).

- ISS data: [NASA](https://www.nasa.gov/spot-the-station/), [Launch Library 2](https://ll.thespacedevs.com/docs) and [Where the ISS at?](https://wheretheiss.at/w/developer). 
- Starship data: [StarDash](https://stardash.live) (live telemetry and the recorded flights; ask StarDash for permission before redistributing them), [SpaceX](https://www.spacex.com/) and Launch Library 2. The globe uses [Natural Earth](https://www.naturalearthdata.com/). This project is not affiliated with SpaceX. 
- Aircraft photos: [Airport-Data](https://airport-data.com/api/doc/). Aircraft silhouettes: [tar1090](https://github.com/wiedehopf/tar1090), with C-130 artwork by Peter Lowden.

[MIT licence and data credits](LICENSE.txt) - [Airline badge sources](MeteoPlaneRadar/AirlineData.h)

Thanks to [@marcoilla](https://github.com/marcoilla) for contributing and for the awesome gift.
