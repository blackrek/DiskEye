# DiskEye

See what takes up space on your disk, drawn as a circular map. For Windows and macOS.

![Disk map](docs/img/disk-win.png)

- The whole disk on one map. It appears at once and fills in while the scan runs. A repeated scan of an SSD system drive with 1.6 million files takes 6 seconds.
- Sizes and free space use the same units as File Explorer and Finder.
- A file with several names is counted once. Anything the program could not read is listed, with the reason.
- While the map is open, it follows changes on the disk by itself.
- Show a file in File Explorer or Finder, move it to the bin, or delete it.
- One small program: under 1 MB on Windows, about 1 MB on a Mac. No installer, no ads, nothing is sent anywhere.

The interface speaks English and Russian and takes the language from the system. You can choose another one in the settings. A new language is [one text file](lang/README.md). The window is light or dark, like the system.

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
