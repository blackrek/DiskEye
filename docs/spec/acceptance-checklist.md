# Final acceptance checklist

A template for checking a build. All marks are initially empty. Research measurements serve as initial data. Make a separate copy for each OS and build. Verify the contents against the [requirements register](requirements.md) and the [scenario matrix](failure-matrix.md).

| Field | Fill in during testing |
|---|---|
| Build, date, tester | |
| OS, version, architecture, processor, RAM | |
| Device type, connection, file system, data volume, number of names | |
| Permissions, power, OS mode, background tasks, cache warm-up | |
| Scan mode and set of requested attributes | |
| Log, defects, result and limitations | |

Put a mark after an actual check with confirmation. For a fault or blocker, leave the item empty and make an entry in the log. For an inapplicable item, state the reason. Check proposals and numeric guidelines taking into account the agreed scope of the version. Record repeat runs separately.

## Checks after the [combined prototype](../guide.md)

- [ ] At start, the disks and a folder are in the centre. The top bar appears when reading starts. At the root of a volume, used and free space are visible according to OS data; in a folder, its name and size. Check the sector labels on window changes, long names, hover and HiDPI.
- [ ] From a file, go one and several levels up, open the hidden parts of the path, press the side mouse button and go above the original folder. Check the list mode and the compact window.
- [ ] **ACCESS-01, ACCESS-02** · Check one folder and the whole list. Cancel the UAC prompt, then check a real confirmation and the remaining bans. On Mac, check the trip to settings, a change of permissions and the scenario with a restart. Verify the paths, shared accounting, the absence of following redirections and cancellation on a change of source.

- [ ] **PERF-05** · Repeat the failure checks with a real flash drive on each OS before the first write, with an open directory and after completion. Connect another volume under the former letter or path. Rule out mixing of data. Distinguish an unread folder from an empty one.
- [ ] **PERF-03, PERF-05** · Analyse the growth of the Windows working set over 40 cycles. Measure live allocations, private memory, handles and all helper processes. Where possible, use existing logs, small temporary data sets and builds without repeated writes to media.
- [ ] **LINK-02, LINK-03** · Feed one set of names with different sizes in several orders. Before the check there is one disputed file and zero contribution; after consistent OS responses, one contribution in the common folder. On a substitution, disappearance, refusal or timeout, show the reason. Check replacing the parent with a link and disconnecting the media during reconciliation.
- [ ] **LINK-04** · Identical names in different folders can be told apart. Check long paths, unusual names, several pages and going back. Manually check the full path in the clipboard and that exactly the chosen name is highlighted in File Explorer or Finder. Make sure that when the frame changes under the cursor, the action does not move to another file.
- [ ] **PERF-02** · In a visible window, compare timer intervals, input delay, frame preparation and display. Repeat under background load and with the source disappearing. Analyse separately the 505 ms pause on Windows. Responses to WM_NULL do not replace the input check.
- [ ] **PERF-04, PERF-05** · Record separately the times of the scan, the reconciliation and the closing of helpers. Stop a hung reconciliation and start another source. Keep the partial result and exclude late responses from the new session.

## Test machines and end-to-end checks

- [ ] T01. Check launch without installation, with ordinary permissions and without a network on Windows 10 x64, Windows 11 x64, macOS 26 and 27 on Apple Silicon. For each run state the exact build and architecture. Check passing a path from File Explorer and Finder. Repeat with the [settings](settings.md) of all four start modes, slow reading and with a read-only application directory.
- [ ] T02. Go from a cold start to entering a still-growing branch, returning, changing disk, refreshing, cancelling and exiting. Check entering before, during and after a change of scan order. Measure the moment of first input, of the first useful frame and the result of a click. Check the menu, keyboard, scaling and several screens.
- [ ] T03. On a local SSD and HDD, repeat the same data set with a warm and a cold cache. Verify the number of names, shared data and reasons for skipped items. Record the time, parallelism, peak memory and idle load. Compare launch conditions separately.
- [ ] T04. On test NTFS and APFS, verify sizes known in advance for ordinary, compressed and sparse files, additional streams, clones, links and snapshots. Compare the map with OS data within the same limits and explain discrepancies. In [properties](properties.md), check the moving of size when a second name is discovered and APFS refinement without a false shrinking of the map. Switch files before the response arrives. Checked in the prototype. Still remaining: APFS snapshots, partly shared blocks after edits, quotas, obtaining the first NTFS stream after the check, refusal and cancellation during refinement. Also check access to the balance with no skipped items on a real separate volume.
- [ ] T05. Check real FAT32 and exFAT, a flash drive, an external HDD, a hub and replacement of the media. Confirm correct behaviour without a stable ID. For physical disconnection, use dedicated media with no valuable data and no active writes.
- [ ] T06. On a test SMB share, check a quota, an unavailable server, a VPN drop, a change of user and return after sleep. Make sure that opening a local map does not initiate network reading.
- [ ] T07. On an isolated cloud data set, check local, offloaded, partial and pinned objects with the network available and off. Compare the status, local bytes and traffic before and after. Rule out unintended downloading of contents.
- [ ] T08. On Windows and macOS laptops, check battery, mains power, a change of OS mode, sleep and a docking station. Check the load limiting and recovery after a mode change. Simulate the dangerous overheating signal.
- [ ] T09. On both OSes, check loss of events, including overflow of the Windows buffer and a gap in the FSEvents history. Compare the updated map with an independent repeat scan after things stabilise.
- [ ] T10. Check granting, refusing and revoking permissions, UAC, returning from macOS settings. Make sure that permission to read does not extend the right to change. Repeat the check in a targeted way. Verify the path of the skipped item, the reason and that the found part is kept on a refusal. A real check of C through the helper has passed. In the final window, check cancellation, confirmation and a slow VSS response. On the test Mac, reading of metadata has been checked once. In the application launched from Finder, check a retry after full access is granted and revoked and, separately, a refusal at the first request. Check separately a launch without a path, choosing Data, "My folder", cancelling a wide scan and the number of system prompts. Checked with full access through Launch Services. Check the new modes on a clean profile and after a restart.
- [ ] T11. On temporary data, confirm showing exactly the chosen name in the shell, going to the target, the bin and cancellation. For an unsupported operation, the target must remain intact. In the calculation, go through an empty selection, one name, all names and two out of three. Verify the remaining paths. Check that viewing the target did not add it to the selection. Check substitution and interruption during a write by simulation. For a [group](deletion.md), verify the commands, outcomes by path, recalculation of branches and the balance after restoring from the bin.
- [ ] T12. On a tree of two million files or more, check peak memory when replacing a large branch, switching between two volumes, restoring a hidden window and running short of memory. Check the summary of a disconnected disk and the absence of a hidden repeat scan. For compacted names, rename and delete the first entry of a group, check all neighbouring names, their IDs and action targets on a version change, cancellation and sorting. A full queue must allow work to continue without mutual waiting.
- [ ] T13. Reproduce driver delays and errors on a test machine with controlled failures. While waiting on Backup, hover over Photos. The Photos path, the Backup request and the timer are visible at the same time. Check skipping one branch, cancelling the whole pass and the absence of outdated results after the call returns. A retry is available without a double request. The affected totals are updated, the open folder is kept. Do not damage a real disk.

