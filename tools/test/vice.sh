#!/bin/bash
# vice.sh - drive the program in VICE without a window, for automated tests.
#   vice.sh folder DIR [args]   start DIR/c64base.prg with DIR as drive 8 (host folder)
#   vice.sh disk IMAGE [args]   start from a .d64/.d81 with real drive emulation
#   vice.sh keys "text{RET}"    type; tokens as in keys.py (long texts in pieces: the buffer is small)
#   vice.sh snap FILE.png       screenshot (needs Pillow)
#   vice.sh mon "cmd" ...       monitor commands, e.g. "detach 8" (do this before
#                               reading an image: writes are flushed only then)
#   vice.sh stop
# Needs a headless build of VICE's x64sc (configure --enable-headlessui), its path
# in $X64SC, and nc. Runs in warp mode.
H="$(cd "$(dirname "$0")" && pwd)"; X64SC="${X64SC:-x64sc}"; PORT=6510; PIDF=/tmp/c64base_vice.pid
mon() { { for c in "$@"; do echo "$c"; sleep 0.3; done; echo x; } | nc -q 1 127.0.0.1 $PORT; }
stop() { [ -f $PIDF ] && kill "$(cat $PIDF)" 2>/dev/null; sleep 0.5; }
start() {
    stop
    nohup "$X64SC" -sounddev dummy -warp -remotemonitor -remotemonitoraddress ip4://127.0.0.1:$PORT \
        -autostartprgmode 1 "$@" >/tmp/c64base_vice.log 2>&1 &
    echo $! > $PIDF
}
c="$1"; shift
case "$c" in
folder) d="$1"; shift; start -drive8type 0 -busdevice8 -devicebackend8 1 -trapdevice8 -fs8 "$d" "$@" -autostart "$d/c64base.prg" ;;
disk)   d="$1"; shift; t=1541; case "$d" in *.d81) t=1581;; esac
        start -drive8type $t -drive8truedrive -8 "$d" "$@" -autostart "$d" ;;
keys)   mon "$(python3 "$H/keys.py" "$1")" >/dev/null; sleep "${2:-2}" ;;
snap)   mon "screenshot \"/tmp/c64base_snap.bmp\" 0" >/dev/null; sleep 0.8
        python3 -c "
from PIL import Image
import sys
Image.open('/tmp/c64base_snap.bmp').crop((32,35,352,235)).resize((960,600),Image.NEAREST).save(sys.argv[1])" "$1" ;;
mon)    mon "$@" ;;
stop)   stop ;;
*)      sed -n '2,13p' "$0" ;;
esac
