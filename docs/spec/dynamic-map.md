# The map during scanning and updating

Stage 1. Proposals for behaviour, without a choice of stack. Summary of measurements · [Calculation rules](space-accounting.md) · [Available actions on paths](link-actions.md).

## What the user sees

| Moment | Map and labels | Available actions |
|---|---|---|
| Source chosen, the first request has not returned yet | Show the source name and the operation at once. The usage scale from OS data appears independently. Do not draw an empty disk or 0 files as a result | Change the disk, choose a folder, cancel, resize the window |
| First records received | "Found so far", the total, the number of files and skipped items. Accept batches within a directory. On a volume with known usage, the unfilled part of the ring means "Still counting" | Open any known branch. On a still empty branch show "Queued" or "Reading the folder" |
| The user entered an unfinished folder | Switch the path and centre to it at once. A folder has no reliable denominator, normalise the ring by the already found data with a visible "Preliminary" mark. Do not show a completion percentage | [Finish reading the chosen branch](focus.md) with priority, including newly found subfolders. Then automatically continue the general scan, leaving the folder open. Back restores the selection and depth |
| The folder is read, the rest of the map is still being built | "Folder read · Continuing the disk scan". With skipped items, state the number and reasons. While new links are possible, mark separately that the distribution of shared data is preliminary | Stay inside, open another folder, stop the remaining scan. No separate exit from the folder is needed to continue |
| Long read | Update the waiting duration and the time of the last progress even when the map is still. Show the source, the operation and the number of active branches | Stop, change the source, open the collected data, view the reasons for delays |
| All directories passed, reconciliation in progress | "Checking shared data" or "Checking changes". Refinements may decrease the total. Briefly show the correction and a way to "Shared data" | Navigation remains available. Until a specific object is reconciled, actions with files are unavailable |
| Done | Separate results "Checked", "Some items skipped", "Data is changing". For a volume, show the remainder only according to the balance rules | Update a branch or the source, expand the reasons, check the rights |
| Stopped or disconnected | Keep the already collected map, note the time and reason. Do not declare the uninspected amount unexplained | Snapshot properties, copying a path and a new check after the return. Cancellation does not start observation again |

The status and the map are updated independently. Publish the first meaningful batch as soon as it is ready. If a small folder finished before the first frame, show the result at once. On a long scan the target for updating sizes is every 250 ms when there are changes. Do not limit input handling, window resizing and cancellation confirmation by this frequency. The waiting indicator follows the [general rules](failure-matrix.md). All intervals are candidates for checking in the interface.

### How to keep the target under the cursor

1. For a given folder, fix the order of places by the first enumeration of its records. The parent determines the position of a folder before the sizes of its descendants are read. Add new names at the end on later updates, do not change the order of the others automatically. Offer sorting by size on command. Tie the colour to the branch, additionally mark the selection with an outline and text.
2. Hold only the hover target. For a sector, keep its boundaries and ring radius. The other branches and the contents of the folder itself may change. For a row, keep its place in the list. The other rows take the free places by the current sorting. When the cursor is over the circle, the list can be sorted as a whole. Update numbers, colour by share, status and warnings at once.
3. On a press, keep the shown frame, the source version and the name key. Until release or closing of the menu, freeze the geometry and keep accepting results in the background. Store only the latest ready version for display. A change of size or DPI during a gesture cancels the click and redraws the window immediately. After the gesture, apply the latest version once.
4. The name key includes the volume and session, the parent record, the name and the available ID. Two hard links with the same ID remain different targets. If an object is replaced, remove the old selection and confirmation. When the open folder disappears, go up to the nearest remaining one and show the reason. A confirmed move can be offered for opening at the new path. Do not move a change command there.
5. For small sectors, go by the physically distinguishable size taking the scale into account. Use different thresholds for entering a group and leaving it, so that borderline items do not flicker. For the first mockup, check arcs of 2 and 4 logical pixels. A group always has a list, a count and a total. Zero, cloud and fully shared names are available in the list. When the window is enlarged or a branch is entered, lay out the already received data again without a disk request.

### How to hold one sector

- Remember the boundaries exactly as in the shown frame. Inside the chosen arc, distribute the space among its descendants by the new sizes. Divide the remaining circle among the other branches proportionally, keeping the order. Recalculate the boundaries on all rings in the same way. Then even a deeply nested folder stays inside its parents.
- While the note "Sector pinned" is visible, the angle may temporarily differ from the current share. The numbers exact for this frame are shown below the circle. If a name has no sector, it is enough to hold its row. A size must not be invented for it.
- On moving to a neighbouring sector, change the path and highlight at once. The current boundaries of the new target become the reference ones, the old one can be moved. Allow 150 ms for crossing a gap. This is a trial value. After leaving the last object, restore the ordinary proportions and sorting on fresh data once.
- During a press or with an open menu, keep the shown geometry until the gesture ends. Data keeps arriving. On an explicit transition into a folder, show the chosen branch at once. Do not play back a queue of old frames.
- When an object disappears or is replaced, or the media is disconnected, report it at once and forbid the invalid action. Pinning concerns only the picture. Window changes and explicit navigation take priority over holding. Hovering by itself does not affect the reading order.

