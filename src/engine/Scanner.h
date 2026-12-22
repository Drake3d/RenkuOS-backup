/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef SCANNER_H
#define SCANNER_H


#include <sys/stat.h>

#include <atomic>

#include "Plan.h"


class ScanListener {
public:
	virtual				~ScanListener() {}
	// Called now and then while scanning: where it is, and how many files
	// it has looked at so far.
	virtual	void		ScanProgress(const char* title, int64 files) = 0;
};


// Works out what a backup would hold. Only reads: it never writes, so it
// is safe to run at any time.
class Scanner {
public:
								Scanner(bool setupOnly);

			// Fills plan. B_CANCELED after Cancel(), from another thread.
			status_t			Scan(Plan& plan,
									ScanListener* listener = NULL);
			void				Cancel() { fCanceled = true; }

private:
			void				_ScanPackages(Plan& plan);
			void				_AddPackagesFromFolder(Plan& plan,
									PackageLocation location,
									const char* folder);
			status_t			_AddFolder(Plan& plan, ItemGroup group,
									const char* title, const char* path,
									ItemNote note);
			status_t			_ScanHome(Plan& plan);
			status_t			_Walk(const char* path, dev_t device,
									FolderStats& stats, Plan& plan);
			void				_AddFile(const char* path,
									const struct stat& st,
									FolderStats& stats);
			void				_AddNode(const char* path, bool folder,
									FolderStats& stats);
			void				_Unreadable(const char* path,
									FolderStats& stats, Plan& plan);
			void				_Progress();

			bool				fSetupOnly;
			std::atomic<bool>	fCanceled;
			ScanListener*		fListener;
			BString				fTitle;
			int64				fFilesSeen;
			bigtime_t			fLastProgress;
			int32				fUnreadableReported;
};


#endif	// SCANNER_H
