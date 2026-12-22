<!-- SPDX-License-Identifier: MIT -->
# RenkuOS Backup: design

*Draft, 2026-12-21. Working name "RenkuOS Backup". Nothing is built yet.*

RenkuOS Backup is a native RenkuOS app that saves your setup and your files to
another disk, and puts them back on the same machine or onto a fresh
installation, without a network. It replaces the shell kit (`backup.sh`,
`restore.sh`) and keeps what that kit learned.

Choices marked **(to confirm)** are proposals waiting for David's say-so.

**Scope for now:** backups happen only when you ask for one. Automatic,
Time Machine or Windows Backup style backups come later, once RenkuOS is more
stable (section 6.3).

## 1. What we learned from the shell kit

| Lesson | What the app does about it |
|---|---|
| Zip keeps BFS attributes, even on a FAT stick. | Backups are zip archives that carry the attributes (section 4). |
| A Desktop folder over 4 GB failed on FAT. | No archive or file part on the backup disk is ever 4 GB or more (section 4.3). |
| 17 apps failed to restore: the newer system libraries they needed were not saved. | System packages that online updates made newer are saved too, and everything is installed together, offline (section 5.2). |
| Packages named with RenkuOS's build number (`_hrev…`) fit only that system version. | They are listed, not saved, and the restore says how to get the new version's (section 2.1). |
| A new installation may keep the home folder. | The restore never overwrites a file that is newer than the backup's copy (section 5.3). |
| The backup holds saved passwords and keys. | The app says so plainly; password protection is a later milestone (section 4.5). |
| Settings restored while the desktop runs are overwritten when it quits. | Settings go back last, followed by a quick restart (section 5.4). |

## 2. What it saves

A backup has three parts. You can switch the third one off ("setup only"),
as with `backup.sh --setup-only`.

### 2.1 The apps: installed packages

The app reads the active packages with `BPackageRoster::GetActivePackages()`
for the system (`/boot/system/packages`) and home (`~/config/packages`)
locations, and records each one's name, version and location in the backup's
`manifest`. Then:

- **Packages you added** (system or home): the `.hpkg` file is saved.
- **System packages that came with the image but were updated since** (for
  example a newer `openssl3`): saved too, because added apps may need these
  newer versions. Today the kit tells them apart with a hand-kept
  `image-packages.txt`. The app needs no list: it saves every system package
  that doesn't carry `_hrev`, and the restore later installs only what the new
  system lacks or has in an older version. Costs a few hundred MB more; it is
  what makes an offline restore work.
- **Packages with `_hrev` in their version** (`haiku`, `haiku_loader`,
  `haiku_datatranslators`, …): listed in the manifest, not saved. They belong
  to one build of RenkuOS. On the MacBook, newer ones come from the local
  package repository.

Packages are copied file by file and compared with the original after copying.
They are stored as plain `.hpkg` files, not zipped: they are already
compressed and are always well under 4 GB.

### 2.2 Settings

| Folder | Notes |
|---|---|
| `~/config/settings` | Everything, including the keystore (`system/keystore/keystore_database`: saved passwords), mail accounts, network and app settings. |
| `~/config/non-packaged` | Apps and add-ons you put in by hand. |
| `/boot/system/settings` | Network settings and system-wide settings. |
| `/boot/system/non-packaged` | Saved; kernel drivers in it are not put back by default (they may not fit the new system), as in the kit. |

### 2.3 Your files

All of `/boot/home` except `config` (covered above) and what is left out
below. Hidden files (starting with `.`) are included. Symbolic links are saved
as links, not followed.

### 2.4 Left out

- `~/config/cache` and `/boot/system/cache` (rebuilt on their own)
- `~/config/var` and `/boot/system/var` (logs, temporary state, the swap file)
- the Trash (`/boot/trash` and any `trash` folder of the boot volume)
- `~/config/packages` and `/boot/system/packages` as folders: their packages
  are saved by section 2.1 instead
- any other mounted volume, including the backup disk itself
- a list of extra folders you choose in Settings (for example a big
  `Downloads`)

## 3. Where it saves

Any mounted, writable disk other than the boot disk: a USB stick, an external
disk, a second partition. The boot disk is refused, since a new installation
may erase it (the kit refused `/boot/*` for the same reason).