## Log of deviations and repeats

| ID | Conditions | Expected and received | Status | Log or defect | Repeat |
|---|---|---|---|---|---|
| | | | | | |

## Requirements and target figures

A slice of register 0.17. SAFE-05 and SAFE-06 are deferred for group operations. In 1.0, check the refusal of unsupported actions, the protection of the chosen folder's contents and the absence of a repeat when the outcome is unknown. [Version scope and measurement rules](v1.md). In the items below, the status "Accepted" refers to the decision about behaviour. Confirmation in a build is marked only with a tick.

- [ ] **UI-01** · Accepted. The window appears and accepts commands regardless of obtaining the volume list, metadata, permissions and network responses. No waiting for input/output in the interface, including icons, context menus and path checks.
- [ ] **UI-02** · Accepted. The object, current operation, waiting time, last successful result, number of skipped items and available actions are visible. If the amount of work is unknown, do not show a completion percentage calculated from bytes.
- [ ] **UI-03** · Accepted. The user can interrupt a scan, change the source, explore areas that are already ready, resize the window and close the application. Changing the source does not wait for an old OS call.
- [ ] **UI-04** · Accepted. Waiting, partial result, stop on command, disconnection, errors and an outdated result can be told apart without relying on colour. The old map stays visible while it is being updated.
- [ ] **UI-05** · Accepted. Check the short [labels](interface.md) for matching totals, a discrepancy, an access refusal, links and cloud. When the totals are equal, there is no "Not on the map · 0 B" row. When a non-zero difference rounds away, change units. Skipped items, paths and the consequences of deletion are kept.

- [ ] **SAFE-01** · Accepted. Analysis reads metadata. Do not download the contents of cloud files, do not change ACLs or system settings, do not start a check or repair of the media.
- [ ] **SAFE-02** · Accepted. Before a change, verify the source, path, type, object identity, link target and consequences. An old command is not applied to a new object. Do not perform a postponed deletion on reconnection.
- [ ] **SAFE-03** · Accepted. The bin by default. If it is unavailable, cancel the operation with an explanation. Do not replace it with irreversible deletion automatically. Different warnings for a link, a target and a synchronised object.
- [ ] **SAFE-03** · On a dedicated test volume, check cancelling two commands, restoring from the bin and separate deletion without it. Check an unavailable and a full bin, replacement of the target, a change of volume and changes inside the folder during confirmation. Make sure that other hard link names and the target of a symbolic link are kept. Check that a repeat deletion is blocked when the outcome is unknown.
- [ ] **SAFE-04** · Accepted. A result without a connection to its media is available for viewing. Forbid actions on the media until its identity and the freshness of the data are confirmed. Verify the result of an interrupted write separately.
- [ ] **SAFE-05** · Deferred. Build the [group confirmation](link-actions.md) on the specific names and consequences for the whole set. Exclude nested commands and repeated selection of the same name, keep different hard link names. Check the parents and that the links are up to date. Show the result for each path, including an unknown outcome.
- [ ] **SAFE-06** · Deferred. When [deleting a group](deletion.md), process one command at a time. On a stop, refusal or lost confirmation, stop issuing new commands. Distinguish a refusal, an unknown outcome and "Not started". A change in the composition or scope of the action requires a new confirmation.

- [ ] **OS-01** · Accepted. The [target systems of version 1.0](v1.md) are Windows 10 and 11 x64, macOS 26 and 27 on Apple Silicon. On each, check launch by an ordinary user and the main scenario. State the exact builds and limitations in the test results.
- [ ] **START-01** · Accepted. One compact utility, fast launch, with no splash screen, mandatory installation, account, telemetry, permanent service or mandatory index.
- [ ] **START-02** · Accepted. By default, a list of disks with fill levels as they are obtained. A configurable start on the system, last or chosen disk or folder. A path passed in takes priority. There is no mandatory combined map of all disks.
- [ ] **START-03** · Accepted. Opening a folder by choosing it, drag and drop, a launch argument and integration with File Explorer or Finder. Connection and disconnection without a restart.
- [ ] **START-04** · Accepted. Visible disks are available in one click in the [disk bar](interface.md). First remove secondary labels, then move into "More" only what does not fit. The active volume is always visible. Check width changes, long names, late responses and disconnection under the cursor.
- [ ] **PREF-01** · Accepted. [Settings](settings.md) in one window. By default the disk is chosen manually, the load is automatic, the active local map is updated and the units are those of the system file manager. Changing the load, updating or units does not restart the scan. Manually reducing the load does not cancel OS restrictions.
- [ ] **PREF-02** · Accepted. [Saving settings](settings.md) for the current user without blocking the window. Store only the necessary source. Show a failure to save explicitly. On a reset or a damaged binding, rule out an unprompted launch and network connection.

