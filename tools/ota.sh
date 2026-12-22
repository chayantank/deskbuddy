#!/bin/sh
# Build and send the firmware over Wi-Fi. Settings come from include/local_config.h:
#   OTA_PASSWORD, OTA_DEVICE_IP, and optionally OTA_RELAY (ssh host on the buddy's LAN,
#   used when this machine can't reach the buddy directly; it needs python3).
set -e
cd "$(dirname "$0")/.."
get() { sed -n "s/^#define $1 \"\(.*\)\"/\1/p" include/local_config.h; }
PW=$(get OTA_PASSWORD); IP=$(get OTA_DEVICE_IP); RELAY=$(get OTA_RELAY)
[ -n "$PW" ] && [ -n "$IP" ] || { echo "set OTA_PASSWORD and OTA_DEVICE_IP in include/local_config.h"; exit 1; }
PIO=$(command -v pio || echo ~/.platformio/penv/bin/pio)
"$PIO" run
FW=.pio/build/esp32c3/firmware.bin
ESPOTA=~/.platformio/packages/framework-arduinoespressif32/tools/espota.py
if [ -n "$RELAY" ]; then
  scp -q "$FW" "$ESPOTA" "$RELAY:/tmp/"
  ssh "$RELAY" "python3 /tmp/espota.py -i $IP -a '$PW' -f /tmp/firmware.bin"
else
  python3 "$ESPOTA" -i "$IP" -a "$PW" -f "$FW"
fi
