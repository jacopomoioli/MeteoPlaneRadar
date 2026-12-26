# MeteoPlaneRadar

A little round screen for seeing what's flying overhead, running on a Waveshare ESP32-S3 touchscreen and configurable from a browser.

- see nearby aircraft from adsb.fi or your own tar1090 receiver
- tap a plane to see what it is, where it's going and a photo when available
- check the time, the forecast and which way the rain is moving
- track the position of the ISS and its visiting spacecraft
- mirror the display in your browser and save a PNG

|![radar](media/radar.png)|![details](media/details.png)|![fullscreen](media/fullscreen.png)|![ISS](media/iss.png)|![AI Usage](media/chatgpt.png)|
|-|-|-|-|-|

These device captures predate the new label placement, flight details and map controls.

## Screens

| Screen | Content |
| --- | --- |
| Aircraft | Live positions, altitude-coloured silhouettes, airline badges and tap-to-open flight details |
| ISS | Visiting spacecraft and docking ports, with the station’s predicted position and ground track on a world map |
| Weather radar | Animated RainViewer precipitation radar |
| Clock | Time, date, ISO week, current weather and a configurable seconds ring. Optional layouts show the Sun and Moon or the next few hours of weather |
| Forecast | Current weather, two three-hour windows, a seven-day outlook, air quality and pollen where available |
| AI Usage | ChatGPT bridge or OpenCode Go usage: remaining quota, reset countdowns and banked resets (ChatGPT) |
| Settings | On-device controls and the IP address for the web UI |

## Getting started

You need a **Waveshare ESP32-S3-Touch-LCD-2.1** or **ESP32-S3-Touch-LCD-2.8C** and a USB data cable. Both have a 480 × 480 display. The firmware detects the board at boot, so the same build runs on both.

1. Build and flash the firmware from this checkout. The build guide covers Docker and native Arduino CLI, USB for first install, and Wi-Fi for subsequent updates. [Build and flash guide](BUILD_AND_FLASH.md)
2. Join the board's open **MeteoPlaneRadar** Wi-Fi network. The screen shows a QR code for it.
3. Open <http://192.168.4.1/>, choose your Wi-Fi network and connect.
4. Rejoin your usual Wi-Fi and open <http://meteoplaneradar.local/> or use the IP address on the board's Settings screen. Set your location under **Location**.

Most browser settings apply as soon as you change them. Location and enabled screens apply after a restart. Use **Restart now** when prompted or let the board restart automatically after two minutes. The web UI's **Restart** status shows why the board last rebooted, including requested restarts and firmware updates.

Under **Screens**, move screens up or down to change the launcher and cycling order. Settings stays last and never cycles. A duration of `0` inherits the global interval. Setting the global interval to `0` stops automatic cycling, including screens with their own duration.

The browser can reset sections that have firmware defaults. Before an import, it checks the file and shows the changes. Older unversioned backups are supported. Backups omit Wi-Fi passwords, the admin password and AI provider API keys but may contain coordinates and local feed URLs.

## Aircraft radar

The default feed is **adsb.fi**. To use your own receiver, open **Aircraft → Aircraft source**, select **tar1090** as the default and enter the full JSON URL your board can reach. For example, `http://192.168.1.10/tar1090/data/aircraft.json`. Swipe up or down on the radar to switch between the two feeds until the next restart. Route and photo lookups still use their own online sources.

On either feed, set **Aircraft → Radar view → Aircraft trail (minutes)** to show up to 15 minutes of recent positions behind each aircraft. Trails build as positions arrive and start fresh when you switch feeds. Set the duration to **0** to turn trails off (the default).

- Set **Aircraft source → Radar update interval (seconds)** to a fixed delay of 1–30 seconds for either feed. **0** keeps automatic timing by range (5, 10 or 15 seconds). The setting applies while the radar is visible.
- Set **Window faces (top of the radar)** to the direction you look out of the window. Enable **Window view** to draw that sector and give aircraft in it priority for nearby alerts.
- Under **Map layers**, toggle lake outlines, airports, city names and airline badges. Airport labels can use ICAO or IATA codes. Airports with runway data show their longest open runway at ranges of 25 km or less.
- Enable **Highlight military aircraft** to mark aircraft your feed identifies as military.
- All 1,425 airline logos are embedded in the firmware and available offline. Choose a white or transparent background and set the logo size from 50% to 200%. At 100%, logos are 16 × 16 pixels.
- Change the icon size, altitude colours and units, or hide the altitude legend to make more room on the map.
- **Radar label density** defaults to automatic. At 9, 16, 26 and 41 visible aircraft the radar progressively reduces map detail and ordinary callsigns. Choose Minimal, Clean, Normal or Detailed to fix the density. Watched and emergency aircraft get first choice of label space when enabled.
- Tap an aircraft for altitude, speed, type, registration and route when available. When no route is shown, details can display the full name for one of 72 common aircraft types from an on-device lookup. Tap the photo for a larger view. Routes are looked up by callsign and can be wrong.
- Turn on **Aircraft nearby** to bring up the radar or flight details automatically. You can also highlight a callsign or ICAO address and show emergency squawks.

