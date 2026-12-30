# Failures and edge cases. Acceptance of the future application

To record the result for a specific build, use the [final checklist](acceptance-checklist.md). Scenario identifiers match.

Related to [UI-01–05, SAFE-01–06, PREF-01–02, IO-01–03](requirements.md). Priority P0 is responsiveness, preservation of results and prevention of an action on a different object. The behaviour below is proposed for the specification. Evidence for individual mechanisms is given at the end. The matrix is not a list of passed tests.

## What the user must always see

- **Where and what is happening.** The name of the volume or server, the operation and the area of work. "Looking for disks", "Waiting for a reply from E:", "Reading folders", "Checking changes", "Stopped", "Media disconnected". For parallel work, show several active branches in the details. Do not replace the current operation with the last successfully read path.
- **What is already known.** The number of found objects, the size with an explicit "preliminary" mark, skipped items, the time since the start, the last progress. Show "The list has not been received yet" when there is not even a first record. The timer keeps running even when the counter has stopped. Do not imitate progress with animation or percentages. If a recalculation is running, change the name of the stage.
- **What can be done.** The stop button, the choice of another source and navigation over the ready part are available at once. For a local problem — "Skip", "Try again" and details. On disconnection — "Choose another disk" and "Check the connection". Dangerous actions are unavailable, with an explanation of the reason.
- **How old the data is.** An old completed map and a new incomplete pass differ visually. On an update, keep the last successful branch until the new one is ready. An interrupted pass does not replace the old map with zero. Do not mix versions from different runs and disks.
- **How long to wait.** The proposal for checking is to reflect an action at once, show an explanation of the waiting after about 0.5 s, add ways out after 2 s, and show diagnostic details after 10 s without progress. Time by itself does not prove an error. On a slow HDD one large directory may take long to read. The buttons to stop and to change the source do not depend on these thresholds.
- **After cancellation.** Visible confirmation within 100 ms is the goal of the interface. Immediately revoke the right of old tasks to publish data, stop issuing new jobs, ask the OS to cancel pending requests. While a request is alive, the status is "Stopped. Waiting for the Windows request to finish". Do not promise safe removal, do not free buffers and handles in use ahead of time. The window closes without synchronous waiting for I/O.

Example on disconnection during the first pass

> **Flash drive E: disconnected. Part of the results is saved.**  
> 12,840 files found · 7.3 GB · last update at 14:32  
> The map can be explored. For actions with files, connect the original media.  
> **Check the connection** · **Choose another disk** · **Details**

## A. Start, discovery and waiting

| ID | Reproduce | What the user sees and the recovery criterion |
|---|---|---|
| A01 | Windows does not return even the list of letters | Show the window at once, "Looking for disks", a timer and the choice of a known path. Allow input and drag and drop without waiting for the list. Do not declare that there are no disks. |
| A02 | The letters exist, the size request for D has hung | Show C and D independently. On D — "Requesting the size", without a zero. The scan of C starts immediately. |
| A03 | An icon, label, thumbnail, properties or shell menu hangs | A placeholder system icon and a simple application menu. Do not call shell extensions synchronously for the whole map. |
| A04 | Empty card reader, DVD without a disc, slow HDD spin-up | Distinguish "No media" and "Waiting for a reply". Do not spin up all devices for the start screen, do not call the system insert-disk dialog. |
| A05 | Automatic start is set to a missing folder, a taken letter or a switched-off server | Keep the setting. Do not silently switch to a neighbouring volume. Show the source choice and a retry. |
| A06 | Start by an argument with UNC, a non-existent path or a link | Show the passed path before checking. Check separately from disk enumeration. For a link, distinguish the target and the link itself. |
| A07 | The user quickly chose C → D → C, the first C replied last | Each run has its own version. Accept the result only of the current C, including its counters and errors. |
| A08 | Repeated clicks with unavailable disks, all background workers busy | Do not multiply requests. Limit the number of hung jobs per source and in total. Keep an independent possibility to serve a healthy local volume. If the limit is reached, show "Queued" and allow cancellation. |
| A09 | Choosing D: before a late reading of the settings, or cancelling the automatic scan | Do not start the saved source after a manual choice. With a passed path, do not start the default source in parallel |
| A10 | In the "Last" mode a disk was scanned, then nested folders were entered | Remember the scan root. Check an explicit start on a separate folder, a one-time external opening, a read error and a first start without history |
| A11 | The saved folder or one of its parents became a link, the network resource or the user changed | Do not go to the new target automatically. Do not use the old permission. Check that there is no network access before consent |
| A12 | The settings file is damaged, contains an unknown version or an incomplete address | The window is available, start with the disk list. Do not start reading a source or connecting to the network. Do not overwrite settings of a newer version |
| A13 | Writing the settings is forbidden, interrupted, or a reset is cancelled | Distinguish what is saved and what applies until quitting. Check the warning about the old automatic start, the integrity of the previous version and a retry. Undo after a reset does not restore the network permission |

