# Host checks

The parser tests use the ArduinoJson headers from the existing firmware toolchain.
With Docker and a C++17 compiler installed, run from the project root:

```sh
mkdir -p build/host
docker run --rm --entrypoint tar meteoplaneradar-toolchain \
  -C /opt/arduino/user/libraries/ArduinoJson -cf - src | tar -xf - -C build/host
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src \
  tests/adsb_parser.cpp MeteoPlaneRadar/ADSBParser.cpp -o build/host/parser
build/host/parser
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar tests/navigation.cpp \
  MeteoPlaneRadar/Gestures.cpp MeteoPlaneRadar/RadarLayout.cpp -o build/host/navigation
build/host/navigation
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src \
  tests/aircraft_label.cpp -o build/host/aircraft_label
build/host/aircraft_label
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src \
  tests/route_label.cpp MeteoPlaneRadar/Route.cpp -o build/host/route_label
build/host/route_label
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src \
  tests/settings.cpp MeteoPlaneRadar/Settings*.cpp MeteoPlaneRadar/ScreenSchedule.cpp \
  MeteoPlaneRadar/WorldClock.cpp \
  -o build/host/settings
build/host/settings
c++ -std=c++17 -IMeteoPlaneRadar -Ibuild/host/src tests/printer.cpp \
  MeteoPlaneRadar/BambuReport.cpp -o build/host/printer
build/host/printer
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src tests/starship.cpp \
  MeteoPlaneRadar/StarshipFlight.cpp MeteoPlaneRadar/StarshipParse.cpp -o build/host/starship
build/host/starship
python3 tests/quota_bridge.py
c++ -std=c++17 -Itests/host -IMeteoPlaneRadar tests/map_cache.cpp \
  MeteoPlaneRadar/MapCache.cpp -lz -o build/host/map_cache
build/host/map_cache
c++ -std=c++17 -O2 -IMeteoPlaneRadar tests/map_projection.cpp -o build/host/map_projection
build/host/map_projection
c++ -std=c++17 -O2 -Itests/host -IMeteoPlaneRadar -Ibuild/host/src \
  tests/aircraft_map.cpp MeteoPlaneRadar/AircraftMap.cpp -o build/host/aircraft_map
build/host/aircraft_map
```

The quota bridge tests use a stand-in for the Claude CLI. The navigation tests
simulate touch samples and check selector hit areas, separators and label fit
with two through nine screens. The printer tests merge sample Bambu Lab status
reports. The Starship tests step through the recorded flights and read sample
responses from each data source. The settings tests use a typed,
in-memory Preferences store to check migration, saved order, data validation
and backup round trips. Pass a directory to `build/host/settings` to write
`config.json` and `schema.json` fixtures there for local UI testing.

The aircraft map tests simulate tile downloads and feed jobs, including style
changes while a request is pending and offline day/night transitions. The
projection tests compare coordinates against Web Mercator, and the cache
tests use simulated flash to check snapshot isolation and interrupted writes.
