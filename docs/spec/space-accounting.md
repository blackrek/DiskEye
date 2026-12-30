# How much space is used and how to show it

Stage 1. Accepted: the shared sector is located in the nearest common folder, with [properties and paths](link-actions.md) revealed. [Register](requirements.md). Disk volumes here are in decimal GB (10⁹ bytes), test files in MiB (2²⁰ bytes). All calculations and comparisons are done before rounding.

## What to show when a disk is opened

Immediately display the capacity, used and available space according to the OS. The rings break down the used part. Show free space and the reserve separately on the disk bar. In the centre, write "Found so far" during the scan and "Counted in files" after it. For a folder, the centre shows its contribution to the current map. Do not replace the used value of the disk with the sum of files.

| Fresh reading right after the corresponding scan | Used according to the OS | Allocated by all names found | After excluding known repeats | Not attributed to files |
|---|---:|---:|---:|---:|
| Windows C, NTFS | 402.25 | 398.90 | 366.13 | 36.12 |
| Mac, APFS Data | 506.30 | 492.83 | 479.30 | 26.99 |
| Mac, APFS System | 13.84 | 14.61 | 13.57 | 0.27 |

The estimate by files is 91.02%, 94.67% and 98.03% of the corresponding OS reading. The share does not measure the accuracy or completeness of the scan. Double counting can hide skipped items. On C, before corrections, the difference looked like 3.35 GB; on System the sum of names even exceeded the used space. The columns are rounded separately. Scanning a live system takes time; it is not an atomic snapshot. The used counter of C changed by 4.97 MB during a pass, that of Data by 4.07 MB.

### Figures on the card of a file or folder

| Label | Value | Can be added up across sectors |
|---|---|---|
| File size | Logical lengths of the available names, stating which streams are covered. For a sparse or cloud file the value can be very large | Only in a separate view of logical sizes |
| Counted on the map | Allocated local bytes within the scan, with corrections for confirmed repeats | Yes, for neighbouring sectors of one level |
| Uses shared data | Bytes reachable from the folder that have been moved to a shared sector higher up. A jump to it and the list of known paths | No. This is an explanation |
| May be freed | A separate estimate for the chosen set after final deletion. Labelled "Unknown" when there is not enough data | No. Calculated anew for the whole set |

Moving to the bin on the same disk by itself keeps the data. The warning must not promise immediate release. Several names, open files, clones, snapshots and sync affect the result. Before the action, check again the object, type, number of names, coverage of the selection and the provider. After the action, check the affected folders and the OS readings. On an active disk, a change of free space by itself does not prove the effect of a specific operation.

## How to distribute what is shared

**Once, in the nearest common folder of the known paths.** It is a separate expandable sector "Shared data". It has no path of its own, no delete command and no copy path command. Inside, show the type of link and the real objects that can be navigated to. On the levels above, this volume is part of the folder sum in the ordinary way. In separate child branches, leave the names visible with an icon and a link to the shared sector, even if the branch has no bytes of its own. For zero sectors, an accessible row in the list is needed.

Example. Folder P has two subfolders. A has 3 MiB of its own, B has 5 MiB. Each holds a name of one 8 MiB file. By assumption there are no other names.

| Where we look | Takes up on the map of P | What the user also sees |
|---|---:|---|
| A | 3 MiB | Another 8 MiB are shared with B. 11 MiB by names |
| B | 5 MiB | Another 8 MiB are shared with A. 13 MiB by names |
| P → Shared data | 8 MiB | One file, two names. Both paths are available |
| Total P | 16 MiB | 24 MiB by names. 8 MiB would have been counted twice |

Deleting only the name in A leaves the 8 MiB reachable through B. After the check this volume moves from the shared sector into B. When both names are deleted, the data is potentially freed once after final deletion, if there are no other factors holding it. If one file has three names of 8 MiB each, the sector is still 8 MiB, while the correction to the sum of names is already 16 MiB.

When moving inside A on an already open map, keep the context of P. If the user scans only A separately, the local map covers all 11 MiB. With a name count of 2 and one name found, show "There is one more name outside the viewed part". Do not claim that the name is in B while the path is unknown. If another path is discovered during the scan, move the amount and update the ancestors in one operation, keeping the selection. Do not consider data to be "own" only on the basis of one found entry.

### Order of calculation