- [ ] **MAP-01** · Accepted. The rings show nesting and share of space. The centre holds the name and size. Show free space and data still being counted separately. Large branches are visible before the scan ends.
- [ ] **MAP-02** · Accepted. Check the expanding of small items, their total and count. Point the cursor at the edge of a growing sector. The target stays under the cursor, the other branches are recalculated. After the pointer leaves, the map matches the latest data.
- [ ] **MAP-03** · Accepted. Resizing by dragging with redrawing on the fly, maximising, HiDPI, light and dark themes, restoring the size and position within the available screens.
- [ ] **MAP-04** · Accepted. The [early map](dynamic-map.md) shows the first batches even inside one large directory. Fix the order by the parent's enumeration. During a long scan, change sizes about every 250 ms, keeping the target during interaction. Explain large corrections through shared data.
- [ ] **MAP-05** · Accepted. An [opened unfinished folder](focus.md) gets priority together with all its descendants. After the accessible part is read, automatically continue the rest of the queue, keeping the open view. Show the folder's readiness, the overall reconciliation and skipped items separately. Navigating back restores the context. If the folder disappears, go to an accessible ancestor with an explanation. Distinguish waiting, emptiness, a skipped item, zero contribution and unknown size.
- [ ] **MAP-06** · Accepted. Measure the angles over five batches. The hovered sector stays in place. The neighbours change. Repeat on the outer ring, for a row and for keyboard focus. During a press and with a menu open, hold the whole frame. A substitution or a change of scale cancels the gesture. Check the grouping thresholds and the absence of repeat reading.
- [ ] **MAP-07** · Accepted. Cross a gap, move to a neighbouring sector. The new target is held within the shown boundaries. After the pointer leaves, restore the exact shares and row order in one update. Check the menu and restoring the window. Disconnection and substitution withdraw commands at once. An old frame does not appear after moving into a folder.
- [ ] **MAP-08** · Accepted. [Colour shows the share of space](interface.md) in an explicitly stated area. On entering, recalculate the scale relative to the folder. On one level, equal shares have the same colour. Hover and focus show the number and the basis of calculation. Check a change of scale, unknown size and refinement of shared data.
- [ ] **MAP-09** · Accepted. Highlight links and inaccessible objects with different colours, icons and text. On hovering over a sector or icon, from the keyboard and on click, the link type or the reason for skipping, the path and details are available. Do not draw an invented size for an inaccessible folder. Check both themes and perception without colour.

- [ ] **NAV-01** · Accepted. On the sector and row of one object, verify the large path, sizes, share and number of files. Check keyboard focus, the link icon and a long path in a narrow window. The name and, on request, the full path are visible. Hover does not shift the circle and does not change the path of the open folder, the scan priority or the reading status. Check navigation to parents, opening a folder, going up through the centre, back and forward, including the side mouse buttons.
- [ ] **NAV-02** · On Windows and Mac, open the right-button menu on a file and a folder, on the map and in the list. Check File Explorer or Finder and copying the path. When the geometry changes, the target is kept. Press side buttons 4 and 5, check both directions of the history and the up arrow.
- [ ] **NAV-05** · In a narrow and a full window, check the tilt, a large file, Cyrillic text and a long path. The path and size are together by the cursor, visible at every edge of the window. For a grandchild folder, the ancestor is highlighted in the list. Repeat after scrolling past the row.
- [ ] **NAV-06** · Neighbouring folders have different skipped items. Verify the local count, the reasons and "Try all again". After the last refusal is fixed, the zero button disappears. Only the name and the size remain in the centre of the folder.
- [ ] **NAV-03** · Accepted. Esc stops the scan. F5 or Cmd+R refreshes the current branch. Ctrl+F5 or Cmd+Shift+R refreshes the whole source. Ctrl/Cmd+C copies the path. Backspace on Windows and Cmd+↑ on Mac go to the parent.
- [ ] **NAV-04** · On Windows and Mac, check a short list, 28 and 115 rows, precise trackpad movement, the system wheel step, dragging the scrollbar thumb to the end and back, resizing. The last row can be selected. Scrolling does not shift the map. On the start screen, check that the title and the blue button are readable at 100, 125, 150 and 200%. At the bottom, the statistics and right after them the "Not counted" button.

- [ ] **REF-01** · Accepted. A local rescan replaces the branch and updates the ancestors, shared data and linked names. Keep the results for different disks for the duration of the session.
- [ ] **REF-02** · Accepted. Before the scan starts, turn on monitoring if the source supports it. After the scan, auto-update by default for the active local map, with an option to turn it off. Update removable and network sources manually after the scan. Show how old inactive maps are.
- [ ] **REF-03** · Accepted. Combine notifications over 300 ms from the first signal. One pending update per area. Check for disappearance between enumeration and obtaining properties. If the journal is lost, mark the area as outdated and limit the number of retries. Under continuous changes, keep the map accessible.
- [ ] **REF-03** · When idle, check that there is no reading of directories and no redrawing. From a separate process, append 32 blocks to one file, move a large branch, change a hard link name, replace a file, add and remove a subtree. Verify the adjacent names and the number of reads. Simulate loss of notifications. There must be no full scan. Check a change of source, active system volumes, power saving mode and prolonged writing of logs.
- [ ] **REF-03** · Experiment with an adaptive interval. During a series of changes, check that an update happens even without a last signal after a pause, then the return to the usual interval for a single operation. After two refusals in one branch, check an accessible neighbouring folder and the restoring of access after 10 s when there is a deferred signal. Without a signal there must be no repeat reads.
- [ ] **REF-04** · Accepted. The session version and the versions of dependent branches determine whether a result can be accepted. Publish moves, adjacent names, old and new groups of shared data and parent totals consistently. Keep the old branch when a local update is cancelled.
- [ ] **REF-05** · Accepted. When memory runs short, allow inactive maps to be collapsed into a clearly marked summary for the duration of the session. Before reading again, offer a choice of area. Do not connect to a source just to show a summary.
- [ ] **REF-06** · On both OSes, check a non-empty folder with a hard link name inside and a second name outside. Move to the bin, check the target, restore and separately delete without the bin. Repeat for symbolic links to a file and a folder and for a Windows junction. Compare skipped items, space according to OS data, the owner of the shared size and the counts. Check choosing a separate folder and a whole volume with a visible and an unavailable bin.
- [ ] **REF-06** · Delete two objects in a row without a manual refresh. Change a neighbouring branch outside the application with monitoring off. The current session is kept, there is no new scan and no changes in the neighbouring branch. Deleting from the card returns to the parent folder. On a partial refusal or loss of the volume, the application does not report success.

