#!/bin/sh
# Create the DiskEye signing key in its own keychain. The keychain password comes
# from standard input. The key is made once: a new one makes macOS forget
# Full Disk Access given to the installed application.
set -eu
umask 077
keychain="$HOME/Library/Keychains/diskeye-signing.keychain-db"
[ ! -e "$keychain" ] || { echo "Key already exists: $keychain"; exit 1; }
IFS= read -r password
[ ${#password} -ge 24 ] || { echo "Password is too short"; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cat > "$work/config" <<'C'
[req]
distinguished_name=name
x509_extensions=ext
prompt=no
[name]
CN=DiskEye
[ext]
basicConstraints=critical,CA:false
keyUsage=critical,digitalSignature
extendedKeyUsage=critical,codeSigning
C
export password
openssl req -x509 -newkey rsa:3072 -sha256 -days 7300 -config "$work/config" \
    -keyout "$work/key" -out "$work/cert" -passout env:password 2>/dev/null
openssl pkcs12 -export -name DiskEye -inkey "$work/key" -in "$work/cert" \
    -passin env:password -passout env:password -out "$work/pair.p12"
# `security -i` reads commands from input, so the password stays out of the process list.
security -i <<C
create-keychain -p "$password" "$keychain"
unlock-keychain -p "$password" "$keychain"
import "$work/pair.p12" -k "$keychain" -P "$password" -T /usr/bin/codesign
set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$password" "$keychain"
lock-keychain "$keychain"
C
openssl x509 -in "$work/cert" -noout -subject -enddate -fingerprint -sha1
