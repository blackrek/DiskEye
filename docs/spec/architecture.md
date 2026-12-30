# Stage 2. Architecture and choice of stack

**The working choice** is Rust for the tree and map calculation, C++20 for reading and Win32, Objective-C++ for AppKit. The worker is started from the same file and talks to the core over two channels. Opening a folder changes the reading priority. This option is recommended for further development. The 1.0 release requires separate checks.

The installed DiskEye read Data in 13.85 s. The map shows 477.80 GB. 290 access refusals remained. After the measurement, a mode choice without a separate dialog at start was added.

NTFS and APFS have been checked. The estimate in the confirmation accounts for shared names, NTFS streams and the own blocks of APFS. On a Mac, before a wide scan you can choose a single folder, set up access or cancel the scan.

The one-time check added 5.48 GB. 193 of 290 folders opened, and another 262 closed ones were found inside them. Both builds now show new refusals separately. On a Mac the one-time confirmation was checked with a separate worker.

Check of Data and two cloud branches. Counting shared names and full clones, 1.709 GB was added. Two transitions to other volumes are separated from the 290 access refusals.

**Check of C with UAC**. One request for reading. 87 of 107 folders were opened on the second attempt. 16.804 GB was added to the map without a full scan. The sizes of the NTFS file table and of the shadow copy storage are shown separately. For large requests, writing and reading run in parallel.

**Disk balance**. Three totals exact to the byte on hover. A repeated permission check shows the change of the overall total with hard links taken into account. APFS snapshots are checked while a volume is scanned. The size is not calculated from the number of refusals.

**Map accuracy on NTFS and APFS**. The prototype shows the used space reported by the OS and the total on the map separately. On C, additional streams were checked on request. On Data, 9.87 GB of repeats in 14,360 clone groups was excluded. Full scans took 10.88 and 13.78 s. This is one observation each, without a mass check of streams.

**Check of 23 December.** The time of the scan and of the reconciliation is separated. Different start conditions were checked on a warmed-up C, and a minute of work with system notifications was measured on C and Data. For Windows, counters of allocations and handles over 40 cycles were added. On a Mac, a compact disk selection screen lowered the startup memory. The initial figures of the combination are kept below for comparison.

| Target | Result of the combination | What remains |
|---|---|---|
| PERF-01 | Hidden window to the initial frame in 29 and 156 ms by the median of five passes of C and Data | Visible window, input readiness, cold and first start |
| PERF-02 | Entering a folder and returning during a scan succeeded in ten passes of ten. After cancellation a partial map remained | Windows timer pause of 505 ms, 100 actions with real input and p95, a hung source |
| PERF-03 | The largest sum of samples is 249.1 and 235.7 MiB. On a Mac before the scan starts 69.2 MiB, above the target | Mac startup memory, margin on Windows, effect of scale and large names |
| PERF-04 | Medians of repeated scans: C 12.40 s, Data 12.80 s | A separate pass of C with reconciliation of 48 files took 52.95 s. Separate the time of the scan and of the reconciliation, check a cold start |
| PERF-05 | Change, stop, loss of the source. A minute after the map is closed 38.6 and 70.6 MiB | Growth on Windows after 40 cycles, physical removal and a hung driver |

**Shared files.** The [updated build](../guide.md) separates the reasons for skipped items, shows all the found paths of a group and counts a disputed file once after reconciliation with the OS. The first measurement confirmed that the previous counter depended on the order in which the same set of records arrived. A new scan does not require refining the whole disk file by file. For now only the detected discrepancies are checked. Next, measure a stop inside the reconciliation, the handling of a hung path, the reaction to a replaced parent folder and the behaviour of the interface when the selected group disappears.

**Checked on prototypes.** Native windows on both OSes are built in C++20. An artificial map of 602 sectors, press and hold, transitions and repeated rendering into a buffer were checked. A thread and a separate process were compared on three real folders. A separate process remains the first candidate. On WinSxS there is no consistent loss over six pairs. On the short scan of System32 the cost is noticeable, so start the worker once for the chosen source and keep it between transitions. In both options, when the source changes, the old session immediately stops accepting data.

**The recommendation after comparing C++ and Rust** is to take Rust for the common core of the next prototype. On two million names the saving in tree building time was 72 ms on Windows and 12 ms on a Mac. Peak memory differs by less than 0.1 MiB. Both options passed the reconciliation. The advantage of Rust in this project is also connected with control of data ownership when frames change and on cancellation. The boundary between the languages adds work and requires separate tests.

