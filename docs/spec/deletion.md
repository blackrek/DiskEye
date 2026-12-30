# Deletion on Windows and macOS

The [scope of 1.0](v1.md) singles out the actions for the first release. Scenarios of later versions are also examined below.

Stage 1 · behaviour design · [Properties](properties.md) · [OS and link checks](link-actions.md) · [Register](requirements.md) · [Acceptance](acceptance-checklist.md)

The bin is used by default. On a failure the operation stops. A separate command "Delete without the bin…" requires a new explicit confirmation. The dialog shows the full path, the consequences and the warning "This cannot be undone". The initial choice cancels the action. Automatic emptying of the bin and deletion with elevated rights are excluded.

## From selection to confirmation

1. "Move to the bin…" is available for a specific name or a selection in the list. Proposed keys are Delete on Windows and ⌘⌫ on Mac. The keys open the same review of consequences. Empty space, the "Shared data" sector, a group of small items, a volume root and an unavailable medium do not have the command. From a group one can go to the paths.
2. At the moment of the call, remember the object, the path and the data version. With the menu open, the map does not change the addressee. Pointer movement, a late frame, a change of focus and size refinement do not confirm the operation. Do not carry a held key over into the new window. The initial focus is on "Cancel". Esc before the start closes the window without changes.
3. Check only the affected area. First output the information at hand. While waiting, show "Checking the folder…", the path, the time and "Cancel". The interface, browsing the map and scanning of independent areas are available. While the contents of the chosen folder, the redirection type or the availability of the bin are unclear, execution is closed. For a skipped item, show the exact path and the way to check.
4. For one ordinary file, the path, the size, the effect on space and two buttons are enough. For a group, give a list with full paths, the number of commands and separate reasons of risk. In a long list, show dangerous cases at once. The other paths are available by expanding. Round sums after counting. For any zero or unknown forecast, explain the reason.
5. Inside the confirmation, items can be removed and the effect recalculated. An external target or an additional name may be included only by an explicit choice of a specific path. Discovering a link by itself adds nothing. When a parent folder is deselected, keep a nested name only if it was selected separately. To exclude part of the contents of a folder, deselect the folder itself and select the items needed.
6. The only action button on the last screen names the operation. Before execution, check the objects again. If the composition or the risk changes, return an updated list and explain the difference. Without changes, a second identical question is not needed. Count system prompts of the OS separately.

## What the choice means

| Situation | What to show and allow |
|---|---|
| Only the link Latest is selected | "The Build folder and its files will remain". Show the full path of the link and the known target. For a broken link or a junction, confirmation is required that the OS will process the entry itself |
| Only the folder Build is selected | "The Latest link will stop working". Show the known incoming paths. The completeness of their list may be unknown |
| The link and the target are selected separately | Explicitly show both paths and the number of files of the target. Removing the target from the selection immediately changes the warning and the calculation |
| The folder Old and a file of it are selected | One command for the folder. Under the nested row, "Included in Old". The file's data takes part in the check of external links. New contents after confirmation require a review |
| Two names media.pak | For one, show the remaining path. For two, count the data once. If the OS reports a third name, output "One more path is unknown". Count names already in the bin separately |
| Two APFS clones | Edits are independent. Calculate the estimate for the selected files together with their hard names. Take into account only a confirmed match of streams. For partly shared blocks, the answer "Unknown" is possible |
| A folder with an unread part is selected | "Could not check all the contents". Show the skipped items and "Check again". It is not allowed to silently move only the accessible part or to skip the check of nested cloud content and mount points |
| The file is busy or protected, or the bin is full | Show the reason for this path. With a confirmed failure, a new check is possible after the reason is removed. A read refusal and a ban on changing require different explanations |

During the check, verify the whole set and the real parent entries. The same file ID occurs for different hard names. Two spellings of one name must not lead to two commands. A redirection does not widen the scan. For a nested target inside a selected folder, explain that it is affected because an ancestor was chosen.

## Sources and limits of the operation

| Source | Permitted action after the check | When to stop |
|---|---|---|
| Local volume | Moving to the standard bin with a confirmable outcome for a specific entry | Substitution of the file, parent, type or target, a change of links or of folder contents. Show what has changed |
| Removable disk | The same conditions with a repeated check of the volume session and bin support | Loss of connection, write protection, another medium under the same letter or address |
| Network resource | If a safe move is not confirmed, leave viewing and showing the folder on request | "The bin on the NAS is unavailable". In a mixed selection, offer "Keep only the local file". Show the updated selection and wait for confirmation |
| Cloud, data local and synced | Separately "Remove the copy from the Mac" or "Remove the copy from the computer" through a supported command of the provider. State that the file will stay in the cloud | No confirmation of sync, there are local changes, an upload is in progress, the copy is pinned or the provider does not confirm the action |
| Cloud, deletion from other devices | A separate confirmation by provider and account. For example, "Delete from OneDrive". State the scope, the available bin and the way to restore, if they are known | If support for safe deletion is not confirmed, leave the properties and a jump to the provider. With no local copy there is nothing to free on the device |