- [ ] **SIZE-01** · Accepted. Distinguish the logical size, the space allocated locally and the estimate of what would be freed. Account for compression, sparseness, shared blocks and snapshots. Unknown is not zero. Measurements of freeing on two OSes have been made. Check open handles, snapshots and the retention of blocks after deletion.
- [ ] **SIZE-02** · Accepted. Break down unaccounted space by reasons and paths. Separate known values from estimates. Do not attribute the remainder to access refusals. When the total exceeds the OS data, explain the discrepancy, do not draw a negative sector. The balance and a recheck of two names of one file have been checked. On C, refusals before and after UAC have been checked. With full access from the application, under ordinary permissions and without the two cloud roots, 28.27 GB remained not on the map. Check separately a volume with snapshots, refusal of snapshot enumeration and a change of the list after the scan. On the test Mac, two cloud branches with shared counting of repeats have been measured. After one-time access, 21.03 GB remained not on the map. Check the behaviour on a change of volume in the full build.
- [ ] **SIZE-03** · Accepted. Base the [disk balance](space-accounting.md) on the OS readings. Show separately the space available to the user, the reserve, the used space and the space accounted for in files. Compare only matching areas. When analysing a folder, do not calculate the remainder of the whole volume. Do not mix a preliminary, an interrupted and a completed map.
- [ ] **SIZE-04** · Accepted. The main map is by local allocation, stating which streams are covered. NTFS: refine additional streams without counting the main one again. APFS: for a full clone, exclude only a confirmed repeat of the main stream. Mark partly shared data as an estimate.
- [ ] **SIZE-05** · Accepted. [Properties](properties.md) distinguish the size by names, the size on disk, the contribution to the map, shared data outside the branch and the estimate after final deletion. When the total changes, show the previous and new values with the reason. Do not promise freed space when moving to the bin. Mark incomplete knowledge of external links explicitly. An estimate for one object, including a folder with shared names, has been added to the confirmation. For incomplete data we show the uncertainty.

- [ ] **LINK-01** · Accepted. Symbolic and hard links, junctions, cloud items, mount points and possible shared blocks are visually distinct. Do not follow redirections automatically. A broken link and an inaccessible target are distinguished.
- [ ] **LINK-02** · Accepted. Count the physical data of one file once per volume. On deletion, check names outside the chosen folder and the whole selection set. Show the known affected paths and the limits of knowledge.
- [ ] **LINK-03** · Accepted. Count [shared data](space-accounting.md) once in the nearest common folder of the known paths, regardless of scan order. The sector reveals the links; deleting the sector itself is unavailable. In child folders, keep the names visible, including branches with zero contribution.
- [ ] **LINK-04** · Accepted. [Explain every group](link-actions.md) through the link type and its properties. Show the specific full paths, found and unknown names, the reason for shared counting and the contribution to the size. Navigation to the properties of the chosen name, to its place on the map, and showing it in File Explorer or Finder.
- [ ] **LINK-05** · Accepted. Keep going to the link itself and going to its target apart. Viewing the target does not change the selection for deletion. Hard link names have no main path. Distinguish groups of clones from the names of each file. Mark external paths separately without expanding the original map or connecting to the network automatically.

- [ ] **ACCESS-01** · Accepted. Ordinary permissions at start. Do not interrupt the whole analysis on a local refusal. On request, explain the access and offer a suitable action, including UAC or macOS settings. If the user declines, keep the result.
- [ ] **ACCESS-02** · Accepted. Limit extended read access to the user's request and do not carry it over to deletion. Show the reason, the scope of the request, the result of the retry and the remaining limitations. Do not require elevation for media errors, an unsupported bin or a network sign-in.

- [ ] **WIN-01** · Accepted. Unicode and long paths. A universal scan without elevation. A fast NTFS mode with elevation is researched separately. Determine support for specific Windows versions after research.
- [ ] **WIN-02** · Accepted. On compatible NTFS, obtain IDs, allocation and tags without requesting short names. If the function is missing, continue the available enumeration and state the accounting limitations. Do not treat an inaccessible folder as a lack of support on the whole volume.

- [ ] **MAC-01** · Accepted. One boot disk for an APFS group, with details by role. Do not double count free space, firmlinks, hard links or full clones. Show the limitations with partly shared blocks and snapshots.
- [ ] **MAC-02** · Accepted. Show Finder packages as one group whose contents can be expanded. Count only the attributes returned. Handle long paths relative to parent directories and links among the ancestors of the chosen path.
- [ ] **MAC-03** · Accepted. APFS refinement. During the initial scan, keep the accounting of hard link names and full clones. Request the private size when a file or group is selected. Until refined, mark the uncertainty of shared blocks. Do not equate the private size with the space to be freed.

- [ ] **FS-01** · Accepted. Determine the capabilities on each source. Keep the original names, full IDs and parent context. Text may be normalised for search, not for confirming operations. If IDs are unreliable or local bytes cannot be determined, state the limitation explicitly.

