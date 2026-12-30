#!/bin/sh
# Build DiskEye.app signed with the permanent key. The keychain password comes
# from standard input, and the keychain is locked again after the build.
# Arguments go to build-mac.sh: `intel` builds for Macs with an Intel processor.
set -eu
keychain="$HOME/Library/Keychains/diskeye-signing.keychain-db"
IFS= read -r password
printf 'unlock-keychain -p "%s" "%s"\n' "$password" "$keychain" | security -i
unset password
trap 'security lock-keychain "$keychain"' EXIT
DISKEYE_KEYCHAIN="$keychain" sh "$(dirname "$0")/../live/build-mac.sh" "$@"
