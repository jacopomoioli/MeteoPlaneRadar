# Build and flash MeteoPlaneRadar

Run these commands from the repository root. They target the Waveshare ESP32-S3-Touch-LCD-2.1 and ESP32-S3-Touch-LCD-2.8C, which run the same firmware.

The browser interface lives in `web/`. After editing it, run `python3 tools/pack_web.py`
and include the regenerated `WebPage.h` and `WebUpdatePage.h` in the same change.
The headers are checked in so Arduino IDE and native builds work without a web toolchain.
The Docker build checks that the embedded pages match their sources.

## Docker

Build the toolchain image once, then compile the current checkout. The first image build downloads about 1 GB of tools. The binary and USB boot files are written to `build/docker/`.

```sh
docker build -t meteoplaneradar-toolchain .
mkdir -p build/docker
docker run --rm --user "$(id -u):$(id -g)" \
  -v "$PWD:/workspace:ro" -v "$PWD/build/docker:/out" \
  meteoplaneradar-toolchain build
```

### Flash over Wi-Fi

Works from Docker Desktop on macOS and from Linux with a board already running MeteoPlaneRadar. Use the IP address shown on the board's Settings screen. Use your trusted local network for the HTTP upload.

```sh
BOARD_IP=192.168.1.50  # Replace with the board's IP address.
docker run --rm -v "$PWD/build/docker:/out:ro" \
  meteoplaneradar-toolchain flash-ota "$BOARD_IP"
```

If the board has an admin password, change `--rm` to `--rm -it` and add `--auth` after `"$BOARD_IP"`. The command prompts for the password. The board restarts after accepting the update.

### Flash over USB on Linux

Use this for a first install or recovery with Docker Engine on Linux. Replace `/dev/ttyACM0` with the board's serial device. This uploads the bootloader, partition table, and application and selects `app0`.

```sh
PORT=/dev/ttyACM0
docker run --rm --device "$PORT:/dev/esp32" \
  -v "$PWD/build/docker:/out:ro" \
  meteoplaneradar-toolchain flash-usb /dev/esp32
```

For USB recovery on macOS, use the native USB steps below. To reuse a Docker build, set `BUILD_DIR="$PWD/build/docker"` and the `FQBN` shown below. [Docker Desktop USB device support](https://docs.docker.com/desktop/troubleshoot-and-support/faqs/general/#can-i-pass-through-a-usb-device-to-a-container)

## Native build

Install [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/) and [esptool v5](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/installation.html).

Install the ESP32 core and libraries once. These versions match the Docker toolchain and the [sketch profile](MeteoPlaneRadar/sketch.yaml).

```sh
ESP32_INDEX=https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index --additional-urls "$ESP32_INDEX"
arduino-cli core install esp32:esp32@3.0.7 --additional-urls "$ESP32_INDEX"
arduino-cli lib update-index
arduino-cli lib install "GFX Library for Arduino@1.5.3" "PNGdec@1.1.6" "ArduinoJson@7.1.0"
```

```sh
python3 tools/pack_web.py --check
FQBN='esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,CDCOnBoot=cdc,FlashMode=qio'
BUILD_DIR="${TMPDIR:-/tmp}/meteoplaneradar-build"
arduino-cli compile --fqbn "$FQBN" --build-path "$BUILD_DIR" \
  --build-property 'compiler.cpp.extra_flags=-MMD -c -DESP_INTR_CPU_AFFINITY_AUTO=INTR_CPU_ID_AUTO' \
  MeteoPlaneRadar
```

To let Arduino CLI resolve the pinned dependencies through the sketch profile, use `--profile default` in place of `--fqbn "$FQBN"` in the compile command. Keep the compatibility flag for the pinned ESP32 core.

## Native USB flash

Connect a USB data cable to the board's **USB** port. Run `arduino-cli board list` and set `PORT` to the port shown for your board.

```sh
PORT=/dev/cu.usbmodem1101  # Replace with the port shown on your computer.
```

**Update an existing USB installation in `app0`.** This writes the application at `0x10000` and preserves saved settings.

```sh
esptool --chip esp32s3 --port "$PORT" --baud 921600 \
  --before default-reset --after watchdog-reset write-flash \
  --flash-mode keep --flash-freq keep --flash-size keep \
  0x10000 "$BUILD_DIR/MeteoPlaneRadar.ino.bin"
```

**Install on a new board or replace a different firmware layout.** Use Arduino CLI to upload the bootloader, partition table, and application together.

```sh
arduino-cli upload --fqbn "$FQBN" --port "$PORT" --input-dir "$BUILD_DIR" MeteoPlaneRadar
```

If the port is missing or the tool cannot connect, hold **BOOT**, press and release **RESET**, then release **BOOT**. Check the port again and retry. After the upload, press **RESET** or power-cycle the board if it stays in download mode. [Waveshare flashing guide](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2.1/Firmware-Flashing)
