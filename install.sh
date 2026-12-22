#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Installs Renku Backup for the current user on RenkuOS, without a package:
#   - the app in ~/config/non-packaged/apps, listed in Deskbar's
#     Applications menu, with its catalogs from the catkeys in locales/
#   - renku-backup, the command-line tool, in ~/config/non-packaged/bin
#
# Builds with the makefile-engine first unless given prebuilt binaries:
#   ./install.sh [RenkuBackup renku-backup]

set -e
cd "$(dirname "$0")"

if [ $# -eq 2 ]; then
	APP=$1
	TOOL=$2
else
	make
	make -f Makefile.tool
	APP=$(ls -d objects.*-release/RenkuBackup | head -1)
	TOOL=$(ls -d objects.*-release/renku-backup | head -1)
fi

NONPACKAGED=$(finddir B_USER_NONPACKAGED_DIRECTORY)
CATALOGS=$NONPACKAGED/data/locale/catalogs/x-vnd.Renku-Backup

mkdir -p "$NONPACKAGED/apps" "$NONPACKAGED/bin" \
	"$NONPACKAGED/data/deskbar/menu/Applications" "$CATALOGS"
copyattr -d "$APP" "$NONPACKAGED/apps/Renku Backup"
copyattr -d "$TOOL" "$NONPACKAGED/bin/renku-backup"
ln -sf "$NONPACKAGED/apps/Renku Backup" \
	"$NONPACKAGED/data/deskbar/menu/Applications/Renku Backup"

for keys in locales/RenkuBackup/*.catkeys; do
	language=$(basename "$keys" .catkeys)
	linkcatkeys -l "$language" -s x-vnd.Renku-Backup \
		-o "$CATALOGS/$language.catalog" "$keys"
done

echo "Installed Renku Backup in $NONPACKAGED/apps and renku-backup in" \
	"$NONPACKAGED/bin"
