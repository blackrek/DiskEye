# Plan

The current version is 0.9. It works on Windows 11 and macOS 27. The tests also pass on GitHub's Mac with Intel.

## Before version 1.0

- **First release.** Add the Mac signing key to the repository secrets and try a release from a tag.
- **Check on real systems:** Windows 10, macOS 26, somebody's Mac with Intel, the first start of a downloaded file.
- **Check on other disks:** USB sticks, external and network disks, cloud folders, a laptop on battery.
- **Compare the speed** with DaisyDisk and SquirrelDisk on a Mac.

## Later

- **"Open in DiskEye" in the folder menu** of File Explorer and Finder, turned on and off in the settings.
   - Windows: in the registry of the current user, without administrator rights. On Windows 11 the command appears under "Show more options": the short menu needs a signed package.
   - Fix the start with the root of a disk: File Explorer passes `"C:\"`, the quote gets into the path and the disk does not open.
   - Mac: through Finder's Services.
- **Dark theme.**