1. Separate sources by the real volume and the current session. Do not pass through redirections. A repeat of an already read path during an update replaces the former entry. Do not create one more name from a duplicate event.
2. Merge names by the confirmed file ID within a volume. For NTFS, check conflicting values by handle and check the ID again. Do not merge a zero, unsupported or unreliable ID. If the dispute is not resolved, move it into the information about inaccuracy. Do not choose the first or the largest number by reading order.
3. On APFS, after hard links, separately group the confirmed full clones of the main stream. Match the stream ID, the number of references to the stream, the allocated sizes and the availability of attributes. Count each group by all known paths of all its files. Do not merge separate streams and attributes automatically. One file can have both a clone and several names.
4. Find the nearest common folder by the components of the tree for each confirmed group. If all names are in one folder, add the sector there. If the paths diverge from the root, the sector appears in the root. Build the sums from the bottom up. With partly shared blocks, the exact ownership of bytes cannot be restored from these attributes alone. Keep the estimate with an explicit warning about possible overstatement.
5. For a selection for deletion, count the real names without including nested paths twice. Do not treat a clone as one more hard name. When the composition of a group is not fully known, show the limitations. For several clones, the individual private sizes cannot simply be added up.

## What Windows showed

The counters and the tree were obtained without elevation. The capacity of 448.901 GB is made up of 402.250 GB used, 46.525 GB available and 0.126 GB of reserve. The balance was checked in bytes before and after the scan. The reserve has already been allocated by the OS separately. Subtracting free space alone from the capacity would add it to the used data. On this C the user quota did not reduce the available space.

[Microsoft distinguishes actual values, those available to the user, reserves and pool limits](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/ns-fileapi-disk_space_information). Do not add the nested volume reserve to the full reserve. Check the balance by the returned fields for each source. When only [GetDiskFreeSpaceExW](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getdiskfreespaceexw) is available, take a possible quota into account. Global free space must not be subtracted from the user's limit. If the total volume is not confirmed, limit yourself to what is available to the user and the files found.

