# Limits of compatibility

Stage 1. Capabilities depend on the combination of OS, file system, driver, permissions and source state. The checked conditions and proposals are listed below. The version numbers of the measurement machines do not define the minimum version of the product.

## Which functions are kept

| Source | Basic behaviour | When data is not enough | Status |
|---|---|---|---|
| Windows 11, local NTFS | Batch enumeration, ID, sizes, explicit redirection boundaries, check of additional names on request | When extended information is absent, switch once to the available mode on that volume. A permission refusal for one directory does not prove that the API is absent on the whole volume | C and local temporary sets checked |
| Other versions of Windows | Do not make the extended mode, the cloud API, the power mode or shell integration a mandatory dependency | Universal Unicode enumeration, logical sizes, supported attributes, manual refresh. Incomplete accounting is labelled | Separate machines and a launch check are needed |
| macOS, APFS | Separate the container, real volumes, names and streams. For the group of System and Data, one disk entry. Skip firmlinks and volume boundaries | If individual attributes are not returned, continue the available accounting. Do not consider clones confirmed because sizes are equal | A Mac with Apple Silicon, the system volume and Data checked |
| HFS+, other Mac volumes | Scan by the available attributes, names by the actual volume, estimate by allocated blocks if they are known | Do not show APFS-specific fields by default. Without notifications, keep manual refresh | Design behaviour |
| FAT32, exFAT on both OSes | Independent analysis of the chosen volume. Do not search for hard links as a mandatory step. Take allocated space from reliable metadata | If only the length is available, use a separate "File size" mode. An approximation by clusters is possible only with the assumption stated. Do not subtract it from the exact balance as confirmed bytes | Capabilities [per the Microsoft table](https://learn.microsoft.com/en-us/windows/win32/fileio/filesystem-functionality-comparison). Scan, updates and deletion are checked on small disk images on both OSes for every change, and on a FAT32 USB stick |
| ReFS, virtual disk, unknown driver | Keep all digits of the identifier. The boundary of an attached image does not allow including the image container and its files in one tree twice | With an unstable ID, grouping is unreliable. Do not merge different files only by size, time or a match of part of the ID | Not tested |
| SMB, UNC, network drive, WebDAV | Explicit choice only, a limited request queue, independent cancel. Show separately the volume available to the user and what is found in the folder | Do not attribute the server quota to the chosen folder. If subscription is not supported or is lost, show how current the data is and offer a manual refresh. After reconnecting, check identity again | Scans of a Samba 4 server and of a Windows share, from both OSes, match the numbers taken on the spot. When the connection breaks, the scan ends within seconds and keeps what was read. When the server falls silent, "Stop" works at once. Both checked on Windows |
| Cloud folder | Determine the state of each item, do not request contents, previews and thumbnails. Leave remote names available in the list | Enumerating a folder may reach out for metadata. When a local scan cannot be guaranteed, stop at the boundary with an explanation. Refreshing over the network is an explicit action | OneDrive on both OSes and iCloud on Mac were checked by readings. Traffic and work without a network were not measured |

The scan mode, data quality and permitted actions have different statuses. For example, reading a volume may be available without a reliable ID or a system bin. Keep navigation. If identity cannot be confirmed during an action, disable the change with an explanation. Make capability requests in the background, with protection against hanging and cancellation by the rules of the [matrix](failure-matrix.md).

### OS versions

- For Windows, check separately the loading of the process, the call of extended enumeration and the support by the specific volume. In the installed SDK 10.0.22621.0 the declaration of FileIdExtdDirectoryInfo is guarded by NTDDI_WIN8. On the [Microsoft page about the structure](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_id_extd_dir_info), the minimum client column says None supported. A successful check on Windows 11 does not establish the lower bound. Check availability and the result on the working source. [GetVolumeInformationW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getvolumeinformationw) gives part of the capability flags. Do not call it synchronously when building the list of disks.
- The [platforms of 1.0](v1.md) are agreed. Windows 10 and 11 x64, macOS 26 and 27 on Apple Silicon. Earlier Windows, Windows ARM64, Intel Macs and earlier macOS are outside the mandatory acceptance. For Windows 10 the proposed control build is 22H2; the minimum build is subject to checking. Check for the absence of optional OS symbols at start, not only for an error when a folder is opened. A mandatory third-party runtime is not agreed.
- For macOS, check the bit mask of the received attributes and the available capabilities of the volume. Case-sensitive and case-insensitive APFS variants can coexist [in one container](https://support.apple.com/guide/disk-utility/file-system-formats-dsku19ed921c/mac). Tests over SSH do not check GUI permissions, Finder and behaviour in the application sandbox.

## What was found about names and paths

The same script on temporary sets. On Windows the test was run in an isolated process environment, on Mac in /tmp. The contents of user files were not read.

| Check | Windows NTFS | macOS APFS |
|---|---|---|
| Test and test | One entry | One entry |
| café with a single letter é and with e plus a separate accent mark | Two different IDs | One entry |
| ab and the same letters with an invisible U+200B | Two entries | Two entries |
| Cyrillic and a character outside the Basic Multilingual Plane of Unicode | The name came back whole | The name came back whole |
| Deep path | 1,085 UTF-16 units. The extended form and the ordinary call worked in this process | 1,291 bytes of UTF-8. Absolute stat returned error 63. Relative reading through the parent handle succeeded |

1. Keep the real name and the structure of parent entries. Reducing to NFC and a single case shrank six different NTFS entries to five keys. This is acceptable for search with all matches shown. For identification, copying, navigation and deletion, use the genuine entry. In properties, warn visually about invisible characters and give the exact spelling with codes. [APFS specifics](https://developer.apple.com/library/archive/documentation/FileManagement/Conceptual/APFS_Guide/FAQ/FAQ.html).
2. Do not glue together the full absolute path for every request if it is possible to read relative to the parent. Check separately whether the shell accepts a long path. Keep properties and copying available even when showing in Finder or File Explorer is impossible. Do not change the system policy of [Windows long paths](https://learn.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation).
3. In the first flat test on Mac, the O_NOFOLLOW_ANY protection returned an error on a path through /tmp. A repeated run on the actual path of the directory created by the test harness, /private/tmp, successfully enumerated 8,192 files. For the product, show the difference between the chosen path and the actual source, handle a link among the ancestors separately. Do not disable traversal protection in the whole tree. Zero files on an open error does not mean an empty folder.
4. A [Finder package](https://developer.apple.com/library/archive/documentation/CoreFoundation/Conceptual/CFBundles/AboutBundles/AboutBundles.html) can be displayed as a single object. By default, one sector with the sum of what is inside. The inner tree is expanded separately. On an attempt to change the internals, warn about the risk of damaging the package and offer to show it in Finder. The experiment checked only the structure of an artificial folder Fixture.app with an item inside. Recognition of a real package by the shell was not checked.

## The limit of promises at the first stage

Still remaining are live tests of FAT32/exFAT, HDD, SMB, real removal and replacement of USB, reconnection after sleep, loss of VPN, quota restrictions, overflow of the Mac journal, cold start and former OS versions. For the cloud, an isolated set with local, partly downloaded and offloaded objects is needed, with traffic accounting when working with and without a network. Do not replace such tests with a "checked" status on the grounds that counters did not change.