| File system | Back up to it | Restore from it | Notes |
|---|---|---|---|
| BFS (RenkuOS) | yes | yes | Best choice. |
| FAT32 | yes | yes | No file may reach 4 GB; the app splits (section 4.3). FAT keeps no attributes, which is why the archives carry them. |
| exFAT | **no** | yes | RenkuOS reads exFAT but cannot write it (its exFAT driver is read-only). The app shows the disk as "read only". A backup copied onto exFAT from another computer can still be restored. |
| NTFS, ext4, HFS+, APFS | only if RenkuOS can write it | if RenkuOS can read it | Same rules: the app checks `B_FS_IS_READONLY` and attribute support from `fs_stat_dev()`, not the name. |

Backups live in a `RenkuOS Backups` folder at the top of the disk, one folder
per machine (named after the computer), with one subfolder per backup set. A
copy of the RenkuOS Backup package itself is put at the top of `RenkuOS Backups`,
so a fresh installation can install the app from the stick to restore
(section 5.1).

## 4. How it saves

### 4.1 Format: zip archives **(to confirm)**

Every backup uses the same layout, on BFS and FAT alike:

```
RenkuOS Backups/
  renkuos_backup-<version>-x86_64.hpkg      the app, for offline restores
  <computer name>/
    2026-12-21 Full/                      a backup set: one full backup …
      manifest                            what was saved, and its checksums
      packages/system/*.hpkg
      packages/home/*.hpkg
      settings.zip                        ~/config/settings, non-packaged
      system.zip                          /boot/system/settings, non-packaged
      files-001.zip, files-002.zip, …     the home folder, under 4 GB each
    2026-12-28 Changes/                   … then changes on top of it
      manifest
      files-001.zip
```

Each zip is a normal Zip64 archive. File attributes are stored in the same
"Be" extra field that RenkuOS's `zip` and `unzip` use. So if the app is ever
missing, `unzip` on RenkuOS still restores files with their attributes,
icons and MIME types. The app writes the archives itself (no running `zip` as a
separate program) so it can split them, show progress and stop cleanly.
Writing that extra field is the riskiest piece and comes early (milestone 3).

The alternative, plain folder copies on BFS disks with zips only on FAT, is
easier to browse in Tracker but means two formats to write and test.

### 4.2 Full, then only changes **(to confirm)**

- The first backup of a set copies everything ("Full").
- Later backups ("Changes") save only files that are new or changed since the
  previous one, judged by size and modification time and, for files where
  only attributes changed, by an attribute checksum. Deleted files are noted
  in the manifest so a restore doesn't bring them back.
- Packages are always compared by name and version; an unchanged package is
  not saved again.
- A new full backup starts after a set has 30 change backups or is a month
  old (adjustable). The oldest sets are removed when the disk runs low, always
  keeping the two newest sets.

BFS has no hard links, so the macOS-style trick of "every backup looks full
but shares unchanged files" isn't available; sets of full + changes are the
plain-file way to get the same savings.

### 4.3 The 4 GB rule

On every disk (not just FAT, so a backup can be copied to a FAT stick later):

- A zip archive is closed and a new one started before it reaches 3.5 GB.
- A single file bigger than 3.5 GB is stored in parts across several
  archives; the manifest records the parts, and the restore joins them.
- Free space is checked before starting, from an estimate of the size; if it
  won't fit, the backup doesn't start.

### 4.4 Checking

- Every file's checksum (SHA-256, or CRC-32 to start with) goes into the
  manifest while it is written.
- After a backup, the app reads every archive and package back from the disk
  and compares checksums ("Checking…"). On by default; it can be switched
  off for speed. A backup that fails the check is marked "incomplete", as the
  kit did, and isn't offered for restoring unless you ask.
- **Check a backup** in the window re-reads an older backup at any time, for
  example before reinstalling.
- A backup is written to a `… (in progress)` folder and renamed only when it
  is complete, so a pulled-out stick never leaves a backup that looks good.
- Files that change while being read (open in an app) are noted as
  "changed during backup" in the log; the app suggests closing apps first.

### 4.5 Passwords and keys **(to confirm)**

The keystore and app settings with saved passwords are in the backup.
Milestones 1–8 warn about this in the window and in the backup's
`README.txt`. Password protection (AES-256 with a key from your password,
using the OpenSSL already in the image) is milestone 9.

## 5. Restoring