Of 2,192,062 names, 125,470 turned out to be repeats. 274 IDs with conflicting values were checked. All could be resolved. [A known peculiarity of NTFS hard links](https://learn.microsoft.com/en-us/windows/win32/fileio/hard-links-and-junctions) calls for caution with directory information. 86,720 groups with several names were found. The total correction is 32.77 GB (30.52 GiB); the shared data itself takes up 24.34 GB. Of it, 4.21 GB in 3,058 groups belong to the root of C, the rest is distributed deeper. In the whole tree, 37 folders with groups were needed. The sum over the tree with shared sectors and the sum over unique IDs matched to the byte.

**Additional NTFS streams.** A control on a temporary file with two names gave 1 MiB by FileStandardInfo and another 8 MiB in a named stream. [FILE_STREAM_INFO](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-file_stream_info) returned both streams. For this file the result is 9 MiB when all streams are counted once. Do not add the standard stream a second time. The full scan of C did not enumerate additional streams. The proposal is to refine on request for a selection and to measure the cost of a separate pass. For unavailable data, do not report "no streams".

654 access refusals and 180 skipped reparse entries give no subtree sizes. Possible reasons for the remainder also include NTFS overhead, directory metadata, additional streams and snapshots. The sizes of the individual reasons on C were not determined. Small resident files, compression and sparseness were examined separately. Cluster rounding of each file gives wrong results.

## What macOS showed

The first pass on the test Mac without sudo. At the moment Data finished, the container capacity was 994.663 GB, free 462.833 GB, used 531.830 GB. Of this, Data 506.295 GB, System 13.840 GB, Preboot, Recovery, Update and VM together 11.488 GB. The remaining 206,684,160 bytes belong to the discrepancy between the container and the sum of the roles. Do not move them into "No access" on Data. For System, the main table uses its own reading taken after the scan of System. Do not add figures from different readings into one balance.

[APFS volumes share the space of the container](https://support.apple.com/guide/disk-utility/add-delete-or-erase-apfs-volumes-dskua9e6a110/mac). On the card of the boot disk, show one common reserve of space, inside it the group of System and Data and a separate row for the other volumes. Take quota and reserve limits into account. What is available for writing according to the OS estimate, including potentially purgeable space, may differ from unallocated space. Do not add these values. [APFS snapshots and clones](https://developer.apple.com/library/archive/documentation/FileManagement/Conceptual/APFS_Guide/Features/Features.html) can hold the same blocks. Do not add the size of the boot snapshot to System a second time.

From 492.829 GB by Data paths, 2.843 GB of repeated names and 10.682 GB of repeats of the main stream of full clones were excluded. All 14,732 groups passed the check. In this pass they had no allocated resource stream. In 73 entries across all of Data, the sum of the two streams differed from the total allocated volume. The cause has not been established. Therefore take the total size of a file from the aggregate field, keeping a discrepancy flag. 104 entries with a sign of possible shared use, a number of full references to the stream not greater than one and a private size smaller than the allocated one call for caution. The exact number of repeated bytes cannot be derived from the difference of these fields.

In 15 groups of hard links and 14 groups of streams, the OS counter was higher than the number of objects discovered. This is a reason to warn about an incomplete composition. The specific location of the other names is unknown. For Data there were 211 EACCES refusals, 79 EPERM, three exclusions by the scan rules, including skipping cloud roots. For System there were 63 EACCES, 18 firmlinks skipped, two transitions between file systems and two exclusions by name. The scan took ordinary files into account, without the cost of the symbolic links and directories themselves. The permissions of an application with an interface may differ from those of SSH.

**The second pass with distribution.** The tree log shows on Data 9.670 GB of shared data in 552 folders, of which 4.618 GB are in the root. Here 2.772 GB fall to hard links and 6.898 GB to shared main streams of clones; no overlaps between them were found in this set. On System the total volume of the groups is 0.362 GB. The equality of the sum over sectors and the sum with repeats subtracted was checked separately for each volume. On Data the second pass gave 479.229 GB. The set of files changed in the time between measurements.

### Two control examples of APFS

1. A resource stream test in a separate temporary directory. Main stream 8 MiB, resource stream 64 KiB. After cloning and overwriting the resource of the second file, the total volume per name stayed 8,454,144 bytes, the main stream ID matched, refs 2 and private size 0 for both. So these fields do not distinguish the two versions of the resource. On the map, the shared main stream is 8 MiB; leave the resource streams of 64 KiB each in the estimate of each file with a note about possible overlap. A total of 8.125 MiB by this rule. Before the resource is changed, it may overstate the used space. A change of the first 64 KiB of the main stream separated the IDs, and the private size became 64 KiB for each.
2. A simple clone without a resource stream. Two names of different files of 8 MiB each with a fully shared stream give 8 MiB on the map, and the private size of each is zero. After they diverge by 64 KiB, each still reports 8 MiB of allocation. Output "up to 16 MiB for two files, some blocks are shared" instead of an exact sum of physical blocks. Do not replace the used space with the sum of the private sizes, 128 KiB. For one selected file, the private size is useful only together with the number of hard names and information about other streams.

The attributes were checked against man 2 getattrlist. ATTR_FILE_ALLOCSIZE relates to all streams, ATTR_FILE_DATAALLOCSIZE to the main one, ATTR_FILE_RSRCALLOCSIZE to the resource, ATTR_CMNEXT_CLONEID describes the data stream. ATTR_CMNEXT_PRIVATESIZE is used only as a hint for estimating what would be freed. On System the sum of this field is zero, with 13.84 GB used according to the OS.

## How to explain the discrepancy in the interface

| State | Text and action |
|---|---|
| Scanning is in progress | "Found so far 120 GB". The remaining area is labelled "Still counting". Unavailable paths can be viewed at once. No conclusion about the final remainder |
| The scan is interrupted | "Part of the disk was checked". Keep the map and the last confirmed reading. Do not present the remainder as a complete diagnosis |
| Only a folder or a resource with unknown capacity is open | Show what is found inside. Do not subtract the folder size from the used space of the whole disk |
| The accessible scan of C is finished | "Counted in files 366.13 GB. Not attributed to files 36.12 GB". In the expanded view, show separately the measured categories, skipped items of unknown size and possible reasons |
| For example, 70 of 100 GB found, 5 GB of service overhead outside the tree separately confirmed | Sectors 70 + 5 + 25. If service data could have got into the tree, show the 5 GB for reference only. Do not subtract twice |
| An estimate of 100 GB with 90 GB used | "The sum of files is 10 GB higher than the system reading". Check the units, volume boundaries, freshness of the counters, links and partial sharing. Keep the branch sizes, build the shares from the sum of files with an explicit label. Do not draw a negative remainder |
| The path is closed | For example, "Access denied. Size unknown". Group by reason and path. Offer one retry with suitable rights only for fixable refusals. For an expected system prohibition, explain the limitation |
| A cloud object without local content | For example, 5 GB logically, 0 bytes measured for the visible object. If a local cache of 1 GB is found, reflect it where it is located, without adding it a second time. A match of paths does not prove that blocks are identical. OneDrive measurements |

Known sizes may be subtracted only when the source, time and accounting area match, with confirmation that the categories do not overlap. For skipped paths, show the number and the reason. Do not distribute unknown bytes among them in proportion to the number of errors. A zero remainder does not prove completeness.

## Reproducibility and limits of the check

Windows extends the original probe in memory. The counters and the stream test use the standard token. The Mac script builds the probe from apfs.c; the --tree mode checks the distribution in a second pass. Aggregates and the designations of the own test files were saved. Only metadata was requested for user data. An application, reading the MFT, checking snapshots at block level and measuring the effect of actually emptying the bin were not part of these tests.

The check verifies the arithmetic of both Mac passes, of Windows and of the stream test. A separate model checks 24 and 720 permutations of two small sets, including a mix of clones with hard names, an identical ID on another volume, moving a group higher and nested folders. The model confirms that the rule is reproducible for known groups. It does not prove that the OS revealed all links on real disks.