- [ ] **CLOUD-01** · Accepted. Windows and macOS. Offloaded, local, pinned, partial and undetermined states, as far as the provider allows. The cache, synchronisation and the limits of the estimate are visible. Distinguish freeing a local copy from deleting in the cloud.

- [ ] **IO-01** · Accepted. Slow discovery, an HDD, damaged media, unplugging a flash drive and running into a network resource do not block the application. The area of the failure is isolated.
- [ ] **IO-02** · Accepted. Choose the number of concurrent operations from the device, the available resources and the observed delays. Do not fix measurements from particular PCs in every user's settings.
- [ ] **IO-03** · Accepted. Network only by explicit choice, with no automatic access at start or on following a link. For a previously chosen network source, offer a separate permission for automatic connection.
- [ ] **IO-04** · Accepted. [On both OSes, take into account the power source, performance mode, power saving and the available thermal signals](parallelism.md). When they change, reconsider the load without losing the map. Do not change system settings. The absence of a signal does not prevent launch, cancellation or scanning.
- [ ] **IO-05** · Accepted. [Read priority](focus.md) follows the last opened unfinished branch. Change the order of operations not yet started within the device limit. Keep current operations and results. Do not duplicate the scan and do not block the rest of the queue when there is no ready work for the chosen branch.
- [ ] **IO-06** · Accepted. A mixed scan on a fast local disk. For the first 250 ms spread the work breadth-first, then go deeper. Show the first data at once. Choosing an unfinished folder gets priority even before the switch. On slow sources, observe the device limit.

- [ ] **PERF-01** · Guideline. Repeat launch on Windows within 100 ms, on Mac within 150 ms. Cold start on an SSD within 500 ms. Measure separately the window, command acceptance and the first useful information.
- [ ] **PERF-02** · Guideline. Response to navigation over ready data within 50 ms. Indication of a cancel command within 100 ms without waiting for the OS. With a fast source available, first useful data in 1 s. With a slow one, a waiting status.
- [ ] **PERF-03** · Guideline. Executables up to 5 MB on Windows and 10 MB on Mac. Up to 20 MiB before analysis and a guideline of up to 250 MiB for 2 million files for the whole process. Tree memory and peak GUI memory are measured separately.
- [ ] **PERF-04** · Guideline. On the tested PCs, guidelines of 15 s for C and 16 s for Data in fast mode. Refine with the GUI, equal coverage and control measurements. Minimal activity when idle.
- [ ] **PERF-05** · Guideline. Check the peak when replacing a branch, switching volumes and updating geometry. Do not duplicate the full tree for each frame. Measure separately the index, the active snapshot, graphics and the cache of other maps. When memory runs short, do not silently lose results.

## Checking failures and transitions

For each case record the reaction delay, the last confirmed result and the recovery. Check separately the safety of data and the completion of background tasks.

### A. Launch, discovery and waiting

- [ ] **A01** · Windows does not return even the list of letters. Show the window at once, "Looking for disks", a timer and the choice of a known path. Allow input and drag and drop without waiting for the list. Do not declare that there are no disks.
- [ ] **A02** · The letters are there, the size request for D has hung. Show C and D independently. On D, "Requesting size", with no zero. Scanning of C starts immediately.
- [ ] **A03** · The icon, label, thumbnail, properties or shell menu hang. A system placeholder icon and the application's simple menu. Do not call shell extensions synchronously for the whole map.
- [ ] **A04** · An empty card reader, a DVD drive with no disc, a slow HDD spin-up. Distinguish "No media" from "Waiting for a response". Do not spin up all devices for the sake of the start screen, do not call up the system insert-disk dialog.
- [ ] **A05** · Autostart is set to a missing folder, a taken letter or a switched-off server. Keep the setting. Do not switch silently to a neighbouring volume. Show the source choice and a retry.
- [ ] **A06** · Launch with an argument holding UNC, a non-existent path or a link. Show the passed path before checking it. Check it separately from the enumeration of disks. For a link, distinguish the target from the link itself.
- [ ] **A07** · The user quickly chose C → D → C, the first C answered last. Each run has its own version. Accept the result of the current C only, including its counts and errors.
- [ ] **A08** · Repeated clicks on unavailable disks, all background workers busy. Do not multiply requests. Limit the number of hung jobs per source and in total. Keep an independent ability to serve a healthy local volume. If the limit is reached, show "Queued" and allow cancellation.
- [ ] **A09** · Choosing D: before a late read of settings, or cancelling the automatic scan. Do not start the saved source after a manual choice. When a path is passed, do not start the default source in parallel
- [ ] **A10** · In "Last" mode, a disk was scanned and then nested folders were entered. Remember the scan root. Check an explicit start on a separate folder, a one-off external open, a read error and a first launch with no history
- [ ] **A11** · The saved folder or one of its parents has become a link, or the network resource or user has changed. Do not move to the new target automatically. Do not use the old permission. Check that there is no network access before consent
- [ ] **A12** · The settings file is damaged, contains an unknown version or an incomplete address. The window is available, start from the list of disks. Do not start reading a source or connecting to the network. Do not overwrite settings of a newer version
- [ ] **A13** · Writing settings is forbidden or interrupted, or a reset is cancelled. Distinguish what is saved from what is in effect until exit. Check the warning about the old autostart, the integrity of the previous version and a retry. Going back after a reset does not restore the network permission

### B. Flash drives, external HDDs and changing media

