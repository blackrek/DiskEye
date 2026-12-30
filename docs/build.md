# Build and tests

The program is a core in Rust and a shell in C++. The build has two steps: the core becomes a static library, then the shell is linked with it into one file. There are no third-party libraries.

You need Rust 1.100.1. Other versions will probably work too, but they were not tested.

```sh
rustup toolchain install 1.100.1 --profile minimal
```

Without rustup, [live/compiler.py](../live/compiler.py) downloads the compiler and checks its checksums: `python live/compiler.py <folder>`. Then pass the path to `rustc` as the `-Rustc` parameter on Windows or the `RUSTC` variable on a Mac.

## Windows

You need Windows 10 or 11 x64, Visual Studio 2022 or its Build Tools with the "Desktop development with C++" workload, and Python 3: it puts the [language files](../lang/README.md) into the program and runs some of the tests.

```powershell
.\live\build-win.ps1
.\live\test-win.ps1
```

The result is `live\DiskEye.exe`. The script finds Visual Studio by itself. Close DiskEye before a build: an open program cannot be replaced.

## Mac

You need the Command Line Tools (`xcode-select --install`). They include Python 3.

```sh
sh live/build-mac.sh          # Apple silicon, macOS 26 or later
sh live/test-mac.sh
```

The build for Intel, macOS 11 or later, can also be made on Apple silicon. Its tests run only on Intel or under Rosetta.

```sh
rustup target add x86_64-apple-darwin --toolchain 1.100.1
sh live/build-mac.sh intel
sh live/test-mac.sh intel
```

The results are `live/DiskEye.app` and `live/intel/DiskEye.app`, with the archives `DiskEye-mac.zip` and `DiskEye-mac-intel.zip` in `live`.

Without a key the build gets an ad hoc signature. It works, but macOS forgets the disk access you gave it after every update. How to sign with a permanent key is described in [signing](../signing/README.md).

## What the tests check

| Test | What it checks |
|---|---|
| `live.rs --test` | The tree, sizes, shared files, map updates, removal of branches |
| `lang.py` | Runs in every build: the keys and values in the language files |
| `test-prefs` | The window without showing it: settings, languages, disk tabs, map, labels, size units. In every language each text has to fit its place |
| `test-actions` | The bin and deletion in temporary folders, protection of system folders |
| `test-labels` | 80,000 sector shapes: a name never crosses the edge |
| `check-watch.py` | Map updates after real changes of files |
| `check-labels.py` | A full pass of the program over a test folder, with pictures of the window |

The tests create their own temporary folders and remove them. They do not touch your files.

The core is built again only when its sources, the compiler or the options change. To force it, use `-Fresh` on Windows or `DISKEYE_FRESH=1` on a Mac.

The tests check the parts. [live/smoke.py](../live/smoke.py) checks the finished program, the same file that is published:

```sh
python live/smoke.py live/DiskEye.exe               # a small tree with known sizes
python live/smoke.py live/DiskEye.exe --window      # opens the window, on Windows also its menu, and closes it
python live/smoke.py live/DiskEye.exe --disks       # small images of FAT32, exFAT and other disks
```

On a Mac give it `live/DiskEye.app`. On Windows `--disks` needs an administrator. `--install accepted` runs the installer of this repository with this build and leaves the program installed.

**If you write your own test with the program window:** a scan starts a copy of the same file with the `--reader` parameter. Handle this parameter first, or the program will keep starting itself without end.

## Version

The version number is in the file [VERSION](../VERSION). The build puts it into the file properties on Windows and into the application information on a Mac.

## Builds and releases on GitHub

The [workflow](../.github/workflows/build.yml) builds every change for Windows x64, Mac with Apple silicon and Mac with Intel and tests it on Windows and on a Mac with Intel. A Mac with Apple silicon is often busy on GitHub, so only a release and a run started by hand test the program there. After the tests the finished program goes through the smoke checks: its window, small disks with other file systems, the installer. Windows Server 2022, the nearest system to Windows 10 on GitHub, gets the same file. The files stay in the results of the run for 14 days.

To release a version:

1. Put the new number into `VERSION`, describe the changes in `CHANGELOG.md` and push both.
2. Add a tag with the same number and push it: `git tag v0.9.0`, then `git push origin v0.9.0`.

The workflow builds the program again, signs the Mac builds and publishes a release with three files and their checksums. Then it installs the release with the commands from the README on Windows and on a Mac and runs the smoke checks once more. There is no release if the tag does not match `VERSION`, `CHANGELOG.md` has nothing about the version, or the repository secrets have no signing key. If GitHub finds no free Mac with Apple silicon in 15 minutes, the run fails, and [another workflow](../.github/workflows/retry.yml) starts the waiting jobs again, up to eleven times. A job that did start and failed is not repeated.

The signing key is in the secrets `MAC_SIGNING_KEYCHAIN` (the locked keychain in base64) and `MAC_SIGNING_PASSWORD`. Only a release needs them: ordinary Mac builds get an ad hoc signature.