## B. Flash drives, external HDDs and media change

| ID | Reproduce | Expected behaviour |
|---|---|---|
| B01 | Removal before the first result | "Media disconnected, the scan has not started". Do not draw an empty disk. |
| B02 | Removal in the middle of a scan | Stop the tasks of this media, keep the preliminary map and the last counter. Do not flood the user with an error for every folder. |
| B03 | Removal after completion or while viewing a nested folder | Keep navigation over the saved map and copying of the text path. Block opening, deletion, launching and other access to the disk. |
| B04 | Disconnection during F5 or an automatic update | Keep the last intact branch with a time stamp. During the first scan, the partial result is available. |
| B05 | Another flash drive got the same letter, label and size match | A separate record of the new media, a new analysis. Do not attach the old snapshot to the new letter. Reset the selection for actions and all confirmations. |
| B06 | The original flash drive returned under another letter | Match the available identifiers of the volume and device. Offer a repeated check at the new path. Do not trust the old state of the files. |
| B07 | No stable ID, the disk was cloned, reformatted or unlocked anew | Consider identity unconfirmed even with a similar serial number. Require a new scan before actions. |
| B08 | The cable comes loose, the media appears and disappears repeatedly | Merge the notifications. Do not start a new scan for every event. After repeated failures, wait for manual continuation. |
| B09 | A USB hub with several disks was pulled out | Pause only the affected sources, do not lose their separate maps. The other disks are available. |
| B10 | A path became unavailable before the system notification, or the notification was lost | On the error, go to "Connection lost", independently check the presence and ID of the device. Do not present an ordinary folder deletion as a disconnection of the whole disk. |
| B11 | The media disappeared with a deletion confirmation open | Close the confirmation or make it invalid. After the original disk returns, check the file ID, type and consequences again. |
| B12 | The media disappeared after the deletion operation was sent | "The result of the operation is unknown". Never repeat a deletion automatically. After the return, check the file and the bin, show separately the confirmed, not performed and undetermined items. |
| B13 | Safe removal is requested, the analysis holds a directory open | Stop new reads, remove the observation and free the handles after the requests finish. Do not block removal for the sake of a cache and do not substitute for the OS permission to remove. |

## C. HDD, damage and reading limitations

| ID | Reproduce | Expected behaviour |
|---|---|---|
| C01 | The HDD responds slowly but the counters grow | Show the current operation and progress. One thread per physical HDD by default. Do not treat slow progress as a fault. |
| C02 | Two partitions of one HDD, the user switches between them | A common work limit for the device. Priority to the visible request. Do not create a competing full scan. |
| C03 | A single CRC or I/O error or a damaged directory | Mark the path, code, stage and incompleteness. Warn about the risk of further reading, allow stopping. No cyclic retries and no automatic repair. |
| C04 | Errors repeat in different branches, or access to the root is lost | Pause the whole affected device, keep what was found. In the model a threshold of two consecutive errors is only an example. On an obvious loss of the device, stop at once. |
| C05 | An error when getting the next batch of a listing after a successful start | Do not consider the directory finished. Distinguish a normal end from an error. Keep the already found objects with a mark. |
| C06 | The disk is locked, not recognised, RAW or read-only | Show the specific state. For a locked one, offer the standard OS unlock. For a read-only one, allow the analysis. Do not offer formatting. |
| C07 | No rights to only part of the tree | Show the number of skipped items, the known paths and an action by reason. Do not request elevation for CRC, a network time-out and an empty drive. |
| C08 | The bin is unavailable, there is no space, the file is in use or protected | A refusal with a clear reason. Do not replace the bin with permanent deletion. On partial success, update only the confirmed results. |
| C09 | A driver call has hung, ordinary cancellation did not return control | The interface is detached from the request, the source is isolated. Do not endlessly start new tasks on top of a hung driver. Do not guarantee the completion time of the OS request itself. |

## D. Network and cloud