- [ ] **B01** · Removal before the first result. "Media disconnected, scanning did not start". Do not draw an empty disk.
- [ ] **B02** · Removal in the middle of a scan. Stop the tasks for this media, keep the preliminary map and the last count. Do not swamp the user with an error for every folder.
- [ ] **B03** · Removal after completion or while viewing a nested folder. Keep navigation over the saved map and copying of the text path. Block opening, deleting, launching and other access to the disk.
- [ ] **B04** · Disconnection during F5 or an automatic update. Keep the last intact branch with a timestamp. During the first scan, the partial result is available.
- [ ] **B05** · Another flash drive got the same letter, label and size match. A separate record for the new media, a new analysis. Do not bind the old snapshot to the new letter. Reset the selection for actions and all confirmations.
- [ ] **B06** · The original flash drive came back under a different letter. Match the available volume and device identifiers. Offer a recheck at the new path. Do not trust the old state of the files.
- [ ] **B07** · There is no stable ID, the disk was cloned, reformatted or unlocked again. Treat identity as not confirmed even with a similar serial number. Require a new scan before actions.
- [ ] **B08** · A loose cable, the media appears and disappears many times. Combine notifications. Do not start a new scan for every event. After repeated faults, wait for manual continuation.
- [ ] **B09** · A USB hub with several disks is pulled out. Pause only the affected sources, do not lose their separate maps. The other disks are available.
- [ ] **B10** · The path became unavailable before the system notification, or the notification was lost. On the error, go to "Connection lost" and independently check the presence and ID of the device. Do not present an ordinary folder deletion as disconnection of the whole disk.
- [ ] **B11** · The media disappeared with a deletion confirmation open. Close the confirmation or make it invalid. After the original disk returns, check the file ID, type and consequences again.
- [ ] **B12** · The media disappeared after the delete operation was sent. "Operation outcome unknown". Never repeat a deletion automatically. After it returns, check the file and the bin, show confirmed, not performed and undetermined items separately.
- [ ] **B13** · Safe removal is requested while the analysis holds a directory open. Stop new reads, remove monitoring and release handles after the requests complete. Do not block removal for the sake of the cache and do not substitute for the OS permission to remove.

### C. HDD, damage and read limitations

- [ ] **C01** · The HDD responds slowly, but the counts grow. Show the current operation and progress. One thread per physical HDD by default. Do not treat slow progress as a breakdown.
- [ ] **C02** · Two partitions of one HDD, the user switches between them. A common work limit for the device. Priority for the visible request. Do not create a competing full scan.
- [ ] **C03** · A single CRC or I/O error or a damaged directory. Mark the path, code, stage and incompleteness. Warn of the risk of further reading, allow stopping. No cyclic retries and no automatic repair.
- [ ] **C04** · Errors repeat in different branches or access to the root is lost. Pause the whole affected device, keep what was found. In the model, the threshold of two consecutive errors is only an example. On an obvious loss of the device, stop at once.
- [ ] **C05** · An error while getting the next batch of a listing after a successful start. Do not treat the directory as complete. Distinguish a normal end from an error. Keep the objects already found, with a mark.
- [ ] **C06** · The disk is locked, not recognised, RAW or read-only. Show the specific state. For a locked one, offer the OS's standard unlock. For a read-only one, allow analysis. Do not offer formatting.
- [ ] **C07** · Permissions are missing for only part of the tree. Show the number of skipped items, the known paths and an action according to the reason. Do not request elevation for CRC, a network timeout or an empty drive.
- [ ] **C08** · The bin is unavailable, there is no space, the file is busy or protected. A refusal with a clear reason. Do not replace the bin with final deletion. On partial success, update only the confirmed results.
- [ ] **C09** · A driver call has hung, ordinary cancellation did not return control. The interface is detached from the request, the source is isolated. Do not endlessly start new tasks on top of a hung driver. Do not guarantee when the OS request itself will finish.

### D. Network and cloud

- [ ] **D01** · A dead mapped drive, DNS not responding, VPN off. At start, a neutral row without querying the size, name or remote icons. Connect only on explicit choice. Local disks do not wait.
- [ ] **D02** · A local folder contains a link to UNC, SMB, WebDAV or a mounted resource. Show the boundary and the recorded address without checking that the target is reachable. Do not initiate a connection or send credentials during a scan or on hover.
- [ ] **D03** · The server requires a sign-in, the password has expired, guest access is forbidden. One request at the user's initiative through the OS. Possibility to cancel. Do not store the password and do not repeat the sign-in automatically.
- [ ] **D04** · A break during scanning, NAS sleep, a Wi-Fi ↔ VPN switch. Pause the network source, the map is outdated. After recovery, verify the resource and recheck the branches that could have changed.
- [ ] **D05** · The network path is the same, but the server, DFS target, user or accessible area has changed. Isolate the old results, do not inherit actions. A new analysis with the current permissions.
- [ ] **D06** · The server reports a quota, the capacity of the whole storage or no size at all. "Available to the user" and "Found in the folder" separately. Do not attribute the whole server capacity to the open folder and do not show a false remainder.
- [ ] **D07** · Event subscription is not supported or file IDs are unstable. Show the limitations, the snapshot time and manual refresh. Do not merge objects by name and size.
- [ ] **D08** · A cloud folder with no local listing, the provider is off or synchronisation is paused. Postpone the scan, explain the reason. Do not treat missing information as zero and do not download files.
- [ ] **D09** · A file has become a cloud file, was changed remotely, is not synchronised or remains only in the cache. Check the state again. Keep deletion and freeing of local space apart. Do not delete the cache manually and do not offer to offload unconfirmed changes.

### E. Changes, resources and rare combinations

