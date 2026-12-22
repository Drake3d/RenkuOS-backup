## SPDX-License-Identifier: MIT
## Builds backup, the command-line tool, on RenkuOS with the
## makefile-engine: run `make -f Makefile.tool`.

NAME = backup
TYPE = APP
APP_MIME_SIG = application/x-vnd.RenkuOS-Backup-tool

SRCS = \
	src/tool/BackupTool.cpp \
	src/engine/Plan.cpp \
	src/engine/Scanner.cpp \
	src/engine/Units.cpp
RDEFS = resources/backup-tool.rdef

LOCAL_INCLUDE_PATHS = src/engine

LIBS = be package $(STDCPPLIBS)

OPTIMIZE := FULL
WARNINGS = ALL

## Include the Makefile-Engine
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