| ID | Reproduce | Expected behaviour |
|---|---|---|
| D01 | A dead mapped drive, DNS does not respond, VPN is off | At start a neutral row without querying size, name and remote icons. Communication only on an explicit choice. Local disks do not wait. |
| D02 | A local folder contains a link to UNC, SMB, WebDAV or a mounted resource | Show the boundary and the recorded address without checking the availability of the target. Do not initiate a connection or send credentials during a scan or on hover. |
| D03 | The server requires sign-in, the password has expired, guest access is forbidden | One request at the user's initiative through the OS. Possibility to cancel. Do not store the password and do not repeat the sign-in automatically. |
| D04 | A break during a scan, NAS sleep, a Wi-Fi ↔ VPN transition | Pause the network source, the map is stale. After recovery, reconcile the resource and recheck the branches that could have changed. |
| D05 | The network path is the same, but the server, DFS target, user or accessible area changed | Isolate the old results, do not inherit actions. A new analysis with the current rights. |
| D06 | The server reports a quota, the capacity of the whole storage or no size | Separately "Available to the user" and "Found in the folder". Do not attribute the whole size of the server to the open folder and do not output a false remainder. |
| D07 | Event subscription is not supported or file IDs are unstable | Show the limitations, the snapshot time and manual update. Do not merge objects by name and size. |
| D08 | A cloud folder without a local listing, the provider is off or synchronisation is paused | Postpone the scan, explain the reason. Do not treat missing information as zero and do not download files. |
| D09 | A file became a cloud one, was changed remotely, is not synchronised or remained only in the cache | Check the state again. Separate deletion and freeing of local space. Do not delete the cache manually and do not offer to offload unconfirmed changes. |

## E. Changes, resources and rare combinations

| ID | Reproduce | Expected behaviour |
|---|---|---|
| E01 | A file was moved across the boundary of an already read area | Reconcile both folders, count exactly once. If the rename pair is unknown, widen the check area. |
| E02 | A file was replaced by one of the same name and size, or a directory was replaced with a link | Do not perform the action on the old path. Determine the object again and show the consequences. If a substitution during the operation cannot be ruled out, refuse the dangerous action. |
| E03 | One of the hard links changes, another branch is already read | Update all known names by volume and file ID, and the ancestors. Notifications may arrive for only one name. |
| E04 | Buffer overflow, lost events, a mass project build | Mark the result as stale. Group the changes. Repeat the scan of the whole affected observation area with an active subscription. Do not update the chart on every event. |
| E05 | The reading itself caused a notification, or data changes continuously | Check for a real difference. Limit repeated passes. Show "Data is changing", allow stopping the update. Do not loop F5. |
| E06 | Sleep during analysis, waking after disks and network changed | Before applying old events, check the sources and the state of subscriptions again. Do not treat the sleep time as proof of a fault. |
| E07 | A file or folder vanished right before opening, an antivirus temporarily holds the file | Recheck the parent. Distinguish disappearance, lock and access refusal. Do not declare the whole media lost. |
| E08 | Millions of small files, extreme depth, a long name, Unicode, non-standard case | Do not hang, do not truncate identifiers and do not mix up names. When memory runs out, stop the growth, keep the partial map and offer a smaller area. |
| E09 | Change of rights during work, revocation of a macOS permission, refusal of UAC | Do not treat the former availability as a valid right. Show the limitation and continue with the available data. Do not automatically run the whole interface as administrator. |
| E10 | The screen scale, window size or sector position changed between press and release | Keep the action tied to the original object. Do not move the command to the sector that ended up under the pointer. |
| E11 | Several selected folders are nested, contain shared names, clones or outward links | Remove repeated operations. Take into account the whole deletion set and external links. Do not promise the sum of individual estimates of freed space. |
| E12 | The application is closed with an active error, rights request or disconnection | Do not require answering a chain of windows. End subscriptions and do not restart destructive actions at the next start. Do not leave a permanent service. |

## F. Power and load

Apply [IO-04](parallelism.md). Check the same coverage at different load levels. The time of a pause due to heating must not get into the diagnostics of a hung read.

| ID | Reproduce | Expected behaviour |
|---|---|---|
| F01 | On battery the performance mode is chosen, then saving is turned on | Take the restriction into account, reduce the issue of jobs without a restart and data loss. Show the reason |
| F02 | The charger is connected, saving is still in effect | Do not raise the load automatically just because of the connection |
| F03 | The charger drops out and reappears, duplicate notifications arrive | Lower at once, raise after it stabilises. Do not multiply rescans and notifications |
| F04 | No mode API, registration refused, charge unknown or the PC runs from a UPS | Use the available signals. Do not request elevation and do not treat 255 as a charge percentage |
| F05 | Critical heating, the user cancelled the analysis, then the temperature normalised | The map is available. Do not resume the cancelled work |
| F06 | Sleep on battery, waking on a docking station with another disk on the same letter | Check the source and power independently. A new power mode does not allow continuing work with the old path |
| F07 | During a scan a game is started or the system is busy copying to the same disk | Reduce the load by the available signals and delays. Keep navigation and cancellation |

