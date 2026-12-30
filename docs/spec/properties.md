# Properties of a file, folder and link

Stage 1 · a proposal for Windows and macOS · [Main window](interface.md) · [Space accounting](space-accounting.md) · [Paths and actions](link-actions.md) · [Deletion](deletion.md) · [Checks](acceptance-checklist.md)

## Opening and returning

"Properties" opens by a command on a row, a sector or a specific path in "Shared data". In a wide window the card takes the place of the list on the right. In a narrow one it opens over the map with a "Back" button. The choice is kept even if the cursor is already over another folder. Hovering does not start size refinement, a target check, opening the shell or a request for rights.

First show the name and type, the full path in large type with wrapping and the known size. If a number needs an explanation, put the reason next to it. "Details" expands the time of the check, volume, file system, number of names, identifiers, additional streams and the last error, if they are known. The path can be selected and copied. In the examples, the Windows and macOS switch is needed only to choose the situation.

For a specific path, "On the map", "Show in File Explorer" or "Show in Finder" are available. If the entry cannot be highlighted, offer "Show the folder". For a path outside the scan, keep the label "Not on the map". Going beyond the source requires a separate action. Returning restores the folder, the selection and the list position. If the sector has moved, find it by its link to the selected object. A neighbouring sector under the old point must not be selected.

## Which numbers to show

| Label | Meaning |
|---|---|
| File size | How much data a program sees when reading. Output separately when the value differs from the space on disk or matters for the cloud |
| On disk | Known local allocation. For an estimate, put "≈" and explain the reason |
| Counted in Atlas | How much is added to the size of this folder. If the data is counted higher up, state the exact place on the map next to it |
| Found | The already counted part of a folder. Show the number of skipped items and the path to each of them |
| Only this file's | The known part that the OS attributes only to the file. Output separately from the estimate of what would be freed |
| Will be freed at once / After the bin is emptied | A forecast for the selected paths. State the conditions and bounds of the estimate. Label an unknown value "Unknown" |

Matching sizes without a useful difference can be merged. Zero is acceptable when it is known. If information is still arriving, write "Calculating…". If it cannot be obtained, show the reason and the available action.

## Eight situations for checking the interface

The examples are conditional. For the local calculation, the bin of the same volume is assumed. The numbers relate to file data without the cost of service records. In the clone example the shared stream is confirmed and the files have no other data.

| Example | What is visible at once | What can be found out |
|---|---|---|
| Windows · media.pak | "One file, two paths". 8.9 GB on disk. 0 B counted in Atlas | The paths `C:\Projects\Atlas\media.pak` and `C:\ProgramData\Atlas\media.pak` meet at C:. In "Shared data" 8.9 GB are counted once. A change to the contents is visible through both names |
| Windows · Latest | "Symbolic link". The link records `Build`. The computed path `C:\Projects\Atlas\Build` is shown | "Check the target" reads the information separately. In the example 6.4 GB are found. The link stays selected. The folder and its contents are kept when the link is deleted |
| Windows · Test.vhdx | "File size 48 GB" and "3.2 GB on disk" | The empty areas of a sparse file take up no space. 3.2 GB are counted on the map |
| Windows · Users | "74.6 GB found" and "1 folder skipped" | Show `C:\Users\Guest\Documents`, the reason, how to get the right to read and how to repeat the check. On a refusal the known part of the map stays available |
| Windows · Archive.zip | "Only in the cloud". The file is 5.2 GB. 0 B on the device | In this example OneDrive has no local copy. Deletion will affect the cloud and other devices. Checking the card must not download the file |
| macOS · Master.mov and Cut.mov | "Two different files". The data is shared, edits are independent | 12 GB are counted once in Movies. In the details, different file IDs and one stream ID. When one file is selected, the second remains |
| macOS · Scene.mov | "≈ 4.2 GB on the map". Part of the data may be shared | "Refine size" gives 1.1 GB for only this file's. This does not establish that the other blocks are counted twice. The map stays the same. The forecast after emptying is unknown |
| macOS · Audio.wav | "2 of 3 found". The third path is unknown | When both known names are selected, the file will stay available through the third. The name and location of the third path are unknown. The map does not extend beyond the boundary of Movies |

For cloud folders on both OSes, show the provider and the known sync state. With an uncertain state, hide risky actions. For a local synced copy, explain separately deletion from the device and deletion in the cloud. The rules for mount points, junctions, aliases, combinations of several link types and unchecked targets are collected in the [description of links](link-actions.md).

## What changes during a scan

1. Show what is already found at once. A "Refine size" request concerns the selected entry. If the request is delayed, the user can return to the map. A late answer relates only to the original object and volume session.
2. If a sum changes, keep the old and the new side by side with a short reason. For example, "Atlas had 8.9 GB, now 0 B. Found a second path. The file is counted in the shared data on C:". When data moves between branches, the disk total does not grow because of the move itself. Keep the selection and the [anchoring under the cursor](dynamic-map.md).
3. If only the number of bytes belonging to one file has become known, update the "Only this file's" row. Do not subtract the difference from the map without proof of a repeat. On an error, keep the former estimate with the reason.
4. On a path substitution, a volume change or a change of links, withdraw the confirmation. Show "The data has changed" and "Refresh". When the medium is disconnected, keep the time of the last check, viewing and copying of the path. Reconnecting under the same letter does not confirm identity.

## Preliminary calculation

"What happens on deletion?" opens a calculation for the current path. Other names are unselected by default. In calculation mode, specific paths are marked. Viewing properties and navigation do not add names by themselves. With an empty selection, offer to select a path. In the examples, closing the calculation resets the trial selection. The sector itself has no delete command.

First list the remaining paths and explain the consequences for the target or the cloud. Then estimate the space. If a hard name remains, the file data is kept even after the bin is emptied. If all names are selected, count the data once. With snapshots present, the exact gain may be smaller. Do not apply the calculation for the local bin to the network and unconfirmed operations. A real action requires [a separate confirmation and a repeated check](link-actions.md).

## What has been checked

The interactive examples went through a change of path, selecting one, two and zero names, the unknown third path, a target check, an access refusal, a retry, size refinement and restoring the selection. Toggling a checkbox with the space bar and the light and dark appearance were checked. For the eight examples, the absence of horizontal overflow was checked at widths of 320, 375, 540, 608, 650, 736 and 1024 pixels. All data is simulated. Work with the file system, access, the shell and the bin remains in T04, T10 and T11.
