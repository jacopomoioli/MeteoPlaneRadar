# MeteoPlaneRadar

A little round screen for seeing what's flying overhead, running on a Waveshare ESP32-S3 touchscreen and configurable from browser.

- see nearby aircraft from adsb.fi or your own tar1090 receiver
- tap a plane to see what it is, where it's going and a photo when available
- check the time, the forecast and which way the rain is moving
- track the position of the ISS and its visiting spacecrafts
- mirror the display in your browser and save a PNG

|![radar](media/radar.png)|![details](media/details.png)|![fullscreen](media/fullscreen.png)|![ISS](media/iss.png)
|-|-|-|-|

## Screens

| Screen | Content |
| --- | --- |
| Aircraft | Live positions, altitude-coloured aircraft silhouettes, airline badges and tap-to-open flight details |
| ISS | Visiting spacecraft and docking ports, with the station’s predicted position and ground track on a world map |
| Weather radar | Animated rain radar from CHMI or CHMI masked for Czechia, or RainViewer for wider coverage |
| Clock | Time, date, current weather and a configurable seconds ring. Optional layouts show the Sun and Moon or the next few hours of weather |
| Forecast | Current weather, two three-hour windows, a seven-day outlook, air quality and pollen where available |
| Settings | On-device controls and the IP address for the web UI |

## Getting started

You need a **Waveshare ESP32-S3-Touch-LCD-2.1** or **ESP32-S3-Touch-LCD-2.8C** and a USB data cable. Both have a 480 × 480 display. The firmware detects the board at boot, so the same build runs on both.

1. Build and flash the firmware from this checkout. The build guide covers Docker and native Arduino CLI, USB for first install, and Wi-Fi for subsequent updates. [Build and flash guide](BUILD_AND_FLASH.md)
2. Join the board's open **MeteoPlaneRadar** Wi-Fi network. The screen shows a QR code for it.
3. Open <http://192.168.4.1/>, choose your Wi-Fi network and connect.
4. Rejoin your usual Wi-Fi and open <http://meteoplaneradar.local/> or use the IP address on the board's Settings screen. Set your location under **Location**.

Most browser settings apply as soon as you change them. Location, enabled screens and the weather radar source apply after a restart. Use **Restart now** when prompted or let the board restart automatically after two minutes.

## Aircraft radar

The default feed is **adsb.fi**. To use your own receiver, open **Aircraft → Aircraft source**, select **tar1090** as the default and enter the full JSON URL your board can reach. For example, `http://192.168.1.10/tar1090/data/aircraft.json`. Swipe up or down on the radar to switch between the two feeds until the next restart. Route and photo lookups still use their own online sources.

On either feed, set **Aircraft → Radar view → Aircraft trail (minutes)** to show up to 15 minutes of recent positions behind each aircraft. Trails build as positions arrive and start fresh when you switch feeds. Set the duration to **0** to turn trails off (the default).

- Set **Aircraft source → Radar update interval (seconds)** to a fixed delay of 1–30 seconds for either feed. **0** keeps automatic timing by range (5, 10 or 15 seconds). The setting applies while the radar is visible.
- Set **Window faces (top of the radar)** to the direction you look out of the window. Enable **Window view** to draw that sector and give aircraft in it priority for nearby alerts.
- Under **Map layers**, toggle lake outlines, airports, city names and airline badges. Airport labels can use ICAO or IATA codes. Choose a white or transparent logo background and set the logo size from 50% to 200%. All 1,425 airline logos are embedded in the firmware and available offline.
- Change the icon size, altitude colours and units, or hide the altitude legend to make more room on the map.
- Tap an aircraft for altitude, speed, type, registration and route when available. Tap the photo for a larger view. Routes are looked up by callsign and can be wrong.
- Turn on **Aircraft nearby** to bring up the radar or flight details automatically. You can also highlight a callsign or ICAO address and show emergency squawks.

## ISS tracker

Select **ISS** from the browser’s **Control** tab or cycle to it by holding the right side of the display. The screen is enabled by default and can be turned off under **Screens**.

The station diagram shows the current visiting spacecraft at eight commonly used docking and berthing ports. Each lettered port has a card that shows its name and whether it is open or has a visiting vehicle. Docking data refreshes every 30 minutes while the screen is active.

The bottom map updates the station’s predicted position and altitude every two minutes. It uses NASA Johnson Space Center’s orbital prediction and switches to the Where the ISS at? backup feed if NASA’s data is unavailable. The map has built-in land polygons and shows the previous and upcoming ground track.

## Controls

| Gesture | Action |
| --- | --- |
| Swipe left or right | Change range on the aircraft or weather radar |
| Swipe up or down | Switch aircraft feeds on the aircraft radar |
| Tap on the aircraft radar | Open flight details |
| Tap the clock | Toggle day and night brightness |
| Hold the left or right half | Go to the previous or next screen |

The browser's **Control** tab also switches screens and radar range.

## Live preview and screenshots

Open **Preview** and click **Start preview** to mirror the screen. Choose 120 × 120, 240 × 240 or 480 × 480 and set how often it refreshes. **Save PNG** grabs a fresh frame at the selected resolution.

![preview](media/preview.png)

## What this fork changes

This fork started from the original project and reworked it into a leaner version, adding features I care about and completely removing the one I find useless:

- Removed the electricity price dial, Czech power generation mix, currency rates, crypto prices, 3D-print monitor screens and the Home Assistant data endpoint
- Removed the Czech and Slovak interface languages, making the fork english-only
- Added an ISS tracker screen with visiting spacecraft, docking ports and the predicted ground track
- Added support for your own tar1090 receiver as an aircraft source, alongside adsb.fi
- Added airline names and logos on the radar, and aircraft photos in the flight details
- Added map layers for lake outlines and airports with ICAO or IATA codes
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
- Map data comes from Natural Earth, GeoNames and OurAirports. [Natural Earth](https://www.naturalearthdata.com/) – [GeoNames](https://www.geonames.org/) – [OurAirports](https://ourairports.com/data/)
- Weather and forecast data come from Open-Meteo, with precipitation radar from CHMI and RainViewer. Approximate location by IP comes from ip-api.com. [Open-Meteo](https://open-meteo.com/) – [CHMI](https://opendata.chmi.cz/) – [RainViewer](https://www.rainviewer.com/) – [ip-api.com](http://ip-api.com/)

The code is MIT-licensed. Data, fonts and bundled artwork have their own terms. [Licence and data terms](LICENSE.txt) – [Upstream changelog](CHANGELOG.md)