### Checking movement under the pointer

In mockup 0.12, a point at the edge of AppData was checked. Over five batches the share of the folder fell from 42% to 38.1%, its size grew from 43.8 to 51.3 GB. The outline of AppData stayed the same in all five frames, neighbouring arcs changed. A click opened AppData. After recalculation without holding, the same point corresponded to Downloads. When hovering over the Downloads row, it kept its place until the pointer left. When hovering over the AppData sector, the Pictures row overtook Downloads as it grew. A return after 100 ms and late arrival of repeated check results were checked. The data in this check is placeholder.

A replay of saved passes estimates the original problem. The first ring without the remainder was taken, normalised by the folder totals, the order of the parent was kept. Every 250 ms a two-second observation of 720 evenly distributed angles was started. On Windows, in three passes of C at least one change of folder during these two seconds occurred for 18.2–20.0% of "start time and angle" pairs. On macOS, in four passes of Data the range was 1.8–19.6%. The observation windows overlap. This is a model of map mobility from logs, not the frequency of users' wrong clicks.

## What to update automatically

**The proposed default mode is an active local map.** Turn on observation of an available local source before reading starts. Even with constant automatic update off, take into account changes during the initial scan, if a subscription is available. After completion, keep observation only on the active local source with the setting on. For closed maps, keep the snapshot time. On return, check the continuity of observation and offer an update if there was a break. By default, update network and removable sources manually after the scan. Do not create a background connection to the cloud for reconciliation.

- Collect changes over **300 ms from the first signal**. A new event must not postpone the start of work endlessly. The open folder has priority. During energy saving, check 600 ms. If a read is still running, accumulate one request for a repeated check, without a queue of identical scans.
- An event marks an area for checking. Do not add or subtract bytes directly from events. Before the folder listing arrives, note the change of its version. If a path was already renamed between enumeration and getting attributes, check the parent again. On a move, check both parents, on a change of a hard name, all linked branches by the old and new ID. On APFS, also check the previous and the new stream group.
- Keep the old version of a branch until the new one is ready. Publish all dependent branches, shared groups and ancestor totals in one update. Do not sum the old and the new value. A new event after the check has started makes the reply a candidate for a repeated reconciliation. Independent branches continue to update. The session number excludes late results after a cancellation or a disk change.
- After two failed reconciliations of the same area in a row, mark it "Data is changing", increase the interval, keep the time of the last check. Resume the ordinary frequency after it stabilises. Do not get stuck in a full rescan. When the journal is lost, the whole area of the corresponding subscription is unreliable. Initiate a check of the whole affected area once, for a network ask first. If the loss repeated, switch to manual checking with an explanation.
- F5 or Cmd+R checks the open branch together with its dependencies. If it is already being scanned, raise the priority and request a single reconciliation after the current batch. Ctrl+F5 or Cmd+Shift+R starts a new version of the source. On Esc, cancel exactly the current operation, keep the previous confirmed branch or the partial first result. Offer "Pause updates" separately from stopping the initial scan.

## Measurement results

### When the three largest folders can be trusted

First-level folders were ranked. Files of the root itself and the shared sector of the root were not included. Every 50 ms the received size by names was recorded, at the end confirmed repeats were eliminated and shared data was distributed over folders. Stabilisation of the top three is the first slice after which its composition matches the result until the end. This is known in hindsight.

| Source and order | Files in 1 s | Branches with non-zero size in 1 s | From the final top three in 1 s | Top three composition stable from | Whole measurement |
|---|---:|---:|---:|---:|---:|
| C, queue, 3 passes with extended ID | 365,727–375,067 | 12 | 1 | Only at the final recalculation | 12.92–13.72 s |
| Data, depth first, first | 71,435 | 4 | 2 | 24.60 s | 27.08 s |
| Data, breadth first, first | 46,954 | 9 | 2 | 3.25 s | 31.63 s |
| Data, breadth first, second | 77,228 | 9 | 2 | 11.65 s | 29.44 s |
| Data, depth first, second | 91,269 | 3 | 1 | 5.80 s | 20.28 s |

On a Mac, the breadth queue showed more branches earlier and worked longer in both experiments. The proposal for the next check is to first distribute reading among the top branches, then move to a deeper scan with priority for the chosen folder. In the next series a mixed order was checked on both OSes. The full passes of Data are not identical in content. In the first breadth pass there is one additional read error, the other three have no such errors. During the repeat, /tmp also contained a flat test directory.

