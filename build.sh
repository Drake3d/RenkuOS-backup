#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Cross-compiles RenkuOS Backup for RenkuOS x86_64 from a host with a
# RenkuOS build tree. Set RENKU_SOURCE to the tree (default: ../Source).
#
#   ./build.sh            builds objects/RenkuOSBackup (the app),
#                         objects/renkuos-backup (the command-line tool) and the
#                         app's catalogs in objects/catalogs
#   ./build.sh package    also packages them: objects/renkuos_backup-*.hpkg
#   ./build.sh catkeys    updates locales/RenkuOSBackup/en.catkeys from the
#                         sources
#   ./build.sh clean
#
# Adapted from the build script of Renku Kura and Dock
# (github.com/Drake3d/renku-dock).

set -e

cd "$(dirname "$0")"
SOURCE=${RENKU_SOURCE:-$(cd ../Source && pwd)}
GEN=$SOURCE/generated.x86_64
PKG=$GEN/objects/haiku/x86_64/packaging/packages_build/regular
DEVELOP=$PKG/hpkg_-haiku_devel.hpkg/contents/develop
HEADERS=$DEVELOP/headers
TOOLS=$GEN/cross-tools-x86_64/bin
HOST_TOOLS=$(ls -d "$GEN"/objects/*/*/release/tools | grep -v /haiku/ | head -1)
CXX=$TOOLS/x86_64-unknown-haiku-g++
OUT=objects

ENGINE="engine/Plan engine/Scanner engine/Units"
APP="app/BackupApp app/MainWindow"
TOOL="tool/BackupTool"

case "$1" in
	clean)
		rm -rf "$OUT"
		exit 0
		;;
	""|package|catkeys)
		;;
	*)
		echo "usage: $0 [clean | package | catkeys]" >&2
		exit 1
		;;
esac

mkdir -p "$OUT/lib"

# The devel package's library links point into an installed system, so
# gather the real libraries in one place for the linker.
for lib in "$PKG"/hpkg_-haiku.hpkg/contents/lib/*.so \
		"$GEN"/build_packages/gcc_syslibs-*/lib/libstdc++.so* \
		"$GEN"/build_packages/gcc_syslibs-*/lib/libgcc_s.so*; do
	ln -sf "$lib" "$OUT/lib/"
done

INCLUDES="-Isrc/engine -Isrc/app -I$HEADERS"
for dir in os os/app os/interface os/kernel os/locale os/package os/storage \
		os/support os/add-ons/graphics os/drivers private/interface; do
	INCLUDES="$INCLUDES -I$HEADERS/$dir"
done
INCLUDES="$INCLUDES -idirafter $HEADERS/posix -idirafter $HEADERS/glibc \
	-idirafter $HEADERS/bsd"

CXXFLAGS="-O2 -Wall -Wno-multichar -std=gnu++17 -fPIC"

# compile <source>: compiles src/<source>.cpp once, prints its object
compile()
{
	object="$OUT/$(basename $1).o"
	if [ ! -e "$object" ] || [ "src/$1.cpp" -nt "$object" ] \
			|| [ -n "$(find src -name '*.h' -newer "$object" | head -1)" ]; then
		echo "CXX src/$1.cpp" >&2
		$CXX $CXXFLAGS $INCLUDES -c "src/$1.cpp" -o "$object"
	fi
	echo "$object"
}

# link <output> <objects and libraries...>
link()
{
	output=$1
	shift
	echo "LINK $(basename "$output")"
	$CXX -o "$output" -nostdlib -Wl,--no-undefined -L"$OUT/lib" \
		-L"$DEVELOP/lib" \
		"$DEVELOP/lib/crti.o" "$($CXX -print-file-name=crtbeginS.o)" \
		"$DEVELOP/lib/start_dyn.o" "$DEVELOP/lib/init_term_dyn.o" \
		"$@" -lstdc++ -lgcc_s -lroot \
		"$($CXX -print-file-name=crtendS.o)" "$DEVELOP/lib/crtn.o"
}