## G. Shared data and operations on paths

Related to [LINK-03–05, SAFE-05 and ACCESS-02](link-actions.md). Check transitions in both directions and the composition of the selection after an update.

| ID | Reproduce | Expected behaviour |
|---|---|---|
| G01 | Two hard links with different names and one file with a matching name | Combine only verified names. Each has a full path and properties. Showing in the shell selects the chosen path. Returning restores the original group |
| G02 | 2 of 3 names found, one name outside the map | Distinguish an external known path and a missing name. Do not change the map area, do not promise freed space on deleting two names |
| G03 | One record arrived through a short and a full NTFS path | Confirm the identity of the parent and the record. One command for the two spellings. Do not merge different names only because of a matching file ID |
| G04 | A shared stream of an APFS clone has two hard names on one of the files | Show the files and their names separately. Count shared blocks once. Do not call a clone a link to the original |
| G05 | A broken or relative link to an external resource | The link and the target have separate actions. No reply from the server does not mean the target is absent. Do not establish a connection when showing the card |
| G06 | A folder contains a Junction pointing outward, the target is also marked by the user separately | Show two independent commands. State explicitly that the target is affected because of the second selection. Do not traverse the Junction recursively |
| G07 | The operation failed with the cancellation flag cleared, or succeeded without confirmation of the bin | Check the individual outcome and the object in the bin. Do not declare success by one flag only. Do not repeat a doubtful operation |
| G08 | New names became visible after a request for extended reading | Recalculate the group and ancestors, reset the old confirmation. Do not carry extended rights over to changing objects |
| G09 | The remaining name is in the bin, another file appeared at the original path | Do not consider the old name freed. Update the information, exclude overwriting on restore and substitution of the object on transition |
| G10 | A mixed selection of a local file and a network path without a bin | No command until revised. After an explicit exclusion, show the new composition and wait for confirmation. Do not continue on the network resource |
| G11 | A stop before handover, during the move and after the reply on one of three paths | No new commands after the stop. Take into account the confirmed outcome of the current path. Those already moved stay in the bin, the rest get "Not started" |
| G12 | The second file is in use, or a contradictory message arrived after the first success | Distinguish a failure and an unknown outcome. Stop the queue. Exclude repeating the finished ones, check a double click, closing and a late reply |
| G13 | After confirmation, a file, link, mount point or cloud object appeared inside the folder | Withdraw the confirmation when the composition changes. Do not move the parent by the old command. A nested row cannot be removed while the whole parent stays selected |
| G14 | One synchronised file, two accounts or a status change while choosing the operation | Check separately the freeing of the local copy and the deletion from the cloud. Do not carry consent over to another operation or account. Hide dangerous actions when synchronisation is unknown |
| G15 | The first hard name is already in the bin, the second is still queued | Reconcile the expected changes after the first move. A new external name requires revision. Do not start the second command on a belated reply and do not consider the data freed |

## H. Dynamic map and incomplete data

