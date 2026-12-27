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
  tests/settings.cpp MeteoPlaneRadar/Settings*.cpp MeteoPlaneRadar/ScreenSchedule.cpp \
  -o build/host/settings
build/host/settings
c++ -std=c++17 -IMeteoPlaneRadar -Ibuild/host/src tests/printer.cpp \
  MeteoPlaneRadar/BambuReport.cpp -o build/host/printer
build/host/printer
python3 tests/quota_bridge.py
```

The quota bridge tests use a stand-in for the Claude CLI. The navigation tests
simulate touch samples and check selector hit areas, separators and label fit
with two through eight screens. The printer tests merge sample Bambu Lab status
reports. The settings tests use a typed,
in-memory Preferences store to check migration, saved order, data validation
and backup round trips. Pass a directory to `build/host/settings` to write
`config.json` and `schema.json` fixtures there for local UI testing.
