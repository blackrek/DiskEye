#!/bin/sh
# Builds the tests and runs them. The program has to be built first:
#   sh build-mac.sh && sh test-mac.sh                  on Apple silicon
#   sh build-mac.sh intel && sh test-mac.sh intel      on Intel
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    "") arch=arm64 target=aarch64-apple-darwin least=26.0 lib=liblive.a app=DiskEye.app ;;
    intel) arch=x86_64 target=x86_64-apple-darwin least=11.0 lib=liblive-intel.a app=intel/DiskEye.app ;;
    *) echo "Unknown build: $1" >&2; exit 2 ;;
esac
[ -d "$app" ] || { echo "Run build-mac.sh first" >&2; exit 1; }
export DISKEYE_APP="$app" DISK_TEST_READER="$PWD/$app/Contents/MacOS/DiskEye" MACOSX_DEPLOYMENT_TARGET=$least
build() {
    xcrun clang++ -arch $arch -std=c++20 -mmacosx-version-min=$least -fobjc-arc -O1 -x objective-c++ "$1.cpp" \
        -x none ../core/mapped.cpp $lib -Wl,-dead_strip -framework CoreServices -framework AppKit \
        -framework CoreGraphics -framework IOKit -o "$2"
}
core() {
    xcrun clang++ -arch $arch -mmacosx-version-min=$least -std=c++20 -c ../core/mapped.cpp -o mapped.o &&
    "${RUSTC:-rustc}" --target=$target --edition=2024 --test live.rs -C link-arg=mapped.o -C link-arg=-lc++ \
        -C link-arg=-framework -C link-arg=IOKit -o check
}
logs=$(mktemp -d)
trap 'rm -rf "$logs"' EXIT
names=
# Starts a part without waiting. Its output goes to a file.
start() {
    name=$1; shift; names="$names $name"
    ( code=0; "$@" || code=$?; echo $code > "$logs/$name.exit" ) > "$logs/$name" 2>&1 &
}
# Waits for the started parts and prints them, the failed ones last.
finish() {
    wait
    failed=
    for name in $names; do
        if [ "$(cat "$logs/$name.exit")" = 0 ]; then echo "== $name: OK"; cat "$logs/$name"; else failed="$failed $name"; fi
    done
    names=
    [ -n "$failed" ] || return 0
    # A compiler writes long notes after an error, so the errors themselves come first.
    for name in $failed; do
        echo "== $name: exit $(cat "$logs/$name.exit")"
        grep -F 'error:' "$logs/$name" | head -n 15 || :
        tail -n 25 "$logs/$name"
    done
    echo "Failed:$failed"
    exit 1
}
start build-core core
for name in test-prefs test-actions test-labels; do start build-$name build $name $name; done
start build-test-watch build test-watch check-watch
finish
# These use separate temporary folders, so they run side by side.
start core-tests ./check
start test-prefs ./test-prefs
start test-actions ./test-actions
start test-labels ./test-labels
finish
# This one measures time and needs the machine for itself.
start check-watch python3 -B check-watch.py
finish
start check-labels python3 -B check-labels.py
finish
