# Specifications

This is a description of how the program should work and why it was decided that way. Most of it was written before the code, so it differs from the finished program in details. How the program behaves now is described in the [guide](../guide.md).

The measurement figures in the text were obtained on one computer with Windows 11 and one Mac with an M1 Pro. The raw measurement logs are not part of the repository.

| Document | What it covers |
|---|---|
| [Requirements register](requirements.md) | All requirements with numbers and status |
| [Scope of version 1.0](v1.md) | What goes into the first version, supported systems, release criteria |
| [Acceptance checklist](acceptance-checklist.md) | What to check before a release |
| [Architecture](architecture.md) | Processes, languages, data exchange, module boundaries |
| [Main window](interface.md) | Disk row, map, list, colour, labels |
| [Settings](settings.md) | What can be configured, start-up, storage |
| [Properties](properties.md) | Details of a file, folder and link |
| [Deletion](deletion.md) | Bin, deletion without the bin, stopping, prohibitions |
| [Used space](space-accounting.md) | How to count size on NTFS and APFS |
| [Links and shared data](link-actions.md) | Hard links, clones, paths, bin, permissions |
| [Dynamic map](dynamic-map.md) | The map during a scan and updates |
| [Priority of the open folder](focus.md) | Why the open folder is read to the end first |
| [Load](parallelism.md) | Tuning the number of reading threads |
| [Failures](failure-matrix.md) | What to do when the disk is disconnected, or there are no permissions or space |
| [Compatibility](compatibility.md) | File systems, clouds, system versions |
