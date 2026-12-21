FROM debian:bookworm-slim

ARG TARGETARCH
ENV ARDUINO_DIRECTORIES_DATA=/opt/arduino/data \
    ARDUINO_DIRECTORIES_DOWNLOADS=/opt/arduino/downloads \
    ARDUINO_DIRECTORIES_USER=/opt/arduino/user \
    ARDUINO_BUILD_CACHE_PATH=/tmp/arduino-cache \
    ARDUINO_NETWORK_CONNECTION_TIMEOUT=10m \
    PATH=/opt/esptool/bin:$PATH

RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates curl python3-venv xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN set -eu; \
    case "$TARGETARCH" in \
      amd64) arch=64bit ;; \
      arm64) arch=ARM64 ;; \
      *) echo "Unsupported architecture: $TARGETARCH" >&2; exit 1 ;; \
    esac; \
    curl -fsSL --retry 3 "https://downloads.arduino.cc/arduino-cli/arduino-cli_1.2.2_Linux_${arch}.tar.gz" -o /tmp/arduino-cli.tar.gz; \
    tar -xzf /tmp/arduino-cli.tar.gz -C /usr/local/bin arduino-cli; \
    rm /tmp/arduino-cli.tar.gz; \
    python3 -m venv /opt/esptool; \
    pip --disable-pip-version-check install --no-cache-dir esptool==5.3.0

# Match the hardware-verified toolchain in BUILD_AND_FLASH.md.
RUN --mount=type=cache,target=/opt/arduino/downloads set -eu; \
    index=https://espressif.github.io/arduino-esp32/package_esp32_index.json; \
    arduino-cli core update-index --additional-urls "$index"; \
    arduino-cli core install esp32:esp32@3.0.7 --additional-urls "$index"; \
    arduino-cli lib install --no-deps "GFX Library for Arduino@1.5.3" "PNGdec@1.1.6" "ArduinoJson@7.1.0"

COPY --chmod=755 tools/container-firmware.sh /usr/local/bin/firmware
WORKDIR /workspace
ENTRYPOINT ["/usr/local/bin/firmware"]