| ID | Reproduce | Expected behaviour |
|---|---|---|
| H01 | One directory without subfolders with tens of thousands of items | Receive intermediate batches. If it is ready within one frame, the result at once. Small names are revealed in the list |
| H02 | Entering a not yet read folder during analysis of the parent | Show the queue or the operation. Raise the priority without a repeated full scan, take the user back without losing context |
| H03 | While hovering over a sector or row, the folder and its neighbours grow, sorting and grouping change | The target is still, neighbouring branches and numbers update. A click opens the original object or is cancelled on substitution. Crossing a gap does not shift the target. After leaving, restore the ordinary proportions and sorting |
| H04 | A second hard link is detected with the menu of the first name open | Move the shared amount to the right place without a double frame. Recheck the consequences. The old confirmation is invalid |
| H05 | A move during F5 of one of the branches | Show both affected branches consistently. A late version does not replace a fresh one. On cancellation, keep the confirmed snapshot |
| H06 | The parent is renamed, deleted or closed while being viewed | Hold the snapshot with an explanation. On confirmed disappearance, return to the remaining ancestor. Do not follow the path to the replacement |
| H07 | Constant writing, notifications faster than processing | Update in batches from the first signal. Do not accumulate a queue. After repeated discrepancies, indicate the changing area and the reconciliation time |
| H08 | During a scan one ID was received with different clone attributes or size | Check the group again. Do not publish an unconfirmed deduction. Do not crash and do not lose the available branches |
| H09 | Two Unicode forms look the same or a name contains an invisible character | Do not merge by the search key. Show the exact name and how it differs. Commands are addressed to the real record |
| H10 | The full path is longer than the system call limit or an ancestor is a link | Try access relative to a verified parent. Explain separately that going to it in the shell is impossible. Do not report that the folder is empty |
| H11 | Automatic update is off, the window is minimised or another volume is active | The snapshot time and the activity of observation are visible. On return, check continuity. Do not start a network connection automatically |
| H12 | Not enough memory for a new version on a manual update | Keep the last checked map, interrupt the update with an explanation and offer a smaller area |
| H13 | The menu was open for two seconds or the window was minimised for long | Do not play back stale frames. Show the latest consistent state at once. Keep warnings and reconciliation results |
| H14 | A replacement was registered between press and release, then the former path and ID returned | Cancel the gesture and the confirmation. Explain that the object was changing, offer to choose again |
| H15 | When memory was short, the map of a disconnected disk or network folder was compacted | On return, show the date and the available summary, explicitly note the loss of detail. Do not read the source until a command and an identity check |

## I. Priority of the open branch

| ID | Reproduce | Expected behaviour |
|---|---|---|
| I01 | Enter A after the first data has appeared, then discover nested folders while reading | Give priority to the already waiting and new descendants of A. The neighbour AB is not part of the branch. After completion, continue the remaining scan once, without changing the view |
| I02 | Quickly open A, then B and C. Reading of A finishes last | Give priority to C. Keep the result of A without returning to A and without cancelling the priority of C. The intermediate choice of B does not form a separate pass |
| I03 | Go from A to A/B, return to A, then to the root or to an already ready folder | At each step the priority corresponds to the open unfinished subtree. In the root and in a ready folder, remove the priority. Do not reread ready records |
| I04 | The chosen folder has one hung request left | Give free executors work outside it. With a limit of one, show the waiting, keep control, do not bypass the limit. After a failure, show the skip and continue |
| I05 | The priority branch is read. Later one more hard link is found outside it | The map stays open. Refine the shared sector and reveal both paths, withdraw the previous confirmation. Separate the read-complete status from the reconciliation of links |
| I06 | Constant changes or frequent transitions with a long queue | Do not restart the scan. Separate the repeated check from the first read, let the other available branches progress. Control and status are visible |
| I07 | A disk change or cancellation during a priority read, then a late reply | Do not resume the queue after cancellation. Do not carry the priority and results over to another source. Do not automatically start the network or a transition along a link |

## Which checks have already been done

- Windows and macOS — controlled changes. On Windows additionally buffer overflow, cancellation of notifications, stopping a local scan.
- Links, access and cloud — laboratory Junctions and access refusal, metadata slices of real cloud folders.
- Disconnection model and output data — disconnection before the first record, after 42 records and after completion. A late result, another flash drive, an unknown ID, the return of the original media, reset of the confirmation and independent work of another source were checked. There was no physical disconnection.
- Simulation of delays and errors and a synthetic disk list. They do not prove that the interface is ready.
- [Power](parallelism.md) — real reading of the current state on two OSes and a synthetic check of limit selection. The F01–F07 transitions were not tested on devices.
- [Card and bin](link-actions.md) — the search for external NTFS names and operations on isolated Windows and macOS objects were checked. Group selection was checked on a model. For [deletion](deletion.md), a mockup and a queue model were checked. End-to-end checks G01–G15 in a build are still ahead.
- [Mass changes and the map](dynamic-map.md) — temporary sets, ranking, a model of gestures and frame waiting were checked. [Names and long paths](compatibility.md) — checks in the current environment. Checks H01–H15 in the interface were not carried out.
- [Priority](focus.md) — on Windows the transition into System32 was measured, on macOS into Frameworks and Library. On the test Mac, continuation of the scan after refusals in the open branch was additionally checked. The model checks changes of choice, new subfolders and cancellation. Acceptance of I01–I07 in the interface of both OSes is still needed.
- The other rows need checks on a prototype. For each scenario, record the delay of the reaction to a press, the timer update, the availability of another folder, the state of the map before and after, the number of retries, the absence of unexpected writes and leftover tasks. Check physical removal on a dedicated test media without valuable data. Do not simulate damage to the user's disk.
