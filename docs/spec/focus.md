# Finish reading the open folder first

Stage 1. A proposal for [MAP-05 and IO-05](requirements.md). [Map behaviour](dynamic-map.md) · [Checks I01–I07](failure-matrix.md)

## What happens after entering

I propose giving the open branch the next free read operations. When the available subfolders run out, the general scan continues by itself. The map stays on the chosen folder and keeps the zoom, selection and history.

1. The user enters a folder by a click, by the keyboard or through a path. The map immediately shows the data already known. Hovering, selecting a row or opening a menu do not change the reading order.
2. While the branch is not read, issue work from it first. Take into account both the directories already waiting and newly found descendants. If the folder itself has not been enumerated yet, start with it. Membership is determined by the chain of entries in the tree of the current source. A similar beginning of a name, the same hard link ID or a symlink target are not suitable for this.
3. Keep the queue of the other directories and the issued requests. If there is only one request in progress in the branch, let the other free workers read outside. Respect the [overall device limit](parallelism.md). For an HDD with one active read, switch at the nearest safe boundary. Check on the prototype whether it is possible to yield after a batch of a very large directory. The tested probe switches between directories.
4. When there are neither waiting nor running operations of the branch in the first pass, remove the priority automatically. The operation of a parent counts as finished after the found descendants are registered. Reflect a skip because of permissions, disconnection or an explicit refusal by the user separately. Repeated checks, new events and the search for external names must not hold the queue endlessly. If the whole session is stopped, there is no continuation.
5. Going deeper, to a neighbouring folder or back replaces the former priority with the last meaningful choice. Returning to the root, opening an already finished branch and moving to the virtual sector of shared data remove the folder reading priority. The previous results remain. The history of moves does not turn into a queue of demands to finish scanning all visited paths.

### What to show

| State | Example text |
|---|---|
| A branch is chosen, the source is busy | "Reading System32 next · Waiting for the disk to respond" |
| Reading is in progress | "System32 first · Found 10,662 files" |
| Reading is finished | "Folder read · Continuing the scan of disk C" |
| There are refusals | "Folder partly read · 2 skipped items" with a jump to the paths and reasons |
| An additional link is found | "Size refined · One more name of a file found" with a jump to the shared data |

For example, during the first read a file with a size on disk of 2 GiB is found in A. Later a second name of the same file is found in B. In one update, move the 2 GiB into the shared sector of the nearest common ancestor, leave both names in their folders and explain the change of the sum in A. If A is open, leave the user there and let them go to both paths. Reset a previous deletion confirmation. The phrase "Folder read" describes the coverage of the directory. Completeness of links and the [forecast of freed space](link-actions.md) require a separate check.

### A long branch and a slow medium

For a short move, full preference for the branch remains the first candidate. With long continuous work or frequent changes of choice on a fast local disk, check giving part of the operations to the rest of the queue. The 7 out of 8 variant below was measured by the number of issues when both queues are present. The duration of reads differs, so this is not a share of working time. The threshold for switching to such a mode is still to be checked. On a single-operation HDD, do not alternate directories mechanically by this rule.

With a hung call, the timer, cancel, the already collected map and the choice of another disk stay available. Do not promise to continue reading on the same device if its whole limit is taken. Do not start extra requests bypassing the limit. The priority does not mean consent to move to a network volume, to download a cloud file or to elevate rights.

## Windows check

The following tables were obtained in a sandbox. In a repeat outside the sandbox, the total for C was 14.854 s with the ordinary queue and 14.867 s with priority. The time until System32 finished after the move was 10.744 s and 25 ms respectively. At the moment of entering, the amount of the part already read differs between series.

Ordinary rights, Windows, NTFS, 16 workers. The probe uses the same metadata collection, ID calculation and check of shared sectors as the previous series. The modes differ in the choice of the next directory. The script imitates one entry into System32 a second after the start. The branch is marked up in advance for measurement; before entering, issues follow the general order of discovery. Rendering, the search for an arbitrary branch by a click and interface latency were not measured.

The waiting time is counted from the acceptance of the choice to the completion of the last directory request of the branch. Inside it there are 25,011 file names and 1,704 attempts to read directories. By the moment of entering, in the series from the root of C, 10,662 names and 200 directories had already been processed, and another 140 directories of the branch were waiting to be issued. The total time of the whole source includes the check of shared data.

### Scan of C:\Windows

Nine passes, three in each mode with alternating order. The trial pass is kept apart. Medians in each column.

| Issue of the next directory | Until the next issue inside | Until the branch is finished, median and range | Completed outside during this time | Whole source |
|---|---:|---:|---:|---:|
| In turn | 2,713 ms | 3,184 ms (3,038–3,215) | 34,210 | 4.281 s |
| Open branch first | less than 1 ms by the counter | 100 ms (93–112) | 17 | 4.071 s |
| 7 issues inside, 1 outside | less than 1 ms by the counter | 120 ms (108–127) | 231 | 4.245 s |

In all nine cases there are 184,810 names, 45,130 attempts to read directories and 49 access refusals. Between the extreme totals of the distributed volume there are 4,096 bytes; the disk remained in use. The time until issue was measured in whole milliseconds. Completions outside the branch include requests started before the choice.

### Scan of the whole C

The first three, the repeat without priority and the control with the former probe were run one after another. One pass per row.

| Order of runs | Until the next issue inside | Until the branch is finished | Completed outside after the branch | Whole C |
|---|---:|---:|---:|---:|
| In turn | 6.453 s | 57.632 s | 185,722 | 83.694 s |
| Open branch first | <1 ms | 0.124 s | 683,984 | 45.089 s |
| 7 inside, 1 outside | <1 ms | 0.131 s | 683,431 | 44.694 s |
| In turn, repeat | 5.947 s | 31.380 s | 185,454 | 43.590 s |
| Original queue without measuring the move | — | — | — | 45.358 s |