### 5.1 Getting the app onto a fresh install

After a new installation there is no RenkuOS Backup yet and maybe no network.
Double-click `renkuos_backup-….hpkg` at the top of `RenkuOS Backups` (or
`pkgman install -H` it) and the app installs offline. Once RenkuOS ships it
in the image, this step goes away.

### 5.2 Packages first, all together, offline

Like `restore.sh`, which fixed the 17 failed apps:

1. Compare the backup's packages with what is installed.
2. Install, in **one transaction**, every saved package the system doesn't
   have, plus every saved system package that is newer than the installed one.
   Nothing is fetched from the network: the packages come from the backup.
   This goes through the package kit (`BPackageManager` with the backup's
   packages as a local repository), not by running `pkgman`.
3. If one transaction fails, install the updates together, then the rest one
   by one, repeating while that gets any further, as the kit did.
4. List what could not be installed, with the command to get it once online,
   and the `_hrev` packages that were only listed.

### 5.3 Same machine, or a kept home folder

When the backup is made, the app writes the backup's id into
`~/config/settings/RenkuOS Backup/backups`. At restore time:

- **Fresh home folder** (no id found): settings and files are put back as
  they were.
- **Kept home folder** (id found, or files already present): only missing
  files are added. A file that is newer than the backup's copy is never
  overwritten. A file that is older is replaced only if you tick "Replace older
  files". The settings that a new installation always replaces (keymap,
  locale, shortcuts, boot and kernel settings) are restored anyway, as the kit
  did.
- System settings: what the new system has stays, except network settings,
  which come back. Drivers you installed by hand are listed, not restored.

### 5.4 Choosing what to restore

The restore window shows the backup as a tree: Apps, Settings, Files, with
folders under Files. Everything is ticked by default; untick to skip. A single
file or folder can be restored to its old place or to a folder you pick (for
"I deleted a document last week"). From a set, you pick the date; the app
combines the full backup with the changes up to that date.

When settings were restored, the app asks to restart and does a quick restart,
so the desktop doesn't save its own settings over the restored ones.

A log of every restore is saved in `~/config/settings/RenkuOS Backup/logs`.

## 6. The interface

### 6.1 Main window

- **Top:** the backup disk (a menu of writable disks, with free space), the
  last successful backup ("3 days ago, 12.4 GB, checked") and a big
  **Back Up Now** button.
- **Middle:** a list of the backups on the chosen disk: date, full or changes,
  size, checked or not. Buttons: **Restore…**, **Check**, **Show in Tracker**.
- **While running:** a progress bar with the current file, time left and
  Stop. Stopping leaves no half backup behind (section 4.4). The window does
  the work itself, so closing it while a backup runs asks whether to stop.
- **Settings window:** what to include (setup only, extra folders to leave
  out), checking on or off, how many sets to keep.

Strings are translatable (catalogs, as in Dock and Renku Kura).

### 6.2 Deskbar

For now, only the usual link in Deskbar's Applications menu. A Deskbar tray
icon comes with automatic backups (section 6.3).

### 6.3 When backups happen

**Now: on demand only.** A backup runs when you click **Back Up Now**, or
run `renkuos-backup backup` in Terminal. There is no background helper, no
schedule and nothing running when the window is closed. The window shows when
the last backup was made, so you can tell when it's time for another.

**Later: automatic backups**, like Time Machine on macOS or File History and
Windows Backup on Windows, once RenkuOS is stable enough to leave running in
the background. Notes for then:

- RenkuOS's `launch_daemon` can react to a disk being mounted but has no
  timer events, so a small background agent started at login would handle
  timing and do the work, with the window as a view onto it.
- Triggers to consider: when the backup disk is plugged in (`BVolumeRoster`),
  a daily, weekly or hourly schedule, and a reminder (`BNotification`) after
  some days without a backup.
- A Deskbar tray icon (a `BDeskbar::AddItem()` replicant) showing idle,
  running, overdue or failed, with Back Up Now and Pause.
- Time Machine-style browsing back through dates fits on top of the
  full-then-changes sets of section 4.2 without changing the format.

## 7. Building, testing and packaging

The repository follows Renku Kura and Dock:

