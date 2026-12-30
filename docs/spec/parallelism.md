# Automatic load tuning. A proposal for IO-02

**What the program does now.** The number of threads is chosen once, when a scan starts. A hard disk and an unknown disk are read by one thread, a network folder by 4, a solid-state drive by up to 16 on Windows and up to 4 on a Mac. On battery or with energy saving a disk gets 2 at most. A network folder keeps its 4: the threads wait for the server and take little processor time.

**Four threads for a network folder.** 30 December 2026, a Samba 4.17 server on a small computer, 6,287 files in 1,819 folders. The Mac was on Wi-Fi and on battery, with pauses that let its cache expire:

| Computer | 1 | 2 | 4 | 8 |
|---|---:|---:|---:|---:|
| Mac | 37.7 s | 24.9 s | **11.2 s** | |
| Windows | 3.3 s | 2.0 s | **1.3 s** | 1.0 s |

**Four threads on a Mac.** 30 December 2026, M1 Pro, macOS 27.3, a repeated read, the median of five runs:

| Folder | Files | 2 | 3 | 4 | 5 | 8 |
|---|---:|---:|---:|---:|---:|---:|
| /System/Library | 321,213 | 2.66 s | 1.94 s | **1.54 s** | 2.00 s | 1.84 s |
| /Applications | 426,486 | 1.39 s | 1.05 s | **0.87 s** | 1.22 s | 1.47 s |

The fifth thread also adds 60% of processor time. The performance cores of this processor stand in groups of four, so a fifth busy thread leaves the group. The process of the map used to have the same effect: it woke up for each of 26,000 small packets. Now it takes them once in a millisecond, and a whole scan of either folder became 20% shorter. On Windows the same pause made a scan longer, so it is only on a Mac.

**A clarification from full trees.** A series with compact storage showed close times at 8 and 16 concurrent operations on C and an almost twofold difference between 2 and 4 on Data. On C, p95 and total processor time are lower at 8. For the prototype, evaluate the gain on comparable sections after the initial phase of the scan. Do not carry the result on a separate folder over to the whole volume.

**A clarification after the check on WinSxS.** The initial algorithm below returned from eight workers to four too early in three experiments. The next variant takes into account the density of files in directories and the absolute response time. Both variants are still hypotheses.

The unit of control is the number of operations on a source that are waiting or running at the same time. The number of system threads and the way of execution will be determined later. If two volumes belong to one physical HDD, they share the limit, including when an update and an initial analysis run at the same time. A virtual disk, RAID, a USB bridge and an unknown topology require a cautious start. Do not find out the type at the price of blocking the window.

| Source | Start | Condition for growth |
|---|---:|---|
| Unknown, HDD, optical | 1 | Leave 1 as the base. For an HDD, check the benefit of a second read only on a test machine |
| Removable USB of unknown speed | 1 | Try 2 after stable work, if there are no errors |
| Explicitly chosen network | 4 | Eight add little on a small server. A common budget per server |
| Local SSD | 2 | Try 4, 8 and further up to the budget |
| Local NVMe | 4 | Try 8, 16, then up to the limit |
| Fast disk with a power limitation | 2 | Apply the table below and check the benefit of each step |

### Power and OS mode on Windows and macOS

**Proposal IO-04.** Take into account independently the power source, the OS mode, the thermal state if it is available, and the actual responsiveness. Do not change OS settings. The strictest limit applies. The figures are hypotheses for a local SSD and NVMe. These are limits of concurrently running operations; in the performance tests only the number of worker threads has been changed so far.

| State | Start → limit | What the user sees |
|---|---|---|
| Mains power, ordinary or performance mode | By device → up to 32 | Ordinary analysis. Raise the load only with a useful speed-up |
| Battery, ordinary mode | 2 → 4 | The same amount of checking, background refinements less often |
| Battery, confirmed performance priority | 2 → 8 | The next step can be checked with a stable gain. Performance mode does not oblige to occupy all cores |
| Energy efficiency priority, including on mains | 2 → 4 | Combine background updates |
| Explicit energy saving, including on mains | 2 → 2 | "Energy saving". Postpone optional background recalculations, keep manual refresh |
| Game or VR by an OS signal | 2 → 2 | Yield resources to the active application |
| Strong heating by an OS signal | 1 → 1 | "Load reduced because of heating" |
| Critical heating by an OS signal | 0 | "Paused because of heating". The map, navigation and cancel are available. Resume only after things return to normal and if the user has not stopped the analysis |