- [ ] **E01** · A file was moved across the boundary of an already read area. Verify both folders, count it exactly once. With an unknown rename pair, widen the area of the check.
- [ ] **E02** · A file is substituted by one with the same name and size, or a directory is replaced by a link. Do not perform an action on the old path. Determine the object again and show the consequences. If a substitution during the operation cannot be ruled out, refuse the dangerous action.
- [ ] **E03** · One of the hard links changes, the other branch is already read. Update all known names by volume and file ID, and the ancestors too. Notifications may arrive for only one name.
- [ ] **E04** · Buffer overflow, lost events, a mass project build. Mark the result as outdated. Group the changes. Repeat the scan of the whole affected monitoring area with an active subscription. Do not update the chart on every event.
- [ ] **E05** · The reading itself caused a notification, or the data changes continuously. Check for a real difference. Limit repeat passes. Show "Data is changing", let the user stop the updating. Do not loop F5.
- [ ] **E06** · Sleep during analysis, waking after a change of disks and network. Before applying old events, check the sources and the state of subscriptions again. Do not treat the sleep time as evidence of a fault.
- [ ] **E07** · A file or folder disappeared right before opening, the antivirus temporarily holds a file. Recheck the parent. Distinguish disappearance, a lock and an access refusal. Do not declare the whole media lost.
- [ ] **E08** · Millions of small files, extreme depth, a long name, Unicode, unusual letter case. Do not hang, do not truncate identifiers and do not mix up names. When memory is exhausted, stop the growth, keep a partial map and offer a smaller area.
- [ ] **E09** · A change of permissions while running, revocation of a macOS permission, a UAC refusal. Do not treat earlier accessibility as a current right. Show the limitation and continue with the accessible data. Do not automatically run the whole interface as administrator.
- [ ] **E10** · The screen scale, window size or sector position changed between press and release. Keep the action bound to the original object. Do not move the command to the sector that ended up under the pointer.
- [ ] **E11** · Several chosen folders are nested, contain shared names, clones or links to the outside. Remove repeated operations. Account for the whole deletion set and external links. Do not promise the sum of individual estimates of what would be freed.
- [ ] **E12** · The application is closed with an error active, a permission request or a disconnection. Do not require answers to a chain of windows. End the subscriptions and do not restart destructive actions at the next launch. Do not leave a permanent service.

### F. Power and load

- [ ] **F01** · On battery, the performance mode is chosen, then power saving is turned on. Honour the restriction, reduce the handing out of work without restarting or losing data. Show the reason
- [ ] **F02** · The charger is connected, power saving stays in effect. Do not raise the load automatically just because of the connection
- [ ] **F03** · Charging drops out and returns, duplicate notifications arrive. Lower at once, raise after things stabilise. Do not multiply rescans and notifications
- [ ] **F04** · There is no mode API, registration is refused, the charge is unknown or the PC runs from a UPS. Use the available signals. Do not request elevation and do not treat 255 as a charge percentage
- [ ] **F05** · Critical overheating, the user cancelled the analysis, then the temperature returned to normal. The map is available. Do not resume the cancelled work
- [ ] **F06** · Sleep on battery, waking on a docking station with another disk under the same letter. Check the source and the power independently. A new power mode does not permit continuing work with the old path
- [ ] **F07** · During a scan a game is started or the system is busy copying to the same disk. Cut the load according to the available signals and delays. Keep navigation and cancellation

### G. Shared data and operations on paths

- [ ] **G01** · Two hard links with different names and one file with a matching name. Combine only verified names. Each has a full path and properties. Showing in the shell highlights the chosen path. Going back restores the original group
- [ ] **G02** · 2 of 3 names found, one name is not on the map. Distinguish an external known path from a missing name. Do not change the map's area, do not promise freed space when two names are deleted
- [ ] **G03** · One entry came through both the short and the full NTFS path. Confirm the identity of the parent and the entry. One command for two spellings. Do not merge different names just because the file ID matches
- [ ] **G04** · The shared stream of an APFS clone has two hard link names on one of the files. Show the files and their names separately. Count the shared blocks once. Do not call a clone a link to the original
- [ ] **G05** · A broken or relative link to an external resource. The link and the target have separate actions. No response from the server does not mean there is no target. Do not establish a connection when showing the card
- [ ] **G06** · A folder contains a junction to the outside, the target is also marked separately by the user. Show two independent commands. State explicitly that the target is affected because of the second selection. Do not traverse the junction recursively
- [ ] **G07** · The operation fails with the abort flag cleared, or succeeds without confirmation of the bin. Check the individual outcome and the bin object. Do not declare success on a single flag. Do not repeat a doubtful operation
- [ ] **G08** · After a request for extended reading, new names became visible. Recalculate the group and ancestors, reset the old confirmation. Do not carry extended permissions over to changing objects
- [ ] **G09** · The remaining name is in the bin, another file appeared at the original path. Do not treat the old name as freed. Update the information, rule out overwriting on restore and substitution of the object on navigation
- [ ] **G10** · A mixed selection of a local file and a network path without a bin. Not a single command before review. After explicit exclusion, show the new set and wait for confirmation. Do not continue on the network resource
- [ ] **G11** · Stopping before handover, during the move and after the response for one of three paths. After the stop there are no new commands. Account for the confirmed outcome of the current path. Items already moved stay in the bin, the rest get "Not started"
- [ ] **G12** · The second file is busy, or a contradictory message arrived after the first success. Distinguish a refusal from an unknown outcome. Stop the queue. Rule out repeating completed ones, check a double press, closing and a late response
- [ ] **G13** · After confirmation, a file, link, mount point or cloud object appeared inside the folder. Withdraw the confirmation when the composition changes. Do not move the parent on the old command. A nested row cannot be unselected while the whole parent stays selected
- [ ] **G14** · One synchronised file, two accounts or a status change while the operation is being chosen. Check separately freeing the local copy and deleting from the cloud. Do not carry consent over to another operation or account. Hide dangerous actions when synchronisation is unknown
- [ ] **G15** · The first hard link name is already in the bin, the second is still queued. Verify the expected changes after the first move. A new external name requires a review. Do not start the second command on a late response and do not treat the data as freed

### H. Dynamic map and incomplete data

