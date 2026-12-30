#!/bin/sh
# sh build-mac.sh          DiskEye-mac.zip: Apple silicon, macOS 26 or later
# sh build-mac.sh intel    DiskEye-mac-intel.zip: Intel, macOS 11 or later
#
# DISKEYE_KEYCHAIN: unlocked keychain with the signing key. Without it the build
# is signed ad hoc, and macOS forgets Full Disk Access after every update.
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    "") arch=arm64 target=aarch64-apple-darwin least=26.0 lib=liblive.a app=DiskEye.app zip=DiskEye-mac.zip ;;
    # The C++ library of the SDK supports nothing older than macOS 11.
    intel) arch=x86_64 target=x86_64-apple-darwin least=11.0 lib=liblive-intel.a app=intel/DiskEye.app zip=DiskEye-mac-intel.zip ;;
    *) echo "Unknown build: $1" >&2; exit 2 ;;
esac
bin="$app/Contents/MacOS/DiskEye"
rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp ../icon/DiskEye.icns "$app/Contents/Resources/"
python3 -B lang.py
python3 - "$app" "$least" "$(cat ../VERSION)" <<'PY'
import plistlib, sys
from pathlib import Path
info = dict(CFBundleExecutable='DiskEye', CFBundleIdentifier='io.github.diskeye',
            CFBundleName='DiskEye', CFBundlePackageType='APPL', CFBundleVersion=sys.argv[3],
            CFBundleShortVersionString=sys.argv[3], CFBundleIconFile='DiskEye',
            NSHighResolutionCapable=True, LSMinimumSystemVersion=sys.argv[2],
            # The system windows of the program speak its languages too.
            CFBundleDevelopmentRegion='en',
            CFBundleLocalizations=sorted(file.stem for file in Path('../lang').glob('*.txt')),
            # The command in the menu of a folder in the Finder, and a folder dropped on the icon.
            NSServices=[dict(NSMenuItem=dict(default='Open in DiskEye'), NSMessage='openFolder', NSPortName='DiskEye',
                             NSSendFileTypes=['public.folder', 'public.volume'],
                             NSRequiredContext=dict(NSApplicationIdentifier='com.apple.finder'))],
            CFBundleDocumentTypes=[dict(CFBundleTypeName='Folder', CFBundleTypeRole='Viewer', LSHandlerRank='Alternate',
                                        LSItemContentTypes=['public.folder', 'public.volume'])])
contents = Path(sys.argv[1], 'Contents')
(contents / 'Info.plist').write_bytes(plistlib.dumps(info))
for file in Path('../lang').glob('*.txt'):
    for line in file.read_text(encoding='utf-8').splitlines():
        key, _, text = line.partition(' = ')
        if key == 'open_in':
            folder = contents / 'Resources' / (file.stem + '.lproj')
            folder.mkdir(exist_ok=True)
            (folder / 'ServicesMenu.strings').write_bytes(plistlib.dumps({'Open in DiskEye': text}))
PY
export MACOSX_DEPLOYMENT_TARGET=$least
# The core is most of the bytes a build writes. It is built again only when its
# sources, the compiler or the options change, or when DISKEYE_FRESH is set.
rust="${RUSTC:-rustc}"
options="--target=$target --edition=2024 -C opt-level=s -C codegen-units=1 -C panic=abort --crate-type=staticlib"
stamp="$("$rust" -V) $MACOSX_DEPLOYMENT_TARGET $options $(cat *.rs ../core/mapped.rs | shasum -a 256)"
if [ -n "${DISKEYE_FRESH:-}" ] || [ ! -f $lib ] || [ "$(cat $lib.stamp 2>/dev/null)" != "$stamp" ]; then
    "$rust" $options live.rs -o $lib
    printf '%s' "$stamp" > $lib.stamp
fi
# Built for a small file: the time of a scan goes to the disk, not to this code.
xcrun clang++ -arch $arch -std=c++20 -Wall -Os -mmacosx-version-min=$least -fobjc-arc mac.mm ../core/mapped.cpp $lib -Wl,-dead_strip -framework CoreServices -framework AppKit -framework CoreGraphics -framework IOKit -o "$bin"
strip -x "$bin"
if [ -n "${DISKEYE_KEYCHAIN:-}" ]; then
    codesign --force --sign "DiskEye" --keychain "$DISKEYE_KEYCHAIN" "$app"
else
    codesign --force --sign - "$app"
fi
codesign --verify --strict "$app"
ditto -c -k --keepParent "$app" "$zip.new"
mv -f "$zip.new" "$zip"
