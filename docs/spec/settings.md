# Disk analyser settings

Stage 1 · proposal for Windows and macOS · [Register](requirements.md) · [Main window](interface.md) · [Build checks](acceptance-checklist.md)

The goal is to open the program and choose the needed disk with one click. At the first start the disks and the folder choice button are visible at once. Settings open from the gear. A separate setting is needed if the user may have a lasting reason to change the behaviour.

## One window

| Row | By default | Other options | When it takes effect |
|---|---|---|---|
| Theme, beside the language | As in the system | Light, dark | At once in the whole window, its title bar and menus. "Reset settings" does not touch it |
| At start | Show the disks | System disk, last disk or folder, choose a disk or folder | The next start without an explicitly given path |
| Load on the computer | Automatically | Reduced | For new requests, including during a scan |
| Update the map after a scan | On for an open map of an internal disk | Off | At once for the available map. Manual update remains |
| Size units | As in File Explorer or Finder | The other count: by 1,000 on Windows, by 1,024 on a Mac | At once in all sizes, without reading again |
| "Open in DiskEye" in the folder menu, on Windows | Off | On | At once in File Explorer. It is kept in the registry of the current user, not in the settings file, and "Reset settings" does not touch it |

The path selection fields and connection permissions appear when needed. The OS choice, the example situations and the ready paths in the mockup serve to check the behaviour. In the application the user chooses a real folder or disk. Each change has a short label with the result. Saving is immediate, without a restart. Closing the settings and Esc return the focus to the main window. Esc in the settings does not stop the scan.

## How to start a scan

| Condition in order of priority | Result |
|---|---|
| The user has already chosen a disk, dragged in a folder or cancelled a pending start | Old replies lose their force. Do not open a second source when the settings or the volume list finally arrive |
| An explicit path is passed through an argument, File Explorer or Finder | Open only this path. If it is unavailable, explain the reason. Do not start the saved disk in parallel |
| "Show the disks" | Show the window at once. Sources and free space appear independently. Do not start a scan, wait for a one-click choice |
| "System disk" | Determine the current system volume, on a Mac show one startup group. Do not tie it to the letter C: or the name Macintosh HD |
| "Last disk or folder" | Take the last explicitly chosen root of a successful start. If there is none, show the disks. Do not guess from the OS history |
| "Choose a disk or folder" | Show the saved path. Allow replacing it with the currently open folder or choosing another. Without a confirmed path the scan does not start |

"Last" refers to the choice of source. For example, D: was chosen, during the scan the user went into Projects, then into Atlas. At the next start we scan D:. If Atlas was chosen as the source right away, we scan only Atlas. Consider a start successful after the first confirmed reading of the root, including an empty folder. Do not change the saved root on viewing properties, navigation, an error, an automatic start or a one-time external opening. Remember it between starts only with the "Last" mode on. When turning it on, use the last suitable choice of the current session, if there is one.

The check of the assigned source runs independently of the general disk list. When replacing the source in the settings, an ordinary cancellation of the choice keeps the previous target. If the user has not yet chosen a first target, show "Choose a disk or folder". Leaving the window without a choice leaves automatic scanning off. Changing the start mode does not start a scan in an already open window.

### If the path has changed or requires a connection

- **The flash drive was removed.** "Disk not connected". Keep the setting, offer "Check again" and the choice of another source. A later connection by itself does not start a deferred scan.
- **A different disk under the same name.** "A different disk is connected". Check the stable attributes of the volume. If identity is not confirmed, leave a manual choice. The letter, label or mount path alone cannot be relied on. When the letter of the same verified volume changes, show the current path.
- **The folder was replaced with a link or mount point.** Do not enter the saved path blindly. Show the change, the path and the known target. Offer to choose the source again. Take redirections among parents into account.
- **Network.** In the "Last" mode, show the address and the "Connect" button. For a specific pinned path, separately offer "Connect to … at start", off by default. The consent covers one resource and the current user. Do not carry it over when the path, account, device or the assigned resource of a network drive letter changes. Do not store passwords. Until an explicit action or a valid permission, exclude requests for size, icons and server addresses. On refusal, do not switch to another disk.
- **No rights, the volume is locked or the cloud is unavailable.** Show the reason and a suitable action. Do not call UAC, do not open system settings and do not download content automatically. For a cloud source, use only the available local metadata. In case of doubt, offer a manual check.