- [ ] **H01** · One directory without subfolders with tens of thousands of items. Receive intermediate batches. If it is ready within one frame, the final result at once. Small names are expanded in the list
- [ ] **H02** · Entering a not yet read folder during analysis of the parent. Show the queue or the operation. Raise the priority without a repeat full scan, bring the user back without losing context
- [ ] **H03** · While a sector or row is hovered, the folder and its neighbours grow, sorting and grouping change. The target does not move, neighbouring branches and numbers update. A click opens the original object or is cancelled on a substitution. Crossing a gap does not shift the target. After the pointer leaves, restore the usual proportions and sorting
- [ ] **H04** · A second hard link is discovered while the menu of the first name is open. Move the shared size to the correct place without a double-counted frame. Recheck the consequences. The old confirmation is invalid
- [ ] **H05** · A move during F5 of one of the branches. Show both affected branches consistently. A late version does not replace a fresh one. On cancellation, keep the confirmed snapshot
- [ ] **H06** · The parent is renamed, deleted or closed while being viewed. Hold the snapshot with an explanation. On a confirmed disappearance, return to the remaining ancestor. Do not follow the path to the replacement
- [ ] **H07** · Constant writing, notifications faster than processing. Update in batches from the first signal. Do not build up a queue. After repeated discrepancies, state the changing area and the time of reconciliation
- [ ] **H08** · During a scan one ID is received with different clone flags or sizes. Check the group again. Do not publish an unconfirmed deduction. Do not crash and do not lose accessible branches
- [ ] **H09** · Two Unicode forms look the same, or a name contains an invisible character. Do not merge by the search key. Show the exact name and its difference. Commands are addressed to the real entry
- [ ] **H10** · The full path is longer than the system call limit, or an ancestor is a link. Try access relative to a verified parent. Explain separately that navigation in the shell is impossible. Do not report that the folder is empty
- [ ] **H11** · Auto-update is off, the window is minimised or another volume is active. The snapshot time and whether monitoring is active are visible. On return, check continuity. Do not start a network connection automatically
- [ ] **H12** · Not enough memory for a new version during a manual refresh. Keep the last verified map, interrupt the refresh with an explanation and offer a smaller area
- [ ] **H13** · A menu is open for two seconds or the window is minimised for a long time. Do not play back outdated frames. Show the latest consistent state at once. Keep warnings and reconciliation results
- [ ] **H14** · A replacement is registered between press and release, then the former path and ID return. Cancel the gesture and the confirmation. Explain that the object changed, offer to choose again
- [ ] **H15** · With memory short, the map of a disconnected disk or network folder is collapsed. On return, show the date and the available summary, mark the loss of detail explicitly. Do not read the source before a command and an identity check

### I. Priority of the open branch

- [ ] **I01** · Enter A after the first data appears, then discover nested folders while reading. Give priority to A's already waiting and new descendants. The neighbour AB is not part of the branch. After completion, continue the rest of the scan once, without changing the view
- [ ] **I02** · Quickly open A, then B and C. The reading of A finishes last. Give priority to C. Keep the result of A without returning to A and without cancelling C's priority. The intermediate choice of B does not form a separate pass
- [ ] **I03** · Go from A to A/B, return to A, then to the root or to an already finished folder. At each step the priority matches the open unfinished subtree. At the root and in a finished folder, remove the priority. Do not re-read finished entries
- [ ] **I04** · The chosen folder has one hung request left. Give the free executors work outside it. With a limit of one, show waiting, keep control, do not bypass the limit. After a refusal, show the skipped item and continue
- [ ] **I05** · The priority branch is read. Later another hard link is found outside it. The map stays open. Refine the shared sector and reveal both paths, withdraw the earlier confirmation. Keep the reading readiness status apart from the link reconciliation
- [ ] **I06** · Constant changes or frequent navigation with a long queue. Do not restart the scan. Keep the recheck apart from the first reading, let the other accessible branches progress. Control and status are visible
- [ ] **I07** · A change of disk or cancellation during priority reading, then a late response. Do not resume the queue after cancellation. Do not carry the priority and results over to another source. Do not start the network or follow a link automatically

## Reader processes

The research test rig gives the initial data. Check on the shipped build with a visible window.

- [ ] With a full result queue, cancellation and choosing another volume remain available. Old data, including the last batch and an error, does not change the new map. Test a late response and choosing the same volume again.
- [ ] Break the channel in the middle of a batch with a real partial tree. Also check a skipped number, a damaged length and a substituted version. Keep the last consistent map, mark the incomplete result and offer a retry.
- [ ] With a hung network response, physical disconnection of media and exhausted slots, check the time of the visible response to stopping and separately the actual release of each executor. Close the window with a full queue. Check that no helpers remain after the OS returns control.
- [ ] For C and Data, compare variants with the same number of readers, the same metadata, links and cloud skipped items. Measure total memory, the first available entry into a folder, the time of the last frame, the cost of a repeat selection and operation under reduced power consumption.

## Tree and exchange with the window

The comparison of cores was done on a fixed data set. For the combined build, additionally check the following.

- [ ] On two million files with the number of folders and name lengths not known in advance, measure the peak of all processes. Include array growth, long names, large sizes and IDs whose lower 64 bits match.
- [ ] Move one of three or more hard link names between folders of different depths. Verify the paths, navigation and the nearest common parent. Repeat with names in one folder and with an entry reappearing after an access error.
- [ ] Hold an old frame during resizing, cancellation and closing of the source. Keep access safe until the frame is released and withdraw the commands of the old session. Check format errors, a memory allocation failure and closing the window during active reading.
- [ ] Ten times, go from a large tree to a small one and close the map. Record the memory of the window and helpers at the peak, after the last frame and 60 seconds later. On Mac, compare RSS and phys_footprint separately and check the time it takes to release large blocks.

## Application icon at the final stage

- [ ] Prepare sketches following the [story about an eye and a disk map](interface.md#application-icon-at-the-final-stage). Compare them in the Windows taskbar and the Mac Dock on light and dark backgrounds. At sizes of 16, 24 and 32 pixels, check whether the pupil and the large sectors are distinguishable. Check that the icon suggests a search for used space.