[Scope of 1.0](v1.md) · [Register](requirements.md) · [Acceptance](acceptance-checklist.md)

## Proposal for the combined prototype

| Part | Choice | What to check |
|---|---|---|
| Common core | Rust, static library. A single owner of the tree in the main process. Recalculation in the background | Real variable-length names, volume and file IDs, groups with any number of names, partial update, folder priority |
| Windows | C++20, Win32, GDI for the disk selection, deferred creation of Direct2D and DirectWrite | Cost of the first disk selection, keyboard, scale, accessibility and compatibility with Windows 10/11 x64 |
| Mac | Objective-C++, AppKit and Core Graphics. For large tree blocks, check separate anonymous memory mappings | Startup, return of memory after the map is closed, rights of the application and the worker, macOS 26/27 on Apple Silicon |
| Reading | A separate process for the chosen source, on demand. Keep the native C++20 adapters for the first combination | Reconcile the coverage with stage 1, add the previously checked batch OS calls, adapt the number of operations. No elevated rights at start and no permanent service |
| Language boundary | A small versioned C interface. Commands, data batches and ready frames | The input buffer is borrowed until the call returns. A frame is immutable and lives until explicitly freed. Pointers into the mutable tree must not be kept. For errors, return a code and context |

**Next** — check the visible build and reduce memory consumption. Separately check the accuracy of disputed groups, the accessibility of controls and the work on slow sources. Until real delays and disconnections are tested, the [process checks](acceptance-checklist.md#reader-processes) remain open.

**When to revisit the choice.** If the exchange between the languages requires a copy of the tree, gets in the way of safe cancellation, breaks the startup limits or noticeably complicates delivery, compare the same scenario with a C++20 core. If memory is not enough for long names or a temporary index, first check the data representation against the results of compaction. Both languages showed practically equal consumption on the same structure.

## Grounds for comparison

The main question for this utility is whether you can open the map, enter a folder and stop the work while a particular disk is not responding. The second question is how much memory it costs to store two million records together with the interface. The language, the rendering and the process boundary can be checked independently.

## Architecture options

| Option | What we get | Where the risk is | Decision for checking |
|---|---|---|---|
| One process, background threads | Minimal initial costs, easier passing of batches | Hung calls occupy workers. Memory corruption while parsing data can bring down the whole application | The baseline for comparison on a local disk. A reserve is needed for another source |
| Main process with the tree, separate reading process | After a reading failure the map, the choice and the list stay available. Work can be limited per source | Cost of startup and transfer, protocol version, control of memory and unfinished calls | **First candidate.** Compare on both OSes with the same reading code inside the application |
| Local volumes inside the application, external sources separately | Less overhead for an ordinary SSD | Two execution paths. The source type is sometimes unknown in advance. A local disk can hang too | Fallback in case of a measurable loss of a separate process on a healthy SSD |
| A separate process owns the whole tree and returns frames | Isolation of computations, only visible data crosses the boundary | When the process is lost, the information for navigation disappears. Two active trees complicate the memory budget | Postpone. Keeping the map after a failure would require additional mechanisms |
| Permanent service with an index | Showing saved data again without a full scan | Database maintenance, background work, installation, storage of paths and staleness | Excluded from 1.0 by START-01 |

## Where the boundaries run

```text
Windows or macOS window
  ├─ Input, menus, focus, drawing a ready frame
  └─ Common core in the background
       ├─ Source selection, priorities, cancellation and load
       ├─ One tree, link index, recalculation of changed branches
       ├─ Map geometry, visible rows, properties, explanations
       ├─ Control channel → reading process → system calls
       └─ Data channel    ← record batches, errors, completion

Separate user commands
  ├─ Extended reading of only the requested area
  └─ Path check and the system bin with ordinary rights
```

### Who is responsible for what

- **The main thread** accepts input, resizes the window and draws what is already prepared. It does not wait for the disk, a reply from the worker, the building of the tree or a system icon. The list receives the visible rows. Stable object identifiers are reserved for the keyboard, the screen reader and the selection.
- **The common core** stores records in compact blocks and owns the indexes. Totals, grouping rules, colours, sector angles, finding the sector under the cursor, priority and transitions are checked by the same tests. Updates are applied sequentially to a consistent version. Expensive calculations are done in batches, so that the navigation queue does not stand behind a full grouping.
- **Platform adapters** obtain names, cloud and link attributes, identifiers, sizes, events, access and power. Windows passes the original code units of a name, the Mac passes the original bytes. The displayed string does not serve as a key. Support the full width of IDs. Use the results of the compaction experiments as a starting point.
- **Disk discovery** starts independently of the window. Requests for labels, capacity, network names and the shell are isolated from choosing a known path. The enumeration of all volumes and the reading of the chosen C: must not be put into one sequential queue.
- **Reading** is done by one worker per active source with a limited number of jobs inside. It receives priorities and schedules directories on its own. There is no separate request from the main process for each directory. The limits are divided between the volumes of one physical HDD. Check the initial hypothesis of two reading workers running at once, keep one slot for switching. Discovery has its own limit. When the limit is exhausted, show the queue and allow cancellation. Hung instances also count towards the limit.
- **Privileges and changes** are separated from the ordinary scan. On Windows the elevated process started on request can only read a limited area. On a Mac access is requested in the context of the application. Check the rights of the worker on both OSes. A specific, re-checked name is passed to the bin with ordinary rights. For a result that cannot be matched, "Result unknown" is shown. A change command is not repeated after a failure.

### Exchange and cancellation

1. The window and the path selection appear before the worker is ready. On Windows, check starting the same file in reading mode without creating a second window. On a Mac, compare an embedded executable in the application bundle with [XPC](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPSystemStartup/Chapters/CreatingXPCServices.html). For XPC, separately check delivery, rights and first start time.
2. Pass the format number, the volume session, the scan number, the branch version and the batch sequence number. For records, pass a reference to the parent, the original name and the metadata. Restore the full path on request. Check lengths, bounds of record references and counters. A damaged batch is not published. A missed sequence number causes a recheck, not a silent completion.
3. Start with 64 KiB per batch, send an incomplete one after at most 10 ms of active accumulation. Send the first results and errors at once. The initial hypothesis is up to eight batches pending per source, 512 KiB of payload plus service buffers. On overload, slow down new reads. Control, cancellation and release of resources work regardless of how full the queue is. The numbers require measurements.
4. After processing a batch, the main process saves the data in the tree, frees the buffer and prepares a new frame if needed. The frame holds the geometry of the visible elements, short labels and identifiers. Intermediate frames may be skipped. Batches of reading results must not be lost. An active gesture is tied to the shown frame, invalid commands are withdrawn at once.
5. On a stop, immediately change the state in the window and close the acceptance of results of the old scan. Then request system cancellation. [Microsoft describes the limitations of I/O cancellation](https://learn.microsoft.com/en-us/windows/win32/fileio/canceling-pending-i-o-operations). Immediate completion of a driver call cannot be counted on. A new choice uses an independent queue. Forced termination is to be considered only for isolated reading. If the process still exists, do not consider its resources free.
6. For a hung branch, keep the accessible part of the tree and the path of the error. After the worker crashes, do not declare the map complete. Resume only with a check of the source and a new version, without mixing old and new messages. For operations with an unknown outcome, only reconciliation is possible.

### What the first experiment showed

On the test machines with Windows and Mac, four batches of 64 KiB were delivered in 0.114 and 0.076 ms by the median. A repeated start of an empty worker took 20.33 and 2.19 ms. The first start of a fresh file on a Mac took 611 ms. Therefore a direct start of the worker in the chain of showing the window is excluded from the main option. Transfer through a pipe should be checked first. Shared memory is to be introduced only if there is a measurable problem with copying.

## Stack options

| Candidate | What is shared | Advantage for our task | Main cost and grounds for the decision |
|---|---|---|---|
| **C++20, Win32 and AppKit** | Core, window model, geometry, input events and tests | Control over the placement of records, direct access to the already studied APIs and system graphics. A small external delivery is possible | Two shells, manual work with accessibility and data lifetime. Check with memory diagnostic tools and tests of damaged batches. First candidate |
| **Rust, Win32 and AppKit** | A similar core in Rust, a narrow boundary with the interface | Control of data ownership is useful for map versions, cancellation and background tasks. Both [target architectures are supported by Rust](https://doc.rust-lang.org/rustc/platform-support.html) | Calls to system APIs and the connection with AppKit require a separate check. Compare with the same shells and data set. The main alternative |
| **C++ and Qt Widgets** | Additionally a common window, list, settings and drawing | Reduces the amount of work with two interfaces. Custom drawing is possible in [QWidget](https://doc.qt.io/qt-6/qwidget.html) | OS adapters remain. For a dynamic delivery, take into account the [libraries and the platform plugin](https://doc.qt.io/qt-6/windows-deployment.html). First check the minimal delivery and memory. A reserve if two shells prove costly |
| **C# and Avalonia with Native AOT** | One model and interface, the experience of the C# measurement tools can be used | [Native AOT](https://learn.microsoft.com/en-us/dotnet/core/deploying/native-aot/) allows starting without installed .NET. Convenient for quickly creating complex screens | A check of [Avalonia publishing](https://docs.avaloniaui.net/docs/deployment/native-aot), delivery size, memory peaks and pauses on update is needed. Do not judge by the PowerShell test rig |
| **Rust and Tauri** | Common core and web interface | Quick iteration on the map and settings | Dependence on [WebView2 and WKWebView](https://v2.tauri.app/reference/webview-versions/). Include the web view processes in the budget, check offline start on a clean Windows 10. Low priority with a limit of 20 MiB |

The ranking is based on the requirements. There are no comparative measurements of five finished applications yet. The size of the source archive or of a single executable does not answer the question about the full delivery.

### Conditions of the initial comparison

For Windows the proposal is Win32 system controls, a virtual list, [Direct2D](https://learn.microsoft.com/en-us/windows/win32/direct2d/direct2d-overview) for the rings and DirectWrite for text. For macOS — AppKit, NSTableView and a custom view with [Core Graphics](https://developer.apple.com/library/archive/documentation/Cocoa/Conceptual/CocoaDrawingGuide/Introduction/Introduction.html). The event loop, menus, accessibility and appearance are to be implemented with OS facilities. Check a remote session, a change of scale, loss of the graphics device and a fallback way of drawing.

For the first option choose C++20 with MSVC on Windows and Apple Clang on a Mac, Objective-C++ only at the AppKit boundary. For a common build consider CMake. On a Mac, Swift with [C++ interoperability support](https://www.swift.org/documentation/cxx-interop/) is also possible. Start with one shell per platform. For the second option, link a static Rust library through a small C interface with explicit buffer ownership. Pass commands and ready frames with a limited lifetime. Do not pass library objects, exceptions or the tree one name at a time across the language boundary.

On Windows, MSVC 14.42, SDK 10.0.22621.0, CMake from Visual Studio and the .NET SDK are available. On the test Mac, Apple Clang, Swift and SDK 27.3 are available. For the comparison on both machines, rustc 1.100.1 without Cargo was used temporarily. The compiler was verified by the checksums from the Rust manifest. The temporary directories were removed. Compilers are not required to run the built program.

## Order of selection

1. **Window and first frame.** Draw working rings, a list and a path from the same artificial snapshot on both OSes. Check resizing, press and hold, input, accessibility and starting without an installed development environment. Measure separately the showing of the window, the readiness to accept a choice, the first rendering and the memory with graphics initialised.
2. **Reading boundary.** In the same application, switch the executor between a background thread and a process. Compare the same set of files, coverage, time of the first branch, full pass and total peak. Artificially delay the second source, fill the queue, cancel a pass and return a late batch. Consider the fallback in case of a consistent loss confirmed by repeated series.
3. **Choice of core.** Compare C++ and Rust on the same sequences of records and one geometry. Tree building, a second hard name in another branch, an update with a rename and the memory peak of two million names are needed. Evaluate the cost of maintaining adapters and ownership errors along with time. If the main problem is the two shells, check Qt separately on the same frame.
4. **Decision.** First exclude options that break data safety, accuracy, self-contained start or responsiveness. For the rest, apply [PERF-01–05](v1.md), measuring the whole delivery and all processes. Show separately the cost of the first start after installation and after a reboot, the response delay with a hung source and the memory when idle. If a target is not reached, name the discrepancy before choosing.

Until these checks are complete, the choice of stack is preliminary. Restrict the scan in prototypes to reading. Check the bin separately on isolated temporary data.
