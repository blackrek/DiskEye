# Signing for Mac

macOS ties Full Disk Access to the signature of an application. All builds are signed with one certificate of our own, so the system treats them as the same program. The certificate is free and Apple does not know it: an application downloaded with a browser still has to be allowed by hand the first time.

- The key is on a Mac, in a separate keychain, `diskeye-signing.keychain-db`. The certificate holds only the name DiskEye and is valid until 19 December 2046.
- The keychain password is on a Windows computer, encrypted for the current user.
- The key is made once. With a new key everyone would have to grant Full Disk Access again.
- The [installer](../install-mac.sh) accepts only builds with this signature: it contains the fingerprint of the certificate. A new key needs a new fingerprint there.

Create the password and the key:

```powershell
.\password.ps1 -New
.\password.ps1 | ssh <mac> "sh <folder>/signing/make-key.sh"
```

Make a signed build:

```powershell
.\password.ps1 | ssh <mac> "RUSTC=<rustc> sh <folder>/signing/build-signed.sh"
```

For a Mac with Intel, add the word `intel` to the end of the command. `python3 live/compiler.py <folder> intel` downloads the Rust library for that build.

Without the variable `DISKEYE_KEYCHAIN`, the script `live/build-mac.sh` makes an ad hoc signature. It is good enough for a test, but Full Disk Access will not survive an update.

A release on GitHub is signed with the same key, taken from the repository secrets by `import-key.sh`. There are two secrets:

| Secret | Value |
|---|---|
| `MAC_SIGNING_KEYCHAIN` | The locked keychain in base64: `base64 -i ~/Library/Keychains/diskeye-signing.keychain-db \| pbcopy` on the Mac puts it on the clipboard |
| `MAC_SIGNING_PASSWORD` | The keychain password: `pwsh -NoProfile -File password.ps1 \| Set-Clipboard` on the Windows computer |

The keychain holds only this key and its certificate.

## What was checked

24 December 2026, macOS 27.3. The application was given Full Disk Access and then replaced twice by another build with the same certificate. After each replacement it could read `~/Library/Safari`, a folder closed without Full Disk Access: 105 files, no refusals. A copy without this signature could not read the same folder.

To repeat the check on a Mac: `sh check-access.sh`.
