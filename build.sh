#!/bin/sh
# Command line build (VS64 builds the same thing from project-config.json).
#   ./build.sh          build build/c64base.prg, .d64 and .d81 (with a big test table)
#   ./build.sh run      ... then start it in VICE
#   ./build.sh test     test everything: the unit tests, then build, then the program
#                       itself in VICE (tests/README.md)
#   ./build.sh release  ... then pack build/c64base-VERSION.zip for a release
#   ./build.sh font     regenerate lib/soft80/soft80_font.h from tools/mkfont.py
#   ./build.sh sample   regenerate the sample tables in data/ (your changes to
#                       them are lost), also the big test table
cd "$(dirname "$0")"
case "$1" in
    font)   python3 tools/mkfont.py; exit ;;
    sample) python3 tools/mksample.py; python3 tools/mkbig.py; exit ;;
    test)   python3 tests/run.py || exit 1 ;;
esac
PARTS="cbfile cbsearch cbstruct cbcmd cbfont cbform"

OSCAR64=${OSCAR64:-oscar64}
[ -x ../tools/oscar64/bin/oscar64 ] && OSCAR64=../tools/oscar64/bin/oscar64
mkdir -p build/samples
"$OSCAR64" -n -O2 -tf=prg -i=lib -i=src -o=build/c64base.prg src/main.cpp || exit 1
# For the disks the program is packed: a quarter smaller. It unpacks itself in about 2 seconds, and a stock 1541 loads it
# some 13 seconds quicker. (build/c64base.prg stays as it is, for F5 in VS Code.)
mkdir -p build/packed
python3 tools/squeeze.py build/c64base.prg build/packed/c64base.prg || exit 1

# The disk gets fresh sample tables, not the ones in data/ you may have changed
python3 tools/mksample.py build/samples >/dev/null || exit 1
python3 tools/mkbig.py 5000 build/samples/big.dbf >/dev/null || exit 1
cp data/customer.fmt build/samples/

# Disk image with the program, its overlays and the sample tables (needs VICE's
# c1541; Oscar64's own -d64 option would drop the .DBF extension)
C1541=c1541
for d in /Applications/vice-*/bin; do [ -x "$d/c1541" ] && C1541="$d/c1541"; done
if command -v "$C1541" >/dev/null 2>&1; then
    rm -f build/c64base.d64
    set -- "$1" -write build/packed/c64base.prg c64base
    for p in $PARTS; do set -- "$@" -write build/$p.prg $p; done
    mode="$1"; shift
    "$C1541" -format "c64 base,01" d64 build/c64base.d64 "$@" \
        -write build/samples/customer.dbf customer.dbf \
        -write build/samples/customer.fmt customer.fmt,s \
        -write build/samples/collect.dbf collect.dbf \
        -write build/samples/games.dbf games.dbf >/dev/null || exit 1
    # The same on a .d81, with the big test table (it doesn't fit on a .d64)
    rm -f build/c64base.d81
    "$C1541" -format "c64 base,01" d81 build/c64base.d81 "$@" \
        -write build/samples/customer.dbf customer.dbf \
        -write build/samples/customer.fmt customer.fmt,s \
        -write build/samples/collect.dbf collect.dbf \
        -write build/samples/games.dbf games.dbf \
        -write build/samples/big.dbf big.dbf >/dev/null || exit 1
    set -- "$mode"
    echo "built build/c64base.prg, build/c64base.d64 and build/c64base.d81"
else
    echo "built build/c64base.prg (c1541 not found, no .d64 made)"
    [ "$1" = "release" ] && exit 1
fi

if [ "$1" = "test" ]; then
    python3 tools/checkcalls.py && python3 tests/e2e/run.py
    exit
fi

if [ "$1" = "release" ]; then
    python3 tools/checkcalls.py || exit 1
    rm -f build/c64base-*.zip
    V=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' src/app.h)
    python3 - "$V" $PARTS <<'PY' || exit 1
import sys, zipfile
v, parts = sys.argv[1], sys.argv[2:]
top = 'c64base-%s/' % v
with zipfile.ZipFile('build/c64base-%s.zip' % v, 'w', zipfile.ZIP_DEFLATED) as z:
    z.write('build/c64base.d64', top + 'c64base.d64')
    z.write('build/c64base.d81', top + 'c64base.d81')
    z.write('build/packed/c64base.prg', top + 'sdcard/c64base.prg')
    for p in parts:
        z.write('build/%s.prg' % p, top + 'sdcard/%s.prg' % p)
    for s in ('customer.dbf', 'customer.fmt', 'collect.dbf', 'games.dbf'):
        z.write('build/samples/' + s, top + 'sdcard/' + s)
    for d in ('LICENSE', 'THIRD-PARTY.md'):
        z.write(d, top + d)
    z.write('docs/C64-BASE-Manual.pdf', top + 'C64-BASE-Manual.pdf')
    z.write('docs/REALC64.md', top + 'REALC64.md')
print('built build/c64base-%s.zip' % v)
PY
fi

if [ "$1" = "run" ]; then
    X64SC=x64sc
    for d in /Applications/vice-*/bin; do [ -x "$d/x64sc" ] && X64SC="$d/x64sc"; done
    if [ -f build/c64base.d64 ]; then
        "$X64SC" +saveres -joydev2 0 -autostart build/c64base.d64 >/dev/null 2>&1 &
    else
        # no disk image: data/ as drive 8 and build/ (program parts) as drive 9
        "$X64SC" +saveres -joydev2 0 -drive8type 0 -busdevice8 -devicebackend8 1 -fs8 "$PWD/data" \
            -drive9type 0 -busdevice9 -devicebackend9 1 +drive8truedrive -trapdevice8 +drive9truedrive -trapdevice9 -fs9 "$PWD/build" \
            -autostart build/c64base.prg >/dev/null 2>&1 &
    fi
fi