Holding an aircraft on the radar starts following: the radar range expands as the aircraft moves away, and closing the detail panel restores your range. A watched callsign or ICAO address can be set in the web settings; the matching aircraft is highlighted on the radar. A dash means a reading is unavailable.

## Weather radar, clock and forecast

The weather radar screen uses RainViewer for animated precipitation maps. Swipe left or right to change the range. If a refresh request fails, the screen retries automatically.

Under **Weather radar**, enable **Weather radar only for storms** to show the screen in automatic cycling when nearby precipitation crosses the configured threshold. This optional filter uses CHMI within its coverage area.

The clock and forecast show wind direction where space allows. The clock also shows the ISO week number when it fits. In the Sun and Moon layout, a `+1` after a moonrise or moonset time means the event occurs on the following local day.

## ISS tracker

Select **ISS** in the browser’s **Preview** remote control or cycle to it by holding the right side of the display. The screen is enabled by default and can be turned off under **Screens**.

The station diagram shows the current visiting spacecraft at eight commonly used docking and berthing ports. Each lettered port has a card that shows its name and whether it is open or has a visiting vehicle. Docking data refreshes every 30 minutes while the screen is active.

The bottom map updates the station’s predicted position and altitude every two minutes. It uses NASA Johnson Space Center’s orbital prediction and switches to the Where the ISS at? backup feed if NASA’s data is unavailable. The map has built-in land polygons and shows the previous and upcoming ground track.

## AI Usage

The **AI Usage** screen supports **ChatGPT** and **OpenCode Go** as separate providers. Enable the screen under **Screens**, then enable one or both providers in **AI Usage**:

- **ChatGPT:** start the [Codex quota bridge](helpers/codex-quota/README.md) on your Mac and bind it to a LAN address reachable by the radar. Enter the full endpoint URL, such as `http://192.168.1.20:8765/quota`, and enable **ChatGPT**.
- **OpenCode Go:** create an API key accepted by Go, enter it under **OpenCode Go API key**, click **Save key**, and enable **OpenCode Go**. The radar calls `https://opencode.ai/inference/go/v1/usage` directly over HTTPS once a minute. The key is stored on the device, never returned by the web UI, and excluded from exports and backups. Use **Clear key** to remove it.

After enabling the screen, let the device restart if prompted, then select **AI Usage** in the **Preview** remote control or cycle to it on the display. When both providers are enabled, swipe up or down on the AI Usage screen to switch between them. Use **Display order** arrows on each provider card to choose which provider comes first. The title shows the active provider.

The outer ring shows weekly quota remaining and the inner ring shows five-hour (or rolling) quota remaining. The screen refreshes once a minute while visible and marks the last reading stale if updates fail. ChatGPT also shows a five-hour reset countdown and banked resets. OpenCode Go also shows monthly quota remaining and how many days until it resets. The same buzzer alerts apply to the five-hour/rolling window. If OpenCode Go rejects the key (HTTP 401), the screen says the API key was rejected; if the key is valid but the account has no Go coverage, such as no active Go subscription (HTTP 403), it says the key needs a Go plan.

## Controls

| Gesture | Action |
| --- | --- |
| Tap the screen dots at the top | Open the circular screen selector |
| Hold the center on an empty area | Open brightness and day/night controls |
| Swipe left or right | Change range on the aircraft or weather radar |
| Double-tap the aircraft map or the center of the weather map | Restore default range |
| Swipe up or down | Switch aircraft feeds on the aircraft radar |
| Tap or hold an aircraft | Open flight details or start following |
| Swipe left or right in flight details | Browse visible aircraft |
| Tap the photo, then tap again | Expand or close the photo |
| Tap the weather timeline | Pause or resume; swipe while paused to step through frames |
| Tap the ISS map | Expand or return to the station view |
| Tap a forecast day | Show daily temperatures, precipitation, wind and sun times |
| Tap the clock | Toggle day and night brightness |
| Hold near the left or right edge | Go to the previous or next screen |

The browser's **Preview** tab also switches screens and radar range.

## Live preview and screenshots

