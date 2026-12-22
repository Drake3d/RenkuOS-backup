#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Installs RenkuOS Backup for the current user on RenkuOS, without a package:
#   - the app in ~/config/non-packaged/apps, listed in Deskbar's
#     Applications menu, with its catalogs from the catkeys in locales/
#   - renkuos-backup, the command-line tool, in ~/config/non-packaged/bin
#
# Builds with the makefile-engine first unless given prebuilt binaries:
#   ./install.sh [RenkuOSBackup renkuos-backup]

set -e
cd "$(dirname "$0")"

if [ $# -eq 2 ]; then
	APP=$1
	TOOL=$2
else
	make
	make -f Makefile.tool
	APP=$(ls -d objects.*-release/RenkuOSBackup | head -1)
	TOOL=$(ls -d objects.*-release/renkuos-backup | head -1)
fi

NONPACKAGED=$(finddir B_USER_NONPACKAGED_DIRECTORY)
CATALOGS=$NONPACKAGED/data/locale/catalogs/x-vnd.RenkuOS-Backup

mkdir -p "$NONPACKAGED/apps" "$NONPACKAGED/bin" \
	"$NONPACKAGED/data/deskbar/menu/Applications" "$CATALOGS"
copyattr -d "$APP" "$NONPACKAGED/apps/RenkuOS Backup"
copyattr -d "$TOOL" "$NONPACKAGED/bin/renkuos-backup"
ln -sf "$NONPACKAGED/apps/RenkuOS Backup" \
	"$NONPACKAGED/data/deskbar/menu/Applications/RenkuOS Backup"

for keys in locales/RenkuOSBackup/*.catkeys; do
	language=$(basename "$keys" .catkeys)
	linkcatkeys -l "$language" -s x-vnd.RenkuOS-Backup \
		-o "$CATALOGS/$language.catalog" "$keys"
done

echo "Installed RenkuOS Backup in $NONPACKAGED/apps and renkuos-backup in" \
	"$NONPACKAGED/bin"
