## SPDX-License-Identifier: MIT
## Builds RenkuOS Backup on RenkuOS itself with the makefile-engine: run `make`.
## The command-line tool has its own: `make -f Makefile.tool`.
## ./install.sh builds and installs both.

NAME = RenkuOSBackup
TYPE = APP
APP_MIME_SIG = application/x-vnd.RenkuOS-Backup

SRCS = \
	src/app/BackupApp.cpp \
	src/app/MainWindow.cpp \
	src/engine/Plan.cpp \
	src/engine/Scanner.cpp \
	src/engine/Units.cpp
RDEFS = resources/RenkuOSBackup.rdef

LOCAL_INCLUDE_PATHS = src/app src/engine

LIBS = be package localestub columnlistview $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = $(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY \
	private/interface)

OPTIMIZE := FULL
WARNINGS = ALL

## Include the Makefile-Engine
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
