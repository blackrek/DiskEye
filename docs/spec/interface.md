# Main window of the disk analyser

Stage 1. Proposal for discussion. [Register](requirements.md) · [Build checks](acceptance-checklist.md) · [Dynamic map](dynamic-map.md) · [Links and rights](link-actions.md) · [Properties and space calculation](properties.md) · [Deletion and stopping](deletion.md) · [Settings](settings.md).

## Choice of layout

For the first start I propose **a map with a collapsible list on the right**. The map makes it easy to find a large folder, the list makes it easy to read a name, choose a narrow sector and find an object with a zero or unknown contribution. A click on the same folder in either of the two areas gives the same result.

| Option | Where names and sizes are visible | What to check with users |
|---|---|---|
| Map and list | On the right: names, sizes and marks of special objects. One button frees the width for the map | Is there enough room for the outer rings in a small window |
| Map only | Large branches are labelled at the sides. The full list opens on request | Do people find objects without a visible sector |
| Folder tree | On the left the nearest parents and the contents of the current folder | Does the tree speed up going back and moving between neighbouring folders |

Each layout is applicable on both OSes. The window is resized by dragging. The map is redrawn from the same data. At a narrow width the list goes below the map and can be hidden. If there is not enough height, keep the disk row, path, state and cancel visible, and show the list on request. Remove labels from small sectors before they start to overlap.

## From start to result

1. **Start.** Folder choice, drag and drop and settings are available at once. By default a flat row of disks is visible. Before a choice, the main area shows the invitation "Choose a disk or folder". A passed path takes priority over automatic start. There is no separate mandatory dialog.
2. **Choice with one click.** The row shows, for example, "System (C:) · 144 GB free", "Archive (D:)" and "Camera · disconnected". The active disk is marked with a background and an underline. Choosing another disk opens its result in the current session or starts a scan. Choosing the active disk again returns to the root. A rescan is a separate command.
3. **First information.** First we show the available records. The amount in the centre is labelled "Found". The hatched part in the root is the difference between the used space reported by the OS and what is found in the same area, while it is positive. Free space is shown separately. When the capacity is unknown, we show shares of what is found with an explicit label. A percentage of the area does not mean a percentage of completion.
4. **Entering Users.** The path and the centre change at once. The status says "Users first". New descendants also get priority. When the accessible part is read, the status changes to "Folder read · Scanning the disk". The user stays in Users. The centre goes one level up. In the root the centre opens the volume balance.
5. **Completion.** Distinguish "Done", "Done with skipped items", "Stopped" and "Media disconnected". After the scan ends, a possible remainder is labelled "Not on the map". It must not be attributed to closed folders. The map stays available on cancellation, waiting and a repeated check. For a stale map we show the time of the last result.

### When the disk row does not fit

First we shorten the free space labels, then leave short distinguishable names. For example, C: and D: or Macintosh HD and Archive. When there is not enough room, we keep the active disk and as many neighbours as fit with the "More" button. It holds only the hidden sources. When the window widens, we return them to the row. Two volumes with the same name must keep a distinguishing mark. Full information is available on hover and from the keyboard.

Drives appear independently. For a slow source we show "Refining the size" without blocking the ready buttons. When a reply arrives, a drive letter changes or a disk is disconnected, we do not replace the target of the current click. A disconnected flash drive with a summary is available for viewing. The return of the media requires a check of its identity. Hovering does not connect a network resource.

## Which path the user sees now

The "Map and list" option is taken for further elaboration. The NAV-01 principle has been refined from feedback. The specific sizes and placement remain a proposal.

| Place in the window | What it shows | Example while waiting |
|---|---|---|
| At the top | Where we are. You can return to any parent | Archive (D:) |
| Below the circle | What the pointer is over or where the keyboard focus is | `D:\Photos` |
| At the bottom | What the scanner is doing, regardless of actions with the map | Waiting for a reply · 00:12 · Reading `D:\Backup\2026` |

The path of the open folder stays at the top. The width of each link is set by the font, with a short separator between links. On hovering over a sector or a row, the path and size appear next to the cursor. Large files and folders are labelled right on the map. Horizontal placement is preferred, a tilt of up to 45° is acceptable. In the centre of a folder there is only the size. In the centre of a volume, the used and free space.

For a nested sector, its top branch is highlighted in the list. If the row is beyond the page, the header temporarily shows this branch and size. Scrolling is preserved. "Not counted" refers to the open folder and its subfolders. We show the number of records with skipped items, since their size is often unknown.

For a long path, first shorten the intermediate directories. For example, `C:\…\Local\Packages\Studio.PhotoEditor_2026`. Keep the root, the nearest parent and the full name while they fit. Show the full path in a tooltip on the source row or sector. The copy command takes the full original name. For the virtual "Shared data" sector, show its name and the transitions to the paths of the individual names. Do not invent an address for a sector.

Hovering does not change the scan priority and does not request metadata from the disk. [We hold only the target](dynamic-map.md). The sector under the cursor stays in place, neighbouring branches are updated. When hovering over the list, we hold the row and the sector tied to it. The other rows may change places. The note "Sector pinned" explains the temporary discrepancy between the angle and the number. After the pointer leaves, we restore exact proportions.