## Load and update

**Automatically.** Apply the [load tuning rules](parallelism.md) by device, delays, power, OS mode and heating. A change of power does not restart the scan. Entering a folder keeps [its priority](focus.md). Do not require the user to know the number of processors or the drive type.

**Reduced.** The proposal for checking on a prototype is one new read operation at a time per physical device, without a trial increase of parallelism. For an HDD, where the limit is already one, check short yields between batches under competing load. Do not promise a gain without measurements. Response to input and cancellation remain a priority. No change of the OS power mode. With a stricter system restriction, that one applies. Leaving the mode restores gradual tuning without a jump in load.

**Update.** The switch concerns the time after the primary scan. Both positions keep the early map, the tracking of changes during the scan as far as the source allows and [holding the sector under the cursor](dynamic-map.md). On a removable and a network source, manual update is available by default after the scan. Do not connect the cloud for reconciliation. For an inactive map, keep the snapshot time. When saving energy, postpone optional background reads and show "Automatic update paused". The position of the switch is preserved.

When update is turned off, stop new background requests and show the time of the last consistent map. When it is turned on or resumed, check the continuity of observation. If events were missed, mark the map as stale and offer "Refresh". Check paths changed after the program's own operation and the safety of commands regardless of the switch. Pressing F5 or ⌘R updates the branch, Ctrl+F5 or ⌘⇧R the source.

## What to leave in the main window

- The list next to the map is visible while there is enough width. Remember manual hiding and the chosen width. On a temporary narrowing, hide or move the list without overwriting the user's choice. When the monitor changes, return the window to the visible area.
- Colour helps compare the shares in the open folder. Label the calculation base at the scale. A theme change follows the system. The icons for links and skipped items are visible in both themes. Do not offer separate palettes yet.
- Units change the labels in all areas, including the balance, the properties and the space estimate. By the owner's decision of 30 December 2026, sizes are counted as in the system's file manager, so that the numbers match. On Windows GB is 2³⁰ bytes, three significant digits, the remainder is dropped, as in File Explorer. On a Mac GB is 10⁹ bytes, as in Finder, the other option is GiB, 2³⁰. In the details, keep the exact number of bytes. Calculate angles and shares from the original values. Show a small non-zero amount in smaller units.
- The map view mode, the "Refresh" command, a repeated read with rights and the choice of another disk are available where needed. Explain the load limitation in the status. Do not put the number of threads, timers, scan depth or cache limits into the settings.

## What to save

Save four parameters locally for the user, the window position and size, the visibility and width of the list. For the chosen start mode, store the minimal data of only one source and the permission for a specific network connection, if it was explicitly given. The storage area must work without administrator rights and without writing next to the application. When the mode changes, delete the unneeded binding. Do not save the history of viewed folders, the disk tree, access to extended reading, the deletion queue, action confirmations or a password. Maps live in the session. When memory is short, an inactive map may remain as a summary.

"Reset settings" restores the four initial values, clears the binding and the network permission. It does not interrupt an active scan, does not clear the map and does not move the window. "Undo" restores the previous parameters from memory until the next edit, without automatic connection to the network. After the settings window is closed, the reset cannot be undone. The [deletion](deletion.md) rules, the visibility of skipped items, the ban on following links on its own initiative and the source checks always apply.

Reading the settings does not delay the first window. If saving is unavailable, keep the changes in the session with the label "Settings apply until you quit" and the possibility to try again. Turning off a previously saved automatic start must not be promised after a failed write. If it remains on the disk, warn about this explicitly. Check the version and the values, write as a whole, keeping the last intact version on a failure. With a damaged binding, an unknown format or doubt about consent, start with the disk list without connecting. Do not replace an unsupported new file version automatically.

## Scope of the check

In the mockup the following have been checked: change of modes, target selection, priority of an explicitly opened folder, replacement of a flash drive, network failure, one-time connection, reset and undo without network consent, manual update, change of units, energy saving, keyboard and return to the saved state. Horizontal layout was checked in 490 combinations of width, platform, scenario and start mode from 320 to 1024 pixels. Placeholder data illustrates the result. For "Last" the examples set a previous source. The mockup makes no access to disks or the network. System dialogs, storage, actual load and calendar start time are checked on a build by the [checklist](acceptance-checklist.md).
