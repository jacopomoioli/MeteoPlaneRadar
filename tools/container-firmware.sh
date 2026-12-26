#!/bin/sh
set -eu

fqbn='esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,CDCOnBoot=cdc,FlashMode=qio'
image=MeteoPlaneRadar.ino
output=/out
boot_app0=/opt/arduino/data/packages/esp32/hardware/esp32/3.0.7/tools/partitions/boot_app0.bin

fail() {
    echo "$*" >&2
    exit 1
}

require_artifact() {
    [ -s "$output/$1" ] || fail "Missing $output/$1. Run the container's build command first."
}

usage() {
    cat <<'EOF'
firmware build                        Compile /workspace/MeteoPlaneRadar into /out
firmware flash-ota HOST[:PORT] [--auth] Upload over Wi-Fi using the device's update page
firmware flash-usb DEVICE              Install over USB in the Linux container
EOF
}

case "${1:-help}" in
    build)
        [ "$#" -eq 1 ] || fail 'Usage: firmware build'
        [ -d /workspace/MeteoPlaneRadar ] || fail 'Mount the project at /workspace.'
        [ -d "$output" ] && [ -w "$output" ] || fail 'Mount a writable output directory at /out.'
        python3 /workspace/tools/pack_web.py --check || fail 'Run python3 tools/pack_web.py to refresh the embedded pages.'
        build_dir=$(mktemp -d)
        trap 'rm -rf "$build_dir"' EXIT
        export ARDUINO_DIRECTORIES_DOWNLOADS="$build_dir/downloads"
        arduino-cli compile --fqbn "$fqbn" --build-path "$build_dir" \
            --build-property 'compiler.cpp.extra_flags=-MMD -c -DESP_INTR_CPU_AFFINITY_AUTO=INTR_CPU_ID_AUTO' \
            /workspace/MeteoPlaneRadar
        cp "$build_dir/$image.bin" "$build_dir/$image.bootloader.bin" \
            "$build_dir/$image.partitions.bin" "$output/"
        echo "Firmware saved to $output/$image.bin"
        ;;
    flash-ota)
        [ "$#" -ge 2 ] && [ "$#" -le 3 ] || fail 'Usage: firmware flash-ota HOST[:PORT] [--auth]'
        case "$2" in
            ''|*[!A-Za-z0-9.:-]*) fail 'Enter the device IP address or hostname, optionally with a port.' ;;
        esac
        require_artifact "$image.bin"
        url="http://$2/update"
        case "${3:-}" in
            --auth) set -- --user admin ;;
            '') set -- ;;
            *) fail 'Usage: firmware flash-ota HOST[:PORT] [--auth]' ;;
        esac
        result=$(curl --noproxy '*' --fail-with-body --silent --show-error \
            --connect-timeout 8 --max-time 180 --header 'Expect:' "$@" \
            --form "update=@$output/$image.bin;type=application/octet-stream" "$url") || {
                [ -z "$result" ] || printf '%s\n' "$result" >&2
                fail 'Firmware upload failed.'
            }
        [ "$result" = OK ] || fail "Unexpected update response: $result"
        echo 'Firmware accepted. The board is restarting.'
        ;;
    flash-usb)
        [ "$#" -eq 2 ] || fail 'Usage: firmware flash-usb DEVICE'
        [ -c "$2" ] || fail 'Mount the board serial port with docker run --device.'
        require_artifact "$image.bin"
        require_artifact "$image.bootloader.bin"
        require_artifact "$image.partitions.bin"
        esptool --chip esp32s3 --port "$2" --baud 921600 \
            --before default-reset --after watchdog-reset write-flash \
            --flash-mode keep --flash-freq keep --flash-size keep \
            0x0 "$output/$image.bootloader.bin" 0x8000 "$output/$image.partitions.bin" \
            0xe000 "$boot_app0" 0x10000 "$output/$image.bin"
        ;;
    help|-h|--help) usage ;;
    *) usage >&2; exit 1 ;;
esac
