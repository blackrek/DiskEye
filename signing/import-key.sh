#!/bin/sh
# Put the DiskEye signing key into its own keychain on a build machine of GitHub.
# The key and its password come from the environment: P12 is the PKCS #12 file in
# base64, PASSWORD opens it and becomes the password of the keychain.
set -eu
umask 077
keychain="$HOME/Library/Keychains/diskeye-signing.keychain-db"
[ ! -e "$keychain" ] || { echo "Key already exists: $keychain" >&2; exit 1; }
[ -n "${P12:-}" ] && [ -n "${PASSWORD:-}" ] || { echo "No signing key: set MAC_SIGNING_P12 and MAC_SIGNING_PASSWORD" >&2; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
printf '%s' "$P12" | base64 -D > "$work/pair.p12"
# `security -i` reads commands from input, so the password stays out of the process list.
security -i > /dev/null <<C
create-keychain -p "$PASSWORD" "$keychain"
unlock-keychain -p "$PASSWORD" "$keychain"
import "$work/pair.p12" -k "$keychain" -P "$PASSWORD" -T /usr/bin/codesign
set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$PASSWORD" "$keychain"
lock-keychain "$keychain"
C
security find-certificate -c DiskEye "$keychain" > /dev/null