In all five passes there are about 2.10 million names, 665 refusals, 200 skipped redirections, 124,043 name repeats. The tree agrees with the sum of unique data with corrections in every pass. The first pass is slower than the others. The cause has not been established. Caches, background load and the state of the file system are not isolated. The former 13.47 s on another state of C did not reproduce in this series even in the control. The whole spread cannot be attributed to the issue order, nor can a resulting speed be promised. Early completion of the chosen folder was also observed in comparison with the repeated pass.

## macOS check on the test Mac

22 December 2026, macOS 27.3, APFS, on mains power at the start of the series. Four workers, an ordinary account, no sudo. The probe was prepared on the basis of the shared space study. Automatic idle sleep was prevented while the process ran. Compilation in a separate temporary folder on the Mac. Only metadata was read from user data. The log contains aggregates without names of user files.

The priority was measured in two source trees. In the first, Frameworks from /System/Library was entered 250 ms after the scan was started. In the second, Library from /System/Volumes/Data was entered after a second. This is the system-wide Library on the data volume, separate from ~/Library. The probe skips links to other volumes, directories marked as offloaded, CloudStorage, Mobile Documents and service areas according to the scan rules.

Every run starts with a breadth-first scan. For the measurement, the branch is marked up in advance. Until the moment of choice and in the control mode, the general order of directory discovery applies. When the next worker is free after the set time, the moment of entry is recorded. The waiting time is counted from it to the completion of the last read attempt inside the branch. New subdirectories are added before the mark that the parent is finished. The time of the whole pass includes grouping of shared data. Compilation, rendering, processing of user input and the search for an arbitrary node by a click are not part of the measurement.

When there is work both inside and outside, mode 1 gives the next operation to the chosen branch, mode 8 directs every eighth one outside, mode 0 keeps the common queue. When there is nothing more to give to the chosen branch, the free workers continue the external scan. Operations already started are not interrupted. The sequence 0 → 1 → 8 → 8 → 1 → 0 reverses the order of the modes in the second half of the series. Caches were not reset.

### Frameworks

All six passes found 25,576 file names inside the branch, 15,826 requests to directories of the branch and not one refusal inside it. In total the tree has 281,288 file names. In the first pass, 13 names had been found inside the branch at the moment of choice, in the other five 52 each. Even in the repeated control pass after warm-up, the branch finished noticeably later than with priority.

| Queue | Wait after entering, both passes | Whole scan with grouping |
|---|---:|---:|
| Ordinary | 2.642 and 1.347 s | 2.898 and 1.603 s |
| Open branch first | 132 and 139 ms | 1.772 and 1.394 s |
| 7 inside, 1 outside | 175 and 178 ms | 1.622 and 1.574 s |

### Library during a scan of Data

In the six counted passes, exactly 4,908 names had been found inside Library by the moment of entering, 782 requests to directories were completed, and another 464 were waiting to be issued. In every pass, at the end of the branch there were 85,648 names, 25,680 requests to directories and 19 access errors. For the map this is "Folder partly read · 19 access errors". Only counts were transferred to the Windows computer in this experiment. From the aggregate one cannot name the specific paths with errors or consider all errors to be different folders.

| Queue | Wait for the branch after entering | Completed outside the branch after it finished | Whole Data with grouping |
|---|---:|---:|---:|
| Ordinary | 28.667 and 27.301 s | 109 and 107 | 29.718 and 28.356 s |
| Open branch first | 0.821 and 0.830 s | 330,971 and 332,012 | 28.832 and 29.240 s |
| 7 inside, 1 outside | 1.166 and 1.121 s | 327,586 and 328,342 | 29.944 and 30.632 s |

The average wait with full priority is 0.826 s against 27.984 s in the ordinary order, about 34 times less. The whole Data took 29.04 s on average in both variants, rounded to hundredths. Two repeats per mode allow judging the gain on this branch. They do not determine the exact cost of the priority for other disks.

Of the 2,028,672–2,028,681 available names on Data, confirmed groups of links and clones were taken into account. In every counted pass over the whole source, 211 EACCES and 79 EPERM errors were registered, with no other read errors. In the last planned pass of the ordinary queue, the check of one inode showed a mismatch of the stream ID or the data sizes. One other read error was also noted; a connection between the events has not been established. The row with identityChanged is kept in the log; a separate successful repeat went into the calculation. In total the log has 13 passes over two sources, of which 12 are counted.

**Proposal for MAP-05 and IO-05.** On entering, immediately give the available operations to the chosen folder. With work inside it, the 7 to 1 mode allowed 3,573 and 3,564 requests to be completed outside while waiting for the branch, but added about 0.32 s to its average wait. For an ordinary short move, prefer full priority. Leave the question of the share of external operations during long reading or frequent folder changes for a separate check. Removing the priority after the available part is processed and continuing the common queue were confirmed in both experiments with refusals.

## Limits of the check

The summary and the integrity checks verify the balance, the number of completions, the reachability of the target and the continuation of the scan. The navigation model separately checks six orders of switching between three folders, returning, a similar name, nesting, a refusal, a late completion, one available slot and cancel. The model does not measure interface time, a really hung call or the safety of deletion.

The macOS check verifies the number of completed requests, the time boundaries, the presence of work at the moment of choice and the balance of groups. For both prototypes, check separately the first visible changes after entering, a long directory, the effect of frequent moves, work on limited power and the time until the final check of links.
