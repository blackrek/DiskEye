# Changes

## 1.0.0

The first complete version.

- A map of a disk or a folder that can be used while the scan is still running, and corrects itself when files change.
- Local disks, USB sticks and network folders. Files that are only in the cloud are not downloaded.
- What could not be read is shown with the reason, and closed folders can be checked again.
- Deletion to the bin or without it, always after a question.
- One small file without other programs: Windows 10 and 11, Mac with Apple silicon and with Intel.

## 0.10.4

- On Windows the question before a deletion, the right-click menu and the lists in the settings have the look and the language of the program. The buttons of the question say what they do instead of "Yes" and "No".
- The centre of the map shows the name of the open folder over its size.

## 0.10.3

- USB sticks and other FAT32 and exFAT disks are read. Before, Windows showed them empty, and a Mac showed the files of FAT32 with zero size.
- Network folders on simple servers, such as Samba on a router or a small NAS, are read on Windows. Before, they were empty.
- Network folders are read about three times faster, and "Stop" works at once when the server does not answer.
- Two fingers on the trackpad of a Mac go back and forward.
- When a disk has no bin, the program says so. The file stays where it is.
- Fixed: on a Mac the program could close by itself when a folder was opened or refreshed just as the scan ended.
- Fixed: "Back" right after a refresh could lose the place in the list.
- Dark theme, as in the system or chosen in the settings.
- "Open in DiskEye" in the menu of a folder in File Explorer and Finder. On Windows it is turned on in the settings.
- A scan on a Mac is about 20% faster.
- Fixed: a disk given to the program by File Explorer, such as `C:\`, did not open.
- Windows can be installed with one command, like a Mac.

## 0.9.0

- The first release.
