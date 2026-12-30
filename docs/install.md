# Installation

## Windows

DiskEye needs Windows 10 or 11, x64. It was tested on Windows 11. There is nothing else to install: the program is one file and uses only what is a part of Windows.

### With one command

Open **PowerShell** and run:

```powershell
irm https://raw.githubusercontent.com/blackrek/DiskEye/main/install-win.ps1 | iex
```

The command downloads the latest release, checks its checksum, puts the program into `%LOCALAPPDATA%\Programs\DiskEye`, adds it to the Start menu and opens it. It needs no administrator rights. Windows shows no warning this way. Run the same command to update the program.

To remove DiskEye, turn off **“Open in DiskEye” in the folder menu** in its settings if it is on. Then delete that folder, the shortcut in the Start menu and the settings in `%LOCALAPPDATA%\DiskEye`.

### From a browser

Download [DiskEye.exe](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye.exe) and run it. There is nothing to install.

The first time, Windows may show a blue window, "Windows protected your PC", because the program has no paid signature. Click **More info**, then **Run anyway**.

### If Windows blocks the program

On some computers with Windows 11 **Smart App Control** is on. It blocks programs without a signature that Windows does not know yet, and there is no button to run them anyway.

## Mac

There are two builds. To see which processor your Mac has, open the Apple menu and choose **About This Mac**.

| Mac | macOS | Archive |
|---|---|---|
| Apple silicon (M1 or later) | 26 or later | [DiskEye-mac.zip](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye-mac.zip) |
| Intel | 11 or later | [DiskEye-mac-intel.zip](https://github.com/blackrek/DiskEye/releases/latest/download/DiskEye-mac-intel.zip) |

### With one command

Open **Terminal** and run:

```sh
curl -fsSL https://raw.githubusercontent.com/blackrek/DiskEye/main/install-mac.sh | sh
```

The command downloads the build for your processor, checks its signature, puts it into Applications and opens it. macOS shows no warnings this way. Run the same command to update the program.

### From a browser

macOS does not open programs that Apple has not checked. DiskEye is signed with a free certificate of its own, so you have to allow it once.

1. Open the downloaded archive and drag DiskEye to Applications.
2. Open DiskEye. macOS says that it was not opened. Click **Done**.
3. Open **System Settings → Privacy & Security**. At the bottom, in the Security section, find the line saying that DiskEye was blocked. Click **Open Anyway** and enter your password.

On macOS 11–14 it is shorter: instead of steps 2 and 3, right-click DiskEye, choose **Open**, then **Open** again.

On any macOS you can run this in Terminal instead of steps 2 and 3:

```sh
xattr -dr com.apple.quarantine /Applications/DiskEye.app
```

### Access to folders

macOS hides some personal folders from programs until you allow access. To let DiskEye see everything, click **Set up access…** on the start screen and turn DiskEye on in the **Full Disk Access** list. The permission stays after updates.

## What is different on older macOS

- **macOS 11.** The system does not report how much of an APFS volume is used. The centre of the map shows only the size, without used and free space.
- **macOS 11–13.** The system does not report how many clones a file has. Exact clones are still found by their shared number.
