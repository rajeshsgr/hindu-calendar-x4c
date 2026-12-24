#!/bin/bash
# Installs the Hindu calendar on an Xteink X4 Classic. Keeps the reader's calibration area untouched.
. "$(dirname "$0")/common.sh"
shasum -a 256 -c checksums.txt >/dev/null 2>&1 || { echo "STOP: the download is damaged. Download the zip again. Nothing was changed."; exit 1; }
wait_port
if "$PY" -m esptool --chip esp32s3 --port "$PORT" --baud 460800 write_flash 0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin; then
  echo; echo "DONE. The calendar is installed. The calendar should restart by itself."
else
  echo; echo "INSTALL DID NOT FINISH. Keep the reader connected and run this command again."; exit 1
fi
