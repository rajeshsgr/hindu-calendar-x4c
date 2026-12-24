PY="$HOME/xteink/bin/python"
BACKUP="$HOME/Desktop/xteink-backup.bin"
cd "$(dirname "$0")" || exit 1
[ -x "$PY" ] || { echo "STOP: the esptool setup folder (~/xteink) is missing."; exit 1; }
if [ ! -f "$BACKUP" ] || [ "$(wc -c < "$BACKUP" | tr -d ' ')" != "16777216" ]; then
  echo "STOP: xteink-backup.bin is not on your Desktop, or is the wrong size. Nothing was changed."; exit 1
fi
wait_port() {
  echo "Waiting for the reader. If this takes long, long-press its power button or reseat the adapter."
  while :; do
    n=0; for p in /dev/cu.usbmodem*; do [ -e "$p" ] && { PORT="$p"; n=$((n+1)); }; done
    [ $n -gt 1 ] && { echo "STOP: more than one USB device found. Unplug the others and try again."; exit 1; }
    [ $n -eq 1 ] && break; sleep 0.5
  done; sleep 1; echo "Found $PORT"
}
