# DiskEye

See what takes up space on your disk, drawn as a circular map. For Windows and macOS.

![Disk map](docs/img/disk-win.png)

- **The whole disk on one map.** It appears at once and fills in while the scan runs.
- **Familiar numbers.** Sizes and free space use the same units as File Explorer and Finder.
- **Always up to date.** While the map of an internal disk is open, it follows the changes by itself.
- **Clean up on the spot.** Show a file in File Explorer or Finder, move it to the bin, or delete it. Deleting always asks first.
- **Light and dark theme,** as in the system or chosen in the settings.
- **"Open in DiskEye"** in the menu of a folder in File Explorer and Finder.
- **English and Russian,** as in the system. A new language is [one text file](lang/README.md).
- **One small program** without an installer or ads.

## Speed and memory

| | Windows, the whole system disk | Mac, /System/Library |
|---|---|---|
| Files | 1.4 million | 321,000 |
| Repeated scan | 5 seconds | 2 seconds |
| Memory with the map open | 180 MB | 150 MB |
| Size of the program | 0.9 MB | about 1 MB |

Measured on 30 December 2026: Ryzen 9 5900X with an NVMe drive, and a MacBook Pro with M1 Pro. The first scan after a restart takes longer.

The load depends on the disk. A solid-state drive and a network folder are read by several threads, a hard disk by one. On battery or with energy saving a disk is read by two threads at most. In the settings you can limit any scan to one thread.

## Links and shared files

- **A file with several names** (hard links) is counted once. So are full copies made by APFS on a Mac (clones). Files shared between folders have a sector of their own.
- **Symbolic links and junctions** are shown but not followed, so nothing is counted twice and a scan never runs in a circle.
- **Files that are only in the cloud** are not downloaded.
- **Nothing is left out silently.** Everything that is not on the map is in a list with the reason: no access, a link, a cloud file, another disk.

## Permissions and privacy

- **Windows:** the program runs without administrator rights. If some folders are closed, you can ask for the rights with a button. Windows then asks once, and only names and sizes are read with them.
- **Mac:** by default the scan skips personal folders, so macOS does not ask about each of them. For a full scan you turn on Full Disk Access once.
- The program reads names, sizes and attributes of files. It does not open their contents.
- It sends nothing anywhere. It uses the network only for a network folder that you choose yourself.

## Install

Windows, in PowerShell:

```powershell
irm https://raw.githubusercontent.com/blackrek/DiskEye/main/install-win.ps1 | iex
```

Mac, in Terminal:

```sh
curl -fsSL https://raw.githubusercontent.com/blackrek/DiskEye/main/install-mac.sh | sh
```

The command always installs the latest release and checks the file before that. Run it again to update.

You can also download the program yourself:

| System | File |
|---|---|
| Windows 10 and 11, x64 | [DiskEye.exe](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye.exe) |
| Mac with Apple silicon, macOS 26 or later | [DiskEye-mac.zip](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye-mac.zip) |
| Mac with Intel, macOS 11 or later | [DiskEye-mac-intel.zip](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye-mac-intel.zip) |

The program has no paid signature, so the system shows a warning when you open a file downloaded with a browser. The [installation guide](docs/install.md) explains what to click.

## Build

You need Rust 1.100.1, plus Visual Studio 2022 with C++ on Windows or the Command Line Tools on a Mac. There are no third-party libraries.

```powershell
.\live\build-win.ps1            # Windows: live\DiskEye.exe
```

```sh
sh live/build-mac.sh            # Apple silicon: live/DiskEye.app
sh live/build-mac.sh intel      # Intel: live/intel/DiskEye.app
```

Every change is built on GitHub for all three systems and tested on Windows and on a Mac with Intel. A release is also tested on a Mac with Apple silicon.

## Documents

- [User guide](docs/guide.md)
- [Installation](docs/install.md)
- [Build and tests](docs/build.md)
- [Specifications](docs/spec/README.md)
- [Changes](CHANGELOG.md)
- [Plan](plan.md)

## What is inside

| Folder | Contents |
|---|---|
| [lang](lang) | Languages of the interface: one file each |
| [live](live) | The program: the core in Rust, the window and disk reading in C++20, thin Win32 and AppKit shells, tests |
| [core](core) | Memory for the large blocks of the tree on a Mac |
| [native](native) | Shared drawing types and colours |
| [icon](icon) | The icon and the scripts that draw it |
| [signing](signing) | Signing Mac builds with a free certificate of our own |

## License

[MIT](LICENSE)
