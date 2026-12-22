#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Builds RenkuOS Backup, installs it into the RenkuOS VM, set to open at login,
# and starts the VM, so a change can be tried with one command:
#
#   ./test-in-vm.sh              build, install, open the VM in a window
#   ./test-in-vm.sh --headless   the same without a window
#
# The command-line tool goes into the VM's apps folder too; in the VM's
# Terminal run it as:
#   ~/config/non-packaged/apps/renkuos-backup plan
#
# Uses renku-vm.sh (set RENKU_VM to its path), which needs the VM disk made
# once with "renku-vm.sh create". The VM must be shut down first: the disk
# can't be changed while it runs.

set -e

cd "$(dirname "$0")"
RENKU_VM=${RENKU_VM:-$HOME/RenkuVM/renku-vm.sh}
[ -x "$RENKU_VM" ] || { echo "test-in-vm: no renku-vm.sh at $RENKU_VM" >&2; exit 1; }

./build.sh

"$RENKU_VM" install objects/renkuos-backup
"$RENKU_VM" install --launch objects/RenkuOSBackup

exec "$RENKU_VM" run "$@"
