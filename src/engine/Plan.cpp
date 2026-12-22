/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "Plan.h"


void
FolderStats::Add(const FolderStats& other)
{
	bytes += other.bytes;
	attributeBytes += other.attributeBytes;
	files += other.files;
	folders += other.folders;
	links += other.links;
	unreadable += other.unreadable;
	otherVolumes += other.otherVolumes;
	largeFiles += other.largeFiles;
	if (other.largestFile > largestFile) {
		largestFile = other.largestFile;
		largestPath = other.largestPath;
	}
}


int64
Plan::SavedPackageCount() const
{
	int64 count = 0;
	for (const PackageEntry& package : packages) {
		if (!package.buildSpecific)
			count++;
	}
	return count;
}


int64
Plan::SavedPackageBytes() const
{
	int64 bytes = 0;
	for (const PackageEntry& package : packages) {
		if (!package.buildSpecific)
			bytes += package.bytes;
	}
	return bytes;
}


int64
Plan::ListedPackageCount() const
{
	return (int64)packages.size() - SavedPackageCount();
}


FolderStats
Plan::GroupStats(ItemGroup group) const
{
	FolderStats stats;
	for (const PlanItem& item : items) {
		if (item.group == group)
			stats.Add(item.stats);
	}
	return stats;
}


int64
Plan::SavedBytes() const
{
	return SavedPackageBytes() + GroupStats(GROUP_SETTINGS).TotalBytes()
		+ GroupStats(GROUP_FILES).TotalBytes();
}
