#!/bin/sh
# sh check-access.sh [application]
# Start the application through Launch Services and let it read ~/Library/Safari.
# macOS opens that folder only with Full Disk Access and shows no prompt for it:
# without access the read is refused. With access `denied` is 0 and `files` is not.
# A check over ssh proves nothing: remote login may have full access of its own.
app="${1:-$HOME/Applications/DiskEye.app}"
out=$(mktemp)
trap 'rm -f "$out" "$out.err"' EXIT
rm -f "$out" "$out.err"
codesign -dv --verbose=4 "$app" 2>&1 | grep -E '^(Identifier|CDHash|Authority|Signature)='
echo "version $(plutil -extract CFBundleVersion raw "$app/Contents/Info.plist") sha $(shasum -a 256 "$app/Contents/MacOS/DiskEye" | cut -c1-16)"
open -n -g -W --stdout "$out" --stderr "$out.err" "$app" --args --probe "$HOME/Library/Safari"
python3 - "$out" <<'P'
import json,sys
lines=open(sys.argv[1]).read().split('\n')
r=json.loads(lines[1]) if len(lines)>1 and lines[1] else None
print('no result' if r is None else {k:r[k] for k in ('state','files','folders','bytes','issues','denied')})
P
head -3 "$out.err"
