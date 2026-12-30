# Shared data, paths, bin and permissions

Stage 1, Windows and macOS. [Register](requirements.md) · [Card examples](properties.md) · [Deletion confirmation](deletion.md) · [How the map is built](space-accounting.md) · [Failure checks](failure-matrix.md). Accepted: the shared sector is placed in the nearest common folder, and concrete paths are revealed with properties and navigation. Interface details and rules for performing operations are proposed below. Individual OS operations have been tested; there is no finished interface yet.

## From the sector to a concrete name

A click on "Shared data" opens a list of groups in descending order of their contribution to the sector. Each row explains the reason for grouping. Show a short description in plain language first, then the type of link and the number of paths found. If there is one group, expand it at once. If there are many groups, search by name and path, filter by type and unfinished check. Do not check all targets just to show the list.

Example for two different names of one file. The objects are fictitious.

    Projects  ›  Shared data  ›  Virtual machine disk

    8 GiB on disk        Hard links           2 of 2 names found
    Two paths lead to one file. A change to its contents
    through either name will be visible through the other.
    Counted once in "Projects", the common folder of these paths.

    D:\Projects\Build\disk.vhdx
    Checked · in the current scan folder
    [Properties]  [On the map]  [Show in File Explorer]  [Copy path]

    D:\Projects\Archive\base.vhdx
    Checked · in the current scan folder
    [Properties]  [On the map]  [Show in File Explorer]  [Copy path]

**Going the other way.** A name inside "Build" shows an icon, the text "8 GiB counted in Projects → Shared data" and an "Other paths" button. Returning from the card to the original sector keeps the selection, scroll position and filter. A name with zero contribution to the current branch stays available in the list. When only "Build" is scanned, external names explain the link. They do not add neighbouring folders to the map and do not move the sector outside the chosen source.

**Path properties.** The full exact path with wrapping of a long line, entry type, parent name, volume, path inside or outside the scan, time of the last check, status and reason for unavailability. Separately, the data details: logical size, locally allocated, contribution to the map, shared data, estimate of what would be freed and its limitations. Where available, show the modification date and sync state. In an expandable technical section: file system type, volume and object ID, number of names according to the OS, redirection tags, clone stream details. Do not fill unsupported fields with zeros. Do not write local paths to diagnostics by default.

| Link | Why the object is shown here | What else to show |
|---|---|---|
| Hard links | One file with several equal names on a volume | List of names and count according to the OS. There is no original path and no single target. A write to the same file is visible through all names. An application that replaces the file with a new one on save can break the link |
| Full APFS clones | Different files use one confirmed data stream | Different file IDs, the common stream ID, which bytes are counted together. Changes to one file do not change the contents of another. Show the number of clones and the number of hard names of each separately |
| Possible partial overlap | The file system reports signs of shared storage | Mark "Some blocks may be shared". Do not create a group with an invented partner, do not attribute an exact amount to the shared sector without confirmation |
| Symbolic link, junction | A separate redirection. By itself it does not prove shared space | The link path, the recorded target as is, separately the computed path for a relative target and the check state. In the "Related links" list, known incoming paths can be shown without adding up the target again |
| Mount point, system firmlink, unknown reparse tag | The boundary of another source or a service object | Type, reason for stopping and, if confirmed, the other volume. Do not offer deletion through the analyser |
| Ordinary .lnk shortcut, Finder alias, cloud placeholder | A separate entry with special behaviour | Do not merge with the target by name. Do not run, do not parse the contents and do not fetch a thumbnail during analysis. For the cloud, show the local state and the provider |

Support combinations simultaneously. For example, for a clone with two hard names show two levels: the common stream of the two files, then the names of each. When removing duplicates, first merge the hard names of each file, then the common part of the streams.

### What the commands do

