# RenkuOS Backup

Backup and restore for RenkuOS: it saves the apps you installed, your
settings and your files to a USB stick or another disk, and puts them back on
the same computer or on a fresh installation, without a network.

**Early days.** This first version, 0.1.0 alpha 1, only shows what a backup
would save and what it would leave out. It doesn't write anything yet. The plan
is in [docs/design.md](docs/design.md).

## What it shows

- **Apps**: the installed packages. Packages that carry RenkuOS's own build
  number (`_hrev`) fit only that build, so they would be listed, not saved.
- **Settings**: `~/config/settings` (with your saved passwords and keys),
  `/boot/system/settings`, and apps and add-ons installed by hand
  (`non-packaged`).
- **Your files**: everything in your home folder except `config`, folder by
  folder, with sizes, counting the files' attributes. Files of 3.5 GiB or
  more are flagged: they would be stored in parts, so a FAT stick can hold
  them.
- **Left out**: caches, logs and temporary files, the swap file and the Trash.
- **Problems**: files that can't be read.

Tick **Setup only** to leave out your personal files.

From Terminal:

```sh
renkuos-backup plan               # what a backup would save
renkuos-backup plan --details     # with every package
renkuos-backup plan --setup-only  # without your personal files
```

## Installing

Download the `.hpkg` from the
[latest release](https://github.com/Drake3d/RenkuOS-backup/releases), then in
Terminal:

```sh
pkgman install -H renkuos_backup-*.hpkg
```

RenkuOS Backup then appears in Deskbar's Applications menu. To remove it:
`pkgman uninstall renkuos_backup`.

## Building

On RenkuOS, with the makefile-engine:

```sh
make
make -f Makefile.tool
./install.sh
```

On another host with a RenkuOS build tree (set `RENKU_SOURCE`, default
`../Source`), `./build.sh` cross-compiles `objects/RenkuOSBackup` and
`objects/renkuos-backup`, `./build.sh package` also makes
`objects/renkuos_backup-*.hpkg`, and `./build.sh catkeys` updates
`locales/RenkuOSBackup/en.catkeys`. `./test-in-vm.sh` builds it, installs it in
the RenkuOS VM to open at login, and starts the VM.

The code is in three parts: `src/engine` works out what to save, without any
windows; `src/app` is the window; `src/tool` is the command-line tool.

The icon is drawn in code by `resources/icons/make_icon.py`.

## License

MIT; see `LICENSE`. `build.sh` and `resources/icons/hvif.py` come from Dock
(github.com/Drake3d/renku-dock) by way of Renku Kura, by the same authors
under the same license.
