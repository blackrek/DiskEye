# User guide

This guide uses the English names of the buttons. The program takes the language from the system. To change it, open the settings and choose a language at the top.

![A folder on the map](img/folder-win.png)

## Scanning

Choose a disk or a folder in the middle of the window. You can also drag a folder into the window.

A folder can be opened from its menu:

- **File Explorer:** turn on **“Open in DiskEye” in the folder menu** in the settings of DiskEye. Then right-click a folder or a disk and choose **Open in DiskEye**. On Windows 11 it is under **Show more options**.
- **Finder:** right-click a folder and choose **Services › Open in DiskEye**. The command appears after the first start of DiskEye. To turn it off, open System Settings › Keyboard › Keyboard Shortcuts › Services.

During a scan a blue bar grows above the bottom line. For a disk it shows a percentage: how much of the used space is already on the map. The size of a folder is not known in advance, so there the bar just runs. At the end you see a green tick and the time, and below them the number of files and folders and how much space is on the map.

- **Stop** or Esc keeps the part that is already on the map.
- **Refresh** scans again and returns to the same folder.
- The folder you open is read first.

Counts from ten thousand up are shortened: 15.6K, 1.55M. Point at them to see the exact number.

## The map

At the top of a disk the circle is all the used space, and the centre shows used and free space. What the program has not found is hatched: "still counting" during a scan, "not on the map" after it, "not checked" if you stopped it. Inside a folder the circle is the size of that folder, and the centre shows its name and size.

- **Colour** shows the share. The scale is in the corner below the map.
- **Point at a sector** to see its path, size, share and number of files.
- **Click a folder** to open it. Click the centre or ↑ to go one level up.
- **← and →** at the top, mouse buttons 4 and 5 and Backspace move through the history. On the trackpad of a Mac, swipe with two fingers to the right or to the left. This follows "Swipe between pages" in the system settings.
- **A pale sector** stands for items too small to draw one by one. Click it to open the folder they are in. For the open folder the click shows them in the list.
- **A red padlock** means that something inside could not be read, so the size may be larger.
- **The purple sector, shared files**, holds files with several names. Each is counted once, in the nearest common folder. Click a file to see all its paths.

The list on the right shows the same folder. A button at the top hides it. In a narrow window the list opens in place of the map.

## The right-click menu

Open on the map, show in File Explorer or Finder, copy the path, delete.

**Deleting always asks first**, and Cancel is the default.

- **To the bin** can be undone. USB sticks usually have no bin: then the program says so, and the file stays.
- **Without the bin** cannot. Before you confirm, you see how many files and how much space it affects. Anything that appears in the folder before the deletion is deleted too.
- Links inside a folder are removed themselves, and what they point to stays.
- System folders, your profile folder, and folders that contain cloud files or another disk cannot be deleted here.

Space is not always freed at once. Files in the bin stay on the disk, and the data of a file with several names lives as long as one name is left.

## Skipped items

The **Skipped** button at the bottom shows how many entries are not on the map and why: no access, another disk, a link, a cloud file. Click a reason to see the paths.

You can check folders without access again. On Windows, **All as administrator** asks for permission once and reads the closed folders. On a Mac the button leads to the access settings of the system.

If nothing was skipped on a disk, the button there is **Disk balance**: what the used space consists of and what is not on the map. Windows keeps a reserve for updates on the system disk. The balance shows it separately, while File Explorer adds it to the used space.

## Refining a size

**Refine size** checks the extra NTFS streams of a file, a folder or a disk on Windows. On a Mac it shows how much of a file belongs to that file alone.

## Automatic updates

While the map of an internal disk is open, the program follows the changes and corrects the map by itself. You can turn this off in the settings.

## Settings

The button with sliders at the top right, Ctrl+, or ⌘,.

| Setting | Default | Other choices |
|---|---|---|
| Language, at the top | System language | English, Russian and your own [language file](../lang/README.md) |
| Theme, at the top | System theme | Light, dark |
| At start | Show the disks | The system disk, the last disk or folder, a chosen disk or folder |
| Load on the computer | Automatic | Reduced: one thread reads the disk |
| Update the map after a scan | On | Off: the map changes only when you refresh it |
| Size units | As in File Explorer: 1 GB = 1,024 MB. As in Finder: 1 GB = 1,000 MB | 1 GB = 1,000 MB on Windows, 1 GiB = 1,024 MiB on a Mac |
| Shorten file counts | On: 1.55M | Off: 1,549,451 |
| “Open in DiskEye” in the folder menu, on Windows | Off | On: the menu of folders and disks in File Explorer has the command |

The settings are in `%LOCALAPPDATA%\DiskEye\settings.txt` on Windows and in `~/Library/Application Support/DiskEye/settings.txt` on a Mac.

## On a Mac

![Start screen on a Mac](img/start-mac.png)

- **Available folders** skips personal folders, so that the system does not ask about each of them. You can choose any of them separately.
- **Full scan** reads everything it is allowed to. **Set up access…** opens the system settings where you turn on full access.
- The startup disk consists of two volumes, one for the system and one for data. The map shows them as one disk, like Finder.

## What the program reads

Only names, sizes and attributes of files. It does not open their content. It does not use the network, except for a network folder that you choose yourself.