Handle mixed sources and different consequences separately. The first screen shows the whole original set and the obstacles. Do not start the accessible part automatically. If a cloud item is inside a selected folder, it cannot be excluded with one checkbox while the parent is moved. Review the selection separately. Do not remember consent to cloud deletion and do not carry it between accounts. The variants in the mock-up assume the corresponding support by the provider. The real capabilities need to be confirmed for each platform.

## How much space will be freed

For a move to the bin on the same disk, separate "Will be freed at once" and "After the bin is emptied". Calculate the effect for the contents of the selected entries. In the examples, 0 B is freed at once. State an upper estimate for after emptying only with sufficient data. Do not add up two sizes of one file and do not consider remaining shared blocks free. Do not automatically subtract the whole size of a cloud object or its cache. A change of the OS free space reading while other programs are working does not prove the effect of a specific command.

## After the click

The SAFE-06 proposal is to start with one unconfirmed change operation at a time in a group. This allows limiting the consequences of stopping. The disk scan and the work of the window continue separately. Check the delay for large groups. The sequence here describes the observable behaviour.

| Moment | What happens |
|---|---|
| Before sending | Check again the volume, the parents, the specific name, identifier, type, target, links, composition and bin. If safe execution is not confirmed, send nothing. A check of the path by itself does not rule out a substitution inside the system call |
| Move | The current path and the number of confirmed moves are visible. One confirmation for each actual command. Nested objects are shown as part of the folder. A repeated press does not start a second move |
| "Stop" | Immediately stop issuing new commands. Request cancellation of the current one, if supported. Show "Waiting for the system to respond…". If the operation managed to finish, take the result into account. Entries already moved stay in the bin |
| First failure | Stop the queue. Show the reason. The remaining items get "Not started". For a new action, check the selection anew. Exclude items confirmed as moved |
| Disconnection after sending | "Result unknown". Do not repeat the command. "Check the result" only reads information after checking the original volume. Disappearance of the path, the return of the drive letter or a general success flag do not confirm the move |
| No answer for a long time | Keep the map, the state, the time and the exit available. Changing the source does not mean cancellation. On closing, warn about the unfinished action and stop new commands. After a restart, resume nothing automatically |
| Result | For each path show "In the bin", "Not moved" with the reason, "Result unknown" or "Not started". With several outcomes, leave the list open. Bind the confirmation about a specific object to the operation and the session. A late event cannot continue a stopped queue |

If a previous action itself changes the state of still selected paths, compare the rest with the expected consequences of that step. For example, the first name is already in the bin, the second remains in the original folder. On any unexplained discrepancy, stop. After confirmation by the OS, automatically update the affected folders, shared groups and their ancestors, and check the volume balance. Use the current session without scanning the disk again. If the real path of the bin is part of the map and the parent is available, move the entry there. With an unclear outcome, leave the old row with a check mark on it. Do not shift a neighbouring sector under a repeated click.

In the first version, restoring is proposed through the standard bin. After the return, update the area. When the original path is taken, rule out automatic replacement. The "Stop" button never promises to return previous files.

## What to remember

It is proposed to keep one confirmation even for an ordinary file. A compact window is enough for it, without a "Do not ask again" checkbox. For groups, the list width and the visibility of details can be remembered. Warnings about the target, the cloud and an incomplete view always stay visible.

Do not keep between runs the paths selected for deletion, the queue, the readiness of a confirmation, a "Delete from the cloud" decision or consent to a request for rights. After returning from sleep, changing the account or reconnecting a disk, check the affected objects again. Restoring the window position must not resume an operation. These proposals relate to the settings of the first version.

## Checking the research

- 11 conditional scenarios were checked in a local browser. Passed: an ordinary file, changing the choice of links, clones, an empty choice, cancel, both commands for the cloud, blocking while sync is unfinished, exclusion of a network file, stopping, a failure, loss of the disk and substitution. For a folder with a skipped item, cancelling during a repeated read and a new confirmation after access was obtained were checked. At widths of 320, 375, 500, 600, 736 and 1024 pixels no horizontal overflow was found during selection. The "Repeat the example" item resets only the conditional data.
- The 18 cases of group composition were passed again. The queue model and the results cover 448 combinations of three answers and the moment of stopping, 33 changes of conditions before commands, 6 initially inadmissible sets. The inputs of the model are conditional. It checks the order of operations with given answers and does not check the correctness of OS signals.
- [The previous experiments on temporary data](link-actions.md) relate to individual operations of Windows and macOS. Cloud scenarios, safe error handling and protection against substitution in a finished application require separate tests. No user data was changed in this research. The checks T11, SAFE-02–06, B11–12, C08, D09, E11 and G01–15 remain in the [checklist](acceptance-checklist.md).