```
RenkuOS-backup/
  LICENSE                  MIT
  README.md
  Makefile                 makefile-engine build on RenkuOS
  build.sh                 cross-build from the Mac with ../Source; "package", "catkeys", "clean"
  install.sh               install for the current user without a package
  test-in-vm.sh            build, install into the RenkuOS VM, start it
  docs/design.md           this file
  packaging/VERSION
  packaging/renkuos_backup.PackageInfo
  resources/RenkuOSBackup.rdef, resources/icons/…
  locales/RenkuOSBackup/en.catkeys
  src/engine/              scanning, archives, manifest, restore: no windows
  src/app/                 windows
  src/tool/                renkuos-backup, a command-line tool on the engine
  tests/                   engine tests that run in the VM
```

- Signature `application/x-vnd.RenkuOS-Backup`; package `renkuos_backup`,
  version `0.1.0~alpha1` to start.
- The package puts the app in `apps/RenkuOS Backup`, a link in Deskbar's
  Applications menu, the command-line tool in `bin/renkuos-backup`, and the
  catalogs.
- The engine is separate from the windows so the command-line tool can drive
  it for tests and scripts: `renkuos-backup plan`, `backup`, `check`,
  `restore`.
- Every source file starts with `SPDX-License-Identifier: MIT`. Commits are
  signed off (`git commit -s`). Linux or other GPL code is used for facts only,
  never copied.
- `test-in-vm.sh` uses `~/RenkuVM/renku-vm.sh` like Renku Kura. For backup
  tests the VM needs a second disk image to back up to: one FAT, one BFS, made
  once by the script.

## 8. Milestones

Each one ends with something to try in the VM and, where it fits, on the
MacBook.

1. **Skeleton and "what would be saved".** Repository layout, `build.sh`,
   `Makefile`, `test-in-vm.sh`, package. The engine scans packages
   (added / updated system / `_hrev`), settings and the home folder, with
   sizes and what is left out. The command-line tool prints it
   (`renkuos-backup plan`); a first window shows the same.
   *Test:* in the VM, the list matches `pkgman list` and `du`; nothing is
   written anywhere.
2. **Choosing a disk.** List writable disks; refuse the boot disk; mark
   exFAT and other read-only disks; free-space check.
   *Test:* VM with a FAT and a BFS test disk; an exFAT image shows as read only.
3. **Zip writer with attributes.** Write Zip64 archives with the "Be"
   attribute field, split under 3.5 GB, big files in parts.
   *Test:* RenkuOS's own `unzip` restores files with their attributes,
   icons and MIME types; a 5 GB test file round-trips through a FAT disk.
4. **Full backup and check.** Packages, settings, files; manifest; read-back
   check; "in progress" and "incomplete" folders; progress and Stop.
   *Test:* back up the VM to FAT and BFS; pull the disk mid-way and see that no
   complete-looking backup is left.
5. **Restore onto a fresh install, offline.** Install the app from the
   stick, packages in one transaction, settings, files, quick restart.
   *Test:* back up a VM with extra apps, reinstall a clean VM image with no
   network, restore; every app starts. Then the same on the MacBook.
6. **Restore with a kept home folder, and picking items.** Newer files kept;
   the tree of items; single file to another folder.
   *Test:* change files after a backup, restore, see the newer ones untouched.
7. **Changes-only backups and sets.** Detect changes and deletions; restore to
   a date; removing old sets.
   *Test:* a week of changes in the VM; restore Tuesday's state.
8. **Polish and release.** Translations, icon, README with screenshots,
   `0.1.0` release on GitHub and in the local package repository.
9. **Password protection.** Encrypted archives and manifest, password asked
    at backup and restore.
    *Test:* without the password nothing in the backup can be read.

## 9. Not planned

- Automatic backups, a background agent and a Deskbar tray icon: later,
  once RenkuOS is more stable (section 6.3).
- Backing up to network shares or cloud storage (could come after 0.1.0).
- Cloning a whole disk or making it bootable.
- Backing up other computers' disks.
- Restoring user accounts or the list of hidden system packages, as in the kit.

## 10. Open decisions

1. Zip archives everywhere (proposed), or plain copies on BFS disks.
2. Full then changes (proposed), or a full copy every time.
3. ~~Which triggers~~ Decided 2026-12-21: on demand only for now; automatic
   backups later.
4. Password protection as milestone 9 (proposed), from the start, or leaving
   the keystore out.
5. Milestone 1 as the first step.
