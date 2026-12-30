#!/bin/sh
# Put the keychain with the DiskEye signing key on a build machine of GitHub.
# It comes from the environment: KEYCHAIN is the keychain file in base64, still
# locked, PASSWORD opens it.
set -eu
umask 077
keychain="$HOME/Library/Keychains/diskeye-signing.keychain-db"
[ ! -e "$keychain" ] || { echo "Key already exists: $keychain" >&2; exit 1; }
[ -n "${KEYCHAIN:-}" ] && [ -n "${PASSWORD:-}" ] || { echo "No signing key: set MAC_SIGNING_KEYCHAIN and MAC_SIGNING_PASSWORD" >&2; exit 1; }
printf '%s' "$KEYCHAIN" | base64 -D > "$keychain"
# `security -i` reads commands from input, so the password stays out of the process list.
printf 'unlock-keychain -p "%s" "%s"\n' "$PASSWORD" "$keychain" | security -i
# Without a time limit the keychain does not lock itself in the middle of a long build.
security set-keychain-settings "$keychain"
security lock-keychain "$keychain"
security find-certificate -c DiskEye "$keychain" > /dev/null
# On macOS 26 codesign finds a key only in the keychains of the search list.
security list-keychains -d user | xargs security list-keychains -d user -s "$keychain"
