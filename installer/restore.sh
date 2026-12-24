#!/bin/bash
# Puts the original e-reader software back from your backup.
. "$(dirname "$0")/common.sh"
wait_port
if "$PY" -m esptool --chip esp32s3 --port "$PORT" --baud 460800 write_flash 0x0 "$BACKUP"; then
  echo; echo "DONE. The original software is back."
else
  echo; echo "RESTORE DID NOT FINISH. Keep the reader connected and run this command again."; exit 1
fi