A click opens the shown folder, even if after recalculation another one would have been at this spot. If the folder itself has disappeared or been replaced, cancel the gesture with an explanation. When the window is resized, redraw the map with the current data. Show a stop, a disconnection and a loss of rights at once.

## Short labels

First we show the result. If help is needed, we give one short explanation and a clear action. Technical details are available on request. When there is a risk of deletion, we keep the names, paths, consequences and what we are not sure about.

| Situation | Text |
|---|---|
| The amounts match | "On the map · 334.7 GB". "The size matches the system data". We hide the row "Not on the map · 0 B" |
| Data is still arriving | "Not on the map · 52.3 GB". "The check is still running" |
| The reason for the discrepancy is unknown | "Could not find out what takes up this space" |
| Not enough rights | "No access", the exact path, "How to open access" |
| Link to a folder | "Only Latest will disappear. The Build folder and all files will remain" |
| Cloud | "Files may disappear from the cloud and from other devices" |

We hide a zero difference only when the known values are exactly equal. We show a small difference in smaller units. For an unknown size we write "Size unknown". We keep a confirmed 0 B on a separate link and explain where the file is counted. Skipped items remain available even when the totals match.

## Actions with an object

The menu opens with the right button on a sector or row, through "…" in the list or Shift+F10. At the top are the name and path. The commands depend on the object type. A shared group offers both paths, a separate link offers the properties and the consequences of deletion. On a disconnected disk, viewing of the collected data remains. Going to the shell and actions with the file are unavailable. Mouse buttons 4 and 5 control the history. For a verified object there are separate commands "Move to the bin…" and "Delete without the bin…".

In the mockup the path can be selected and copied with Ctrl+C or ⌘C. The item "What happens on deletion?" shows an example of the consequences. Deletion commands and calls to File Explorer or Finder are not executed. In the build, check NAV-02 and SAFE-02–06 with real system dialogs.

### Menus and questions on Windows

The menu of the right button, the lists of choices in the settings and the questions before a deletion and before administrator rights are windows of the program. They follow its theme and its language. The system message box does neither: its buttons are in the language of Windows.

- **Menu.** The arrow keys, Home, End, Enter and Esc work. The main window stays active. A press outside closes the menu, and the right button opens the menu of the other object at once.
- **Question.** Enter presses the button with the ring, at first **Cancel**. Tab and the arrows move the ring, Esc cancels. A key that was held before the question does not answer it.
- **Windows 10.** The signs are from Segoe MDL2 Assets, which Windows 10 and 11 both have. Windows 11 rounds the corners, on Windows 10 they are straight.

The choice of a folder and the request of Windows for administrator rights stay windows of the system. A Mac shows its own menus and questions.

## What happens during waiting and disconnection

Below are scenarios for the [failure matrix](failure-matrix.md). A state belongs to a specific source. The status bar stays visible when details are opened. Additional windows must not take over control when an error appears.

| Event | What is visible and available |
|---|---|
| The volume list is slow to arrive | Ready volumes are available at once. For the others the stage of detection is shown. A path can be entered manually |
| The disk takes long to read a folder | The time since waiting for this request began and its path. In the details, the last successfully read path separately. The duration by itself is not an error |
| "Skip" pressed | The single branch is marked as skipped. Other work continues within the device limit. If it was the last branch, the result is "Done with a skipped item" |
| "Stop" pressed | The scan of the whole chosen source is stopped. The unfinished OS request is visible. Its late reply does not change the map. Confirmation of the stop does not guarantee safe removal |
| Repeated check | Wait for the old request to this area to complete. Check the identity of the volume and path. On command, read again only the skipped area, update the ancestors and the balance, keep the current folder |
| Connection lost | Show uncertainty until the disconnection is confirmed. Do not treat a failure of one folder as a failure of the whole volume |
| Disconnection confirmed | Keep the map with its time and the mark of incompleteness. Allow transitions through the collected data. Forbid commands that access the media. Offer "Check the connection" |
| A drive with the same letter or name has returned | Check the source itself. If identity is unknown or differs, keep the previous map separately. Do not resume commands, including deletion |

An example of checking the arithmetic. The archive disk has 387 GB used. At first the map has 334.7 GB. The difference of 52.3 GB is not the size of the hung folder. A retry gave 43.2 GB. The contribution of Backup grew from 87.6 to 130.8 GB, the map now has 377.9 GB. We show the remaining 9.1 GB separately without guessing about the reasons.

## Colour and meaning of a sector

I propose to start with a scale **relative to the open area**. In the root, 100% is the used space reported by the OS, when the coverage is comparable. In a folder, 100% is its current contribution to the map. All rings use one base until the user changes the folder. The scale label names the area. The size and percentage are duplicated as text. For a zero or unknown base we do not calculate a share.

An example from the mockup. The disk has 368 GB used. 122.4 GB is found in Users, of which 104.2 GB is in Alex. In the root, Alex takes 28.3% of the used space. After entering Users, the same 104.2 GB makes up 85.1% of the open folder. The folder becomes more noticeable without reading again and without any change in the number of bytes.