# resources <binary> <rdef>: adds the resources and the MIME type
resources()
{
	echo "RC $2"
	"$HOST_TOOLS/rc/rc" -o "$OUT/$(basename "$2" .rdef).rsrc" "$2"
	"$HOST_TOOLS/xres" -o "$1" "$OUT/$(basename "$2" .rdef).rsrc"
	"$HOST_TOOLS/mimeset" -f --mimedb "$GEN/objects/common/data/mime_db/mime_db" \
		"$1"
}

if [ "$1" = catkeys ]; then
	pre="$OUT/RenkuOSBackup.pre"
	: > "$pre"
	for source in $ENGINE $APP; do
		$CXX $CXXFLAGS $INCLUDES -E -DB_COLLECTING_CATKEYS "src/$source.cpp" \
			>> "$pre"
	done
	mkdir -p locales/RenkuOSBackup
	echo "CATKEYS locales/RenkuOSBackup/en.catkeys"
	"$HOST_TOOLS/locale/collectcatkeys" -w -s x-vnd.RenkuOS-Backup \
		-o locales/RenkuOSBackup/en.catkeys "$pre"
	rm -f "$pre"
	exit 0
fi

engine=""
for source in $ENGINE; do
	engine="$engine $(compile $source)"
done
app=""
for source in $APP; do
	app="$app $(compile $source)"
done
tool=""
for source in $TOOL; do
	tool="$tool $(compile $source)"
done

link "$OUT/RenkuOSBackup" $app $engine -lcolumnlistview -lbe -lpackage \
	-llocalestub
resources "$OUT/RenkuOSBackup" resources/RenkuOSBackup.rdef
link "$OUT/renkuos-backup" $tool $engine -lbe -lpackage
resources "$OUT/renkuos-backup" resources/renkuos-backup.rdef

rm -rf "$OUT/catalogs"
mkdir -p "$OUT/catalogs/x-vnd.RenkuOS-Backup"
for keys in locales/RenkuOSBackup/*.catkeys; do
	[ -e "$keys" ] || continue
	language=$(basename "$keys" .catkeys)
	echo "CATALOG x-vnd.RenkuOS-Backup/$language.catalog"
	"$HOST_TOOLS/locale/linkcatkeys" -l "$language" -s x-vnd.RenkuOS-Backup \
		-o "$OUT/catalogs/x-vnd.RenkuOS-Backup/$language.catalog" "$keys"
done

echo "Built $OUT/RenkuOSBackup and $OUT/renkuos-backup"

[ "$1" = package ] || exit 0

# The package, laid out as it's installed: RenkuOS Backup in apps, linked into
# Deskbar's Applications menu, renkuos-backup in bin, and the catalogs.
read VERSION REVISION < packaging/VERSION
STAGE="$OUT/package"
rm -rf "$STAGE"
mkdir -p "$STAGE/apps" "$STAGE/bin" "$STAGE/data/deskbar/menu/Applications"
cp -p "$OUT/RenkuOSBackup" "$STAGE/apps/RenkuOS Backup"
cp -p "$OUT/renkuos-backup" "$STAGE/bin/renkuos-backup"
ln -s "../../../../apps/RenkuOS Backup" \
	"$STAGE/data/deskbar/menu/Applications/RenkuOS Backup"
mkdir -p "$STAGE/data/locale"
cp -R "$OUT/catalogs" "$STAGE/data/locale/catalogs"
sed -e "s/@VERSION@/$VERSION/g" -e "s/@REVISION@/$REVISION/g" \
	packaging/renkuos_backup.PackageInfo > "$STAGE/.PackageInfo"

PACKAGE="$OUT/renkuos_backup-$VERSION-$REVISION-x86_64.hpkg"
rm -f "$PACKAGE"
echo "PACKAGE $(basename "$PACKAGE")"
"$HOST_TOOLS/package/package" create -C "$STAGE" "$PACKAGE"
echo "Built $PACKAGE"