Open **Preview** and click **Start preview** to mirror the screen. Choose 120 × 120, 240 × 240 or 480 × 480 and set how often it refreshes. **Save PNG** grabs a fresh frame at the selected resolution.

While the preview is live, touch or click it to control the device with the same single-finger gestures as the glass: tap, double-tap, hold, and horizontal or vertical swipes. Multi-touch is ignored. The preview uses the same circular viewport as the physical display. The screen selector and playback controls are operated on the device.

## What this fork changes

This fork adapts the original project for aircraft tracking, weather and ISS monitoring.

- Removed the electricity price dial, Czech power generation mix, currency rates, crypto prices, 3D-print monitor screens and the Home Assistant data endpoint
- Removed the Czech and Slovak interface languages, making the fork English-only
- Added an ISS tracker screen with visiting spacecraft, docking ports and the predicted ground track
- Added support for your own tar1090 receiver as an aircraft source, alongside adsb.fi
- Added airline badges on the radar, and airline names, full aircraft type names and photos in flight details
- Added lake outlines, airport labels with runway bars, and optional military aircraft highlighting
- Made RainViewer the weather radar source and added wind direction, ISO week numbers and next-day Moon times
- Added toggles for the altitude legend and an aircraft icon size multiplier
- Added a live screen preview and PNG capture in the web UI
- Added a Dockerized build and flashing workflow

## Credits and licence

Forked from Petr / chiptron.cz's MeteoPlaneRadar. [Original project](https://github.com/petus/MeteoPlaneRadar) – [Support Petr](https://buymeacoffee.com/chiptroncz)

- The aircraft radar builds on MatixYo's project and Selbyl's Waveshare port. [ESP32-Plane-Radar](https://github.com/MatixYo/ESP32-Plane-Radar) – [Waveshare port](https://github.com/Selbyl/ESP32-S30Touch-LCD-2.1_Plane-Radar)
- The clock and web configuration were inspired by CooLajz's display project. The weather radar draws on mylms's work and Ondra OK1CDJ's fork. [waveshare-hodiny](https://github.com/CooLajz/waveshare-hodiny) – [ESP-MeteoRadar](https://github.com/mylms/ESP-MeteoRadar) – [OK1CDJ's fork](https://github.com/ok1cdj/MeteoPlaneRadar)
- Pájeníčko.cz contributed support for the 2.8C and the weather radar legend toggle. [Pájeníčko.cz](https://pajenicko.cz)
- Aircraft silhouettes are adapted from tar1090, with C-130 artwork by Peter Lowden. Aircraft photos come from Airport-Data. [tar1090 silhouettes](https://github.com/wiedehopf/tar1090/blob/5d59b1ba2c5e30eb23f1161940367b7767f10ad5/html/markers.js) – [Airport-Data](https://airport-data.com/api/doc/)
- Aircraft positions come from adsb.fi or your receiver. Routes come from adsb.lol with adsbdb as a fallback. Airline names come from Virtual Radar Server standing data, with 16×16 badges converted from the FlightAware PNGs in `flightaware_logos`. [adsb.fi](https://adsb.fi) – [adsb.lol](https://adsb.lol) – [adsbdb](https://www.adsbdb.com) – [VRS airline data](https://github.com/vradarserver/standing-data/tree/main/airlines/schema-01) – [Jxck-S/airline-logos](https://github.com/Jxck-S/airline-logos) – [Badge sources](MeteoPlaneRadar/AirlineData.h)
- ISS data comes from NASA with Launch Library 2 for visits and docking ports, and a backup position feed from Where the ISS at?. The world map uses Natural Earth land polygons. [NASA Spot the Station](https://www.nasa.gov/spot-the-station/) – [Launch Library 2](https://ll.thespacedevs.com/docs) – [Backup position API](https://wheretheiss.at/w/developer)
- Map data comes from Natural Earth, GeoNames and OurAirports, including airport and runway coordinates from OurAirports. [Natural Earth](https://www.naturalearthdata.com/) – [GeoNames](https://www.geonames.org/) – [OurAirports](https://ourairports.com/data/)
- Weather and forecast data come from Open-Meteo, with precipitation radar from RainViewer. The optional storm-only cycling filter uses CHMI within its coverage area. Approximate location by IP comes from ip-api.com. [Open-Meteo](https://open-meteo.com/) – [CHMI](https://opendata.chmi.cz/) – [RainViewer](https://www.rainviewer.com/) – [ip-api.com](http://ip-api.com/)

The code is MIT-licensed. Data, fonts and bundled artwork have their own terms. [Licence and data terms](LICENSE.txt) – [Upstream changelog](CHANGELOG.md)