In the mockup, clicking the scale switches between three ways of colouring.

| Mode | What is visible | Limitation |
|---|---|---|
| Share of used space or share of the folder | Blue small shares, then teal and warm large ones. It is visible where the bytes of the whole open area go | On entering a folder the colour changes. A label of the base is needed |
| Share of the parent | On each ring the largest children of their folder stand out | The only file in a tiny folder gets the brightest colour. Different branches cannot be compared by colour |
| By folders | Colour keeps the membership in a large branch | Size has to be compared by angle and numbers |

In the first version the scale reached the warmest colour already at 33%. In the Atlas folder both branches with shares of 57% and 43% then looked the same. In the current mockup the scale continues to 100%. The trial reference points are 0%, 2.5%, 8%, 18%, 38% and 100%. Between them the hue changes smoothly. What matters for evaluation is the speed of finding a large branch, the number of wrong transitions and readability as the map grows. On a press, keep both the geometry and the tooltip of the chosen version.

### Links, skipped items and refinements

| State | How it looks | What opens |
|---|---|---|
| Two hard names | A purple "Shared data" sector, a chain next to each name | Link type, size, common parent, both paths, properties of each name, going to the map and to File Explorer or Finder |
| Symbolic link or Junction | A purple icon with an arrow and the type in text | Separately the path of the link itself, the known target and the action to go there. Reading the target requires an explicit command |
| Inaccessible folder | A red lock and "No access". An accessible ancestor has a small lock, the ordinary colour of its known part is kept | The specific path, the restriction, a way to request access, repeat the check or leave it skipped |
| Read error, vanished file | A warning with the reason in the list of skipped items | The last operation, time, system reason and a possible retry. Requesting rights will not help here |
| Cloud | A cloud icon and the placement state | Local bytes and logical size separately. Hovering uses the already known metadata |

Hovering over a sector shows the path, contribution, share and number of files. Hovering over an icon explains its particular meaning. The same explanation is available on focus and on click. For an inaccessible folder without a size we keep the row and the reason, and assign it no angle. If the size is known only partly, we mark it "Found" with the number of skipped items. Marks do not replace numbers.

A shared sector has no delete command. Before an action with a specific name, it has to be shown which paths will remain, and the effect of permanent deletion has to be estimated separately. In the example with media.pak, after deleting one name the second remains, 8.9 GB continue to take up space. For APFS, checking the shared blocks for the selection can refine the estimate. We show the previous and the new value with the reason, keeping the selected folder.

## Scenarios for discussion

1. On the system disk, open Users and compare the colour of Alex before and after the transition. Clicking the scale under the map, compare the colouring relative to the open folder and the immediate parent.
2. Hover over a lock, open the skipped items, choose "How to open access". Check whether it is clear which folder exactly access is requested for and why the other skipped items will remain.
3. Open "Shared data" → "Properties" → "Show the consequences". Switch the calculation to both names. In both cases, right after moving to the local bin this example frees 0 B. After permanent deletion of both names, the possible gain depends on other links and snapshots.
4. In "Shared data", choose "On the map" for the path through Projects. In Atlas, open Latest. Compare the path of the symbolic link itself, the Build target and the consequences of deleting the link. Going to the target is done with a separate button.
5. Switch to the archive disk, return to the system one and check the open path. Reduce the window width until "More" appears. In the mockup with short Windows drive letters, all three labels fit even at a width of 320 pixels. In the macOS example, at the same width the disconnected USB goes into "More".

## Scope of the check

In the second series on placeholder data, three states were checked: "Viewing a folder", "Waiting for the disk" and "Disk disconnected". In a local browser the following were checked: hover, focus, shortening of a long path, keeping the map size when a label changes, a skip with a volume switch, cancellation with late completion of a request, a successful retry and viewing a disconnected disk. Eight width values from 320 to 1024 pixels were checked. Response time, recovery and connection refusal are simulated. This is not a check of drivers or the file system.

The mockups show a placeholder frame of an already started scan. On entering a folder, a change of priority is played out. Volume switching, sizes from 320 to 1024 pixels in width, colouring options, opening skipped items and transitions along hard names were checked. The data, duration and paths are placeholders. System permissions, file operations, shell integration, real delays, screen reader accessibility and work on both OSes require checking in a build. Items START-04, MAP-08 and MAP-09 in the [checklist](acceptance-checklist.md) remain open.

## Application icon at the final stage

User story. I want to recognise the disk map by the icon at once and remember why I open the application — to see what takes up space.

The idea for the sketch is an eye with the circular map from the application repeated in its centre. The central circle becomes the pupil, the coloured sectors around it form the iris. Keep the characteristic steps of the outer rings and one large sector that immediately draws the eye. For a small icon, simplify the drawing to a few large sectors.

At the final stage, compare a variant with an eye outline and a variant with just a round iris. Check whether the disk map is recognised and whether the eye is perceived as a video surveillance icon. The choice of drawing remains open.