On C, the earlier conclusion about two of three folders applied only to the total by paths. With the correction for links, after a second one of three remained. Even at the end of reading, the place of the third folder changed after repeats were excluded. Preliminary leaders should not be highlighted as final.

### Accounting for shared data during the scan

In a separate pass of C, two recalculations of one sequence were compared. On the second and later appearances of an ID, the repeat was removed from the current batch and, if needed, the first contribution was moved to the shared sector of the root. On a size conflict, the value of the first observation was kept until the final check. Simultaneous events within 50 ms were processed by branch number.

| Option | Before the final reconciliation | Result | Top three composition stable from |
|---|---:|---:|---:|
| Repeats are excluded at the end | 400,746,608,744 B | 367,899,918,688 B | 13.25 s |
| Repeats are excluded as they appear | 367,899,336,504 B | 367,899,918,688 B | 11.00 s |

This is a reprocessing of a recorded sequence with known groups at the first level. It shows the effect for the map. The cost of a full updatable index and the drawing time were not measured.

### How much the map jumps

On the same data, 720 motionless pointers around the circle and frames every 250 ms were simulated. The average number of folder changes under one pointer per pass was counted. Normalisation by the found folders without the unfilled area, grouping of small items and animation. With early exclusion of repeats on C, 4.20 changes were obtained when sorting by current size, 2.31 when adding at the end and 1.96 when keeping the order of the parent directory. In four experiments on Data, the directory order also gave fewer changes than sorting by size. This is an estimate of boundary movement, not the number of people's wrong clicks.

The behaviour check and the log cover six orders of completion of old and new requests with cancellation, a change of sector size, substitution, a window change, release over another object, disconnection, cancellation and a consistent replacement of two branches. This is a model of the rules, without an interface.

### Return from a menu and the frame queue

One pass of C and four passes of Data were replayed by the time of the recorded batches. The model and results check the case where the user opened a menu at the second second and closed it at the fourth. The input data slices have an accuracy of 50 ms. A candidate for display is formed every 250 ms when there is new data and at the final reconciliation. The model allows one display per tick. The costs of drawing, input and OS delays are not included in it.

When all prepared frames were shown in turn, eight pending frames remained right after the menu was closed. The displayed data lagged by 2.1 s on C and 2 s on Data. The last frame would have appeared 1.25 s after the calculation on C and 2 s after on Data. When the latest consistent version is shown, on all five recordings the slice of the fourth second is available at once. The result can be shown right after the calculation, if the user has finished the gesture by that time.

**Rule for the interface.** While a menu is open, pin the geometry and the name. Update the time counter, the affected paths, disconnection messages and command availability independently. Store at most one next layout option. Take all data changes into account, only intermediate frames may be skipped. When the menu closes, update the visible area once. If the session has changed, discard the pending frame too. For a window minimised during a scan, the same rule applies on restore.

Additionally, on the model, holding the geometry over 100 consecutive size changes, replacement of an object followed by the return of the original ID and the appearance of one more hard name were checked. If a replacement was seen even once, the gesture is cancelled even if the final path and ID match. If only the links changed, the previous action confirmation is invalid from the very first signal. A confirmation for one name does not extend to a neighbouring one with the same ID. The model assumes that the replacement event is received. A [repeated check](link-actions.md) is still needed before the operation.

### Changes during scanning

Simultaneously with reading 12 temporary folders, 72 cycles of writing, creating and renaming, deletion of some files, replacement under the old name and moving between folders were performed. A file that has a name in another branch was also modified. Two repeats in each mode. In the first attempt, on both OSes a record was observed to disappear between enumeration and the properties request. Marking the folder for repeated reading was added. The early interrupted runs are not included in the table.

| Collection window | Windows, batches / repeated folder reads | Mac, batches / repeated folder reads |
|---|---|---|
| 100 ms | 17–18 / 84–88 | 23–24 / 101–105 |
| 300 ms | 6 / 37 | 8 / 39–40 |
| 600 ms | 4 / 26 | 4–5 / 20–24 |

Without updating, in each pass four folders of twelve became stale. After updating, in all 12 experiments the names, volume, ID, logical size, number of names and modification time matched the control read. In two experiments a disappearance during reading occurred again, both completed successfully. Before the control, after writing stopped, 250 ms were allowed for delivery and the remaining events were forcibly collected. This is not proof of a guaranteed delivery time and not a measurement of the correctness of allocated APFS blocks during continuous writing.

[Apple documentation](https://developer.apple.com/library/archive/documentation/Darwin/Conceptual/FSEvents_ProgGuide/UsingtheFSEventsFramework/UsingtheFSEventsFramework.html) · [Microsoft documentation](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readdirectorychangesw).
