/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef PLAN_H
#define PLAN_H


#include <String.h>
#include <SupportDefs.h>

#include <vector>


// What a backup would hold: the result of Scanner::Scan(). It only
// describes; nothing in it writes anywhere.


// A file this size or bigger is stored in parts, so that no part reaches
// FAT's 4 GB limit (design.md, section 4.3).
static const int64 kSplitSize = 3584LL * 1024 * 1024;


enum ItemGroup {
	GROUP_SETTINGS,
	GROUP_FILES,
	GROUP_LEFT_OUT
};


// Why something is left out, or what to know about it.
enum ItemNote {
	NOTE_NONE,
	NOTE_PASSWORDS,			// holds saved passwords and keys
	NOTE_DRIVERS,			// holds drivers that are not put back
	NOTE_CACHE,				// rebuilt on its own
	NOTE_TEMPORARY,			// logs, temporary files, the swap file
	NOTE_TRASH,
	NOTE_SETUP_ONLY			// personal files, left out on request
};


struct FolderStats {
	int64	bytes = 0;				// file contents
	int64	attributeBytes = 0;		// BFS attributes
	int64	files = 0;
	int64	folders = 0;
	int64	links = 0;				// saved as links, not followed
	int64	unreadable = 0;			// files or folders that can't be read
	int64	otherVolumes = 0;		// mount points inside, not entered
	int64	largeFiles = 0;			// files of kSplitSize or more
	int64	largestFile = 0;
	BString	largestPath;

	int64	TotalBytes() const { return bytes + attributeBytes; }
	void	Add(const FolderStats& other);
};


struct PlanItem {
	ItemGroup	group;
	BString		title;			// for people: "Desktop", "Your settings"
	BString		path;			// absolute
	ItemNote	note = NOTE_NONE;
	FolderStats	stats;
	int64		driverFiles = 0;	// with NOTE_DRIVERS
	bool		exists = true;
};


enum PackageLocation {
	PACKAGE_SYSTEM,			// /boot/system/packages
	PACKAGE_HOME			// ~/config/packages
};


struct PackageEntry {
	BString			name;
	BString			version;
	BString			fileName;
	BString			path;		// the .hpkg file
	PackageLocation	location;
	int64			bytes = 0;
	// Carries RenkuOS's own build number ("_hrev"): fits only this build,
	// so it is listed, not saved.
	bool			buildSpecific = false;
};


class Plan {
public:
			std::vector<PackageEntry>	packages;
			std::vector<PlanItem>		items;
			std::vector<BString>		problems;	// for people, in English
			bool						setupOnly = false;

			int64				SavedPackageCount() const;
			int64				SavedPackageBytes() const;
			int64				ListedPackageCount() const;
			FolderStats			GroupStats(ItemGroup group) const;
			// The estimated size of the backup before compression.
			int64				SavedBytes() const;
};


#endif	// PLAN_H