- **Properties** shows the application's card from the snapshot without accessing the disk. A request for fresh attributes is separate and cancellable. **Copy path** copies exactly the original name of the selected row, including an unavailable name with a mark of how old the data is.
- **On the map** highlights the chosen name in its own folder. For an external path, the "Scan the parent folder" button starts a separate analysis only on an explicit command. Returning keeps the previous map.
- **Show in File Explorer / Finder** opens the parent folder and highlights the given name, without running the file. If highlighting a specific link cannot be guaranteed, offer "Show the folder" with an explanation. Platform capabilities: [SHOpenFolderAndSelectItems](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shopenfolderandselectitems) and [activateFileViewerSelecting](https://developer.apple.com/documentation/appkit/nsworkspace/activatefileviewerselecting%28_%3A%29). The shell may request metadata and thumbnails on its own. Do not launch it on hover.
- **Show target** is available separately for a redirection. Before accessing the network, name the server and ask for an explicit action. Distinguish "Not checked", "Target missing", "No access", "Network unavailable" and "Loop". Choosing the target does not transfer the link deletion command to it.
- **Move to the bin** is available only for a specific checked path, with a separate confirmation. The shared sector itself and a group row do not have the command. Navigation buttons do not change the contents of a previously prepared operation.

### Completeness and freshness of paths

By default, open the names already found. For the rest: "2 of 3 names found. One more path is unknown". The reason may be a limited area, a closed folder, a change in the tree or an unavailable entry. Do not call an unknown path deleted. Count checked names and found but unavailable names separately. Do not show names from another access context without permission.

On NTFS, [all names through FindFirstFileNameW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findfirstfilenamew) can be requested for a chosen file. Bind the result to the verified volume, check the object and the parent path. Mark an external path "Not on the map". Do not add someone else's name to a group only because part of the path matches. On Mac, use the paths found by real volume and inode, and group clone streams separately. For an incomplete set, offer to widen the checked area. Automatic retrieval of all external APFS paths was not confirmed in these tests. For incoming symbolic links, the full list is in general unknown.

After a change of medium, of the parent, name, link count, permissions or redirection, mark the card as outdated. Withdraw the confirmation. If the path has been replaced, keep the old card for comparison, offer "Refresh" and do not move to the new object automatically. While the medium is disconnected, previously known properties and copying of text are available.

## Bin and consequences

The confirmation always shows the specific path or an expandable list, the object type, which paths will disappear from the current folders, what will remain and what is unknown. First the consequences for the data, then the space estimate. The bin on the same volume usually keeps the data. An estimate after final deletion is not a promise of immediate release.

| Choice | What must be clear before the command |
|---|---|
| One of two paths of a hard link | "Only disk.vhdx will be moved to the bin. The file will stay available through D:\Projects\Archive\base.vhdx. Its 8 GiB will remain even after this bin entry is emptied". Moving a name to the bin may keep the number of names |
| All known paths | "2 of 2 names selected. The file will become unavailable in the original folders". If only 2 of 3 are confirmed, report the remaining name, even if its path is unknown. Do not promise release when there are other links |
| Symbolic link, including a broken one, or a confirmed ordinary junction | "The link … will be moved to the bin. The target … will stay where it is". For relative links, the move may change how the path resolves until it is restored. Without confirmation that the entry itself can be handled safely, the action is unavailable |
| Link target | Show its own path and the known incoming links that may stop working. Explain that the list is limited. Do not select the target automatically for an operation on a link |
| Folder with an external link | The folder itself is moved with its contents and link entries. External targets are not included. If the target is selected separately as well, stress this in the confirmation. On an unknown mount point or an unchecked part of the tree, stop and offer to refine |
| APFS clone | Name the separate files that remain, the possibility of shared blocks and snapshots. An estimate for the group cannot be obtained by adding up individual estimates |
| Local object of a synced folder | Separately "Free up space on this device" where the provider supports it and sync is confirmed. "Delete" may affect the cloud and other devices. Do not delete the cache by hand. When sync is uncertain, do not perform a risky action |
| Network, flash drive, bin unavailable or its use not guaranteed | "A safe move to the bin is not confirmed on this source". Leave viewing and showing in the shell. There is no automatic irreversible deletion |

### Group operation

1. Separate the actual commands on names from the data calculation by ID. Remove a repeat of one selected name, including its short spelling. Two different names of one file may require two commands. For a selected folder and a file inside it, remove the duplicate command, but take the inner file into account in the consequences. Do not expand a folder through links.
2. Take into account all selected names of each file, including those inside selected folders. Compare with the number of names according to the OS. Separate paths outside the selection, known incoming links, cloud items and unknown areas. When local, network and synced objects are mixed, split the confirmations by consequences. If some part cannot be processed, let the user explicitly review the set.
3. Before execution, check again the source session, its identity, the chain of parents without following links, the specific name, ID, entry type, target, the presence of new dependencies and the availability of the bin. A check by path before the shell call does not by itself rule out a later substitution. If safe execution cannot be confirmed, refuse to do it. A changed selection requires a new confirmation.
4. On cancel, stop issuing new commands. Keep a separate outcome for each path: "Moved", "Not done" or "Result unknown". Do not promise that the group is atomic. If the connection is lost, do not repeat the command automatically. Do not treat the disappearance of the original name by itself as confirmation of the bin.
5. After the operation, read again the changed folders, shared groups, ancestors and the OS readings. Do not record the contents of the bin in the "Freed" category. On restore, do not overwrite an object that has appeared at the old path. Restoring through the standard bin and a check afterwards are enough for the first version.

## Access and retry

| Situation | Offer to the user |
|---|---|
| Windows, refusal to read the metadata of a local folder | Show the path, the operation and the system code. "Try again" and, by a separate command, "Read again as administrator". Explain the scope of the UAC request, do not elevate the whole interface, do not change the ACL or the owner |
| macOS, possible application restriction | "Check permissions" with a jump to [Privacy & Security](https://support.apple.com/guide/mac-help/mchl211c911f/mac). First the suitable access to files and folders, Full Disk Access only when needed and with an explanation of its scope. EPERM by itself does not prove the reason. If the OS requires a restart, warn about it |
| Access refused again, the user declined or system protection applies | Keep the available part of the map and an explanation. Do not loop the requests and do not promise that elevation will help |
| Network, locked volume, missing target, CRC, busy file, read-only medium | Offer separately, depending on the situation, signing in through the OS, unlocking, checking the path, a retry or stopping. Do not show a universal button for granting permissions |
| Viewing is available, changing is forbidden | Leave navigation and properties. Explain the limit on the operation. Permission for extended reading does not give consent to change files with elevated rights |

## What has been checked

- **Windows.** On Windows 11 under an ordinary account, a specific test object was passed to IFileOperation. A bin entry was obtained and restored through MoveItem with an ID check for one hard name, a junction and a folder with a junction pointing outside. The target control file kept its ID and size. Creating a symbolic link was not permitted, code 1314. On a programmatic refusal from PreDeleteItem, the code of the operation and of the specific item was E_ABORT, and the GetAnyOperationsAborted flag remained 0. This is a cancellation by the handler, not a press of a system button.
- [Microsoft requires checking the cancellation indicator regardless of the overall result](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperation-getanyoperationsaborted). In [PostDeleteItem](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-postdeleteitem) a successful move has a bin object. These signals arrive after the operation. [The indicator of an attempt to use the bin](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/ne-shobjidl_core-_transfer_source_flags) by itself does not guarantee that the bin is available. The tested method does not prove safety for all sources.
- **External NTFS paths.** Among 42,647 files of the system Manifests folder, 590 have more than one name. 1,180 paths were obtained, 590 of them outside the folder. The volume and ID matched for all. The total time of 590 enumerations was about 337 ms, median 0.54 ms, p95 0.79 ms. This is one series on this PC, without the time of selecting and checking paths. Requesting the missing names on selection is recommended. In the bin test, the short spelling of the NTFS parent folder differed from the full one while the identity was the same. A difference in strings does not prove that there is a second link.
- **Mac.** On the test Mac, a hard name, a relative symbolic link, a broken link, a directory with an external link and an APFS clone were moved and restored through [FileManager.trashItem](https://developer.apple.com/documentation/foundation/filemanager/trashitem%28at%3Aresultingitemurl%3A%29). The volume, inode and type in the bin were checked. The return was made from the obtained address without replacing an existing path. A hard name in the bin still has two names of one file. With reading of an own test folder forbidden, EACCES was received; after the mode was restored, reading succeeded. A similar check of the Windows ACL was done earlier.
- **Selection model.** 18 control cases, including 24 orderings of a nested set. This is a check of the rules on input data, without system actions.

No user files were moved and no bins were emptied. Separate temporary sets were created to check the operations. In the real system folder only metadata was read. Not checked: manual restore through the OS interface, highlighting of links in File Explorer and Finder, UAC and macOS permissions in a finished application, active substitution during an OS call, a full bin, network and cloud deletion.