An HDD stays at one operation even in performance mode. For the network and USB, limit yourself to one with explicit saving and a game. With an unknown power source or a UPS running on battery, choose the cautious battery profile. With a known source and an unknown mode, apply the ordinary profile of that source, taking the available saving flag into account. Do not output "0%" for an unknown charge. Do not request rights for the sake of these signals.

On a limit, immediately reduce the issue of new work. Do not interrupt an already started system call because of a profile change. When the limit is lifted, reset the old statistics and wait for two stable intervals before a new trial. On charger bounce, do not restart the scan. After sleep, read the signals again and check the data source. Events may arrive in a different order. A repeated signal with the former state must not reset the tuning. Do not lower the priority of the reaction to input and cancel. Do not skip mandatory checks of links, access and operation safety. In the ordinary mode a separate indicator is not needed; show the reason for a limit in the status details.

### Check of system signals

- **Windows.** [The power source and the saving flag](https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-system_power_status) are available separately from [notifications about the effective mode](https://learn.microsoft.com/en-us/windows/win32/api/powersetting/nf-powersetting-powerregisterforeffectivepowermodenotifications). V1 is provided starting with Windows 10 1809, V2 from 1903 adds game and mixed reality. When the API is absent or fails, use the available fields. [The Microsoft modes](https://learn.microsoft.com/en-us/windows/win32/api/powersetting/ne-powersetting-effective_power_mode) High Savings and Standard have the same codes as Battery Saver and Better Battery respectively. The name of the power plan alone is not enough.
- **macOS.** [The source](https://developer.apple.com/documentation/iokit/iopowersources_h/1810316-iopsgetprovidingpowersourcetype), [energy saving](https://developer.apple.com/documentation/foundation/processinfo/powerstatedidchangemessage) and [heating](https://developer.apple.com/documentation/foundation/processinfo/thermalstate-swift.enum/critical) are independent signals. [Apple allows different settings for battery and adapter](https://support.apple.com/en-gb/101613). Saving being off does not prove High Power. In the set of APIs studied, it could not be told apart from Automatic. Use the ordinary profile while there is no confirmation.
- On Windows the probe obtained mains power, no battery, unknown percentage, saving flag 0 and Balanced (2) through V2 without elevation. In the sandbox both registrations returned 0xC0000022, the basic fields stayed available. On the test Mac, power from the battery, saving off, thermal state nominal. No settings were changed. These are one-off readings; they cannot be tied to earlier runs.
- The model checks 12 combinations of signals and resources. Real profile switches during scanning, a Windows laptop, throttling and the effect on total battery consumption have not been checked. Paired measurements with the same work are needed, recording the mode, time, energy, input latency and read p95.

### Algorithm to check on the prototype

1. Limit the start and the ceiling by the logical processors available to the application, the profile above and the amount of ready work. With a ceiling of up to four on fast disks, start with two at most. Take into account the load of the whole system and memory, leave priority to the interface. If there is only one folder in the queue, additional workers are not needed.
2. On a long scan, compare stable intervals with a queue and a similar composition of work. A guideline is 0.5–1 s and a sufficient sample of completed requests. Look at the number of entries and directories per second, p95 of directory read time, interface latency, memory and errors. The sum of the sizes of files found does not show the speed of reading metadata.
3. Change only one step at a time. Try the next one if the gain is not less than 10% and p95 has not grown by more than 1.5 times. With an unstable sample, do not raise the limit. If the gain is small, return to the previous step and do not repeat the trial continuously. Finish small folders without tuning.
4. When interface latency grows, cut background tasks at once. With a hung read, stop increasing parallelism and limit the issue of new requests. With signs of disk failure, the stricter rules of the [matrix](failure-matrix.md) apply. Do not use additional workers as a way to get round a hung medium.
5. When the disk, network or power mode changes, or after sleep, reconsider the choice. Do not tie the profile to a drive letter. Do not run a separate write or content read test for calibration.

### Sanity check

In the Windows experiments, 16 threads gave 14.60 s, 24 gave 13.88 s. The gain in throughput is about 5%. With the proposed threshold of 10% we choose 16, leaving a margin for the interface. On the test Mac, four threads turned out both faster and more economical than six. These are initial hypotheses. A comparison of separate full passes does not prove the stability of a regulator inside one scan.

The model runs seven synthetic sequences. The limit steps, rollback on a small gain and growing latency are checked in it. Real p95 measurements, competition between sources and the effect on the interface are not implemented yet. The required test is the same set on an HDD, SATA SSD, NVMe, a slow flash drive and SMB, with and without competing copying. Compare with fixed limits by time, interface latency and energy.
