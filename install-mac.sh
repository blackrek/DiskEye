#!/bin/sh
# Install or update DiskEye on a Mac:
#   curl -fsSL <address of this file> | sh
# A file fetched by curl carries no quarantine mark, so macOS opens the app without
# the warning it shows after a browser download. The download is installed only if it
# is signed with the DiskEye key: macOS then keeps Full Disk Access across updates.
#   DISKEYE_URL   another address of the archive
#   DISKEYE_QUIET install without opening the app
set -eu
# The archives of the latest release.
releases=https://github.com/blackrek/DiskEye/releases/latest/download
signed='identifier "io.github.diskeye" and certificate leaf = H"06e94720b870140cd013c00021fed090d32fa70a"'
stop() { echo "$1" >&2; exit 1; }

[ "$(uname -s)" = Darwin ] || stop "This installer is for macOS only."
# A terminal under Rosetta calls a Mac with Apple silicon x86_64, this value does not.
if [ "$(sysctl -n hw.optional.arm64 2>/dev/null)" = 1 ]; then least=26 archive=DiskEye-mac.zip
else least=11 archive=DiskEye-mac-intel.zip; fi
url="${DISKEYE_URL:-$releases/$archive}"
[ "$(sw_vers -productVersion | cut -d. -f1)" -ge "$least" ] || stop "macOS $least or later is required."
if pgrep -xq DiskEye; then stop "Close DiskEye and run the command again."; fi

# An installed copy is updated where it is. A new one goes to /Applications,
# or to the user's own Applications when that folder is closed for writing.
if [ -d "$HOME/Applications/DiskEye.app" ]; then folder="$HOME/Applications"
elif [ -d /Applications/DiskEye.app ] || [ -w /Applications ]; then folder=/Applications
else folder="$HOME/Applications"; fi
mkdir -p "$folder"
[ -w "$folder" ] || stop "No permission to write to $folder."

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
echo "Downloading DiskEye…"
curl -fsSL "$url" -o "$work/DiskEye.zip" || stop "DiskEye could not be downloaded."
ditto -x -k "$work/DiskEye.zip" "$work/new" || stop "The archive is damaged."
[ -d "$work/new/DiskEye.app" ] || stop "The archive has no DiskEye."
codesign --verify --strict -R="$signed" "$work/new/DiskEye.app" 2>/dev/null || stop "The signature does not match. Nothing was installed."

# The new copy is complete beside the old one before it takes its place.
rm -rf "$folder/DiskEye.new.app"
ditto "$work/new/DiskEye.app" "$folder/DiskEye.new.app"
rm -rf "$folder/DiskEye.app"
mv "$folder/DiskEye.new.app" "$folder/DiskEye.app"
echo "Installed: $folder/DiskEye.app"
[ -n "${DISKEYE_QUIET:-}" ] || open "$folder/DiskEye.app"
