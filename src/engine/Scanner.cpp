/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "Scanner.h"

#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <OS.h>
#include <Path.h>
#include <fs_attr.h>
#include <fs_info.h>
#include <package/PackageInfo.h>
#include <package/PackageInfoSet.h>
#include <package/PackageRoster.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>


using namespace BPackageKit;


// Titles are in English here; the window translates them in the "Scanner"
// context, the command-line tool shows them as they are.
#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Scanner"


// The most unreadable files named in the problems; the rest are counted.
static const int32 kMaxUnreadableReported = 20;
static const bigtime_t kProgressInterval = 100000;


static BString
directory_path(directory_which which, dev_t volume = -1)
{
	char path[B_PATH_NAME_LENGTH];
	if (find_directory(which, volume, false, path, sizeof(path)) != B_OK)
		return BString();
	return BString(path);
}


// "_hrev" followed by a digit: the package carries RenkuOS's own build
// number and fits only that build.
static bool
is_build_specific(const BString& text)
{
	for (int32 index = text.FindFirst("_hrev"); index >= 0;
			index = text.FindFirst("_hrev", index + 1)) {
		char next = text.ByteAt(index + 5);
		if (next >= '0' && next <= '9')
			return true;
	}
	return false;
}


static bool
compare_packages(const PackageEntry& a, const PackageEntry& b)
{
	if (a.location != b.location)
		return a.location < b.location;
	return strcasecmp(a.name.String(), b.name.String()) < 0;
}


static bool
compare_items(const PlanItem& a, const PlanItem& b)
{
	return strcasecmp(a.title.String(), b.title.String()) < 0;
}


Scanner::Scanner(bool setupOnly)
	:
	fSetupOnly(setupOnly),
	fCanceled(false),
	fListener(NULL),
	fFilesSeen(0),
	fLastProgress(0),
	fUnreadableReported(0)
{
}


status_t
Scanner::Scan(Plan& plan, ScanListener* listener)
{
	fListener = listener;
	plan = Plan();
	plan.setupOnly = fSetupOnly;

	fTitle = "Packages";
	_Progress();
	_ScanPackages(plan);

	// The settings, and the apps and add-ons put in by hand
	struct {
		directory_which	which;
		const char*		title;
		ItemNote		note;
	} settings[] = {
		{ B_USER_SETTINGS_DIRECTORY, B_TRANSLATE_MARK("Your settings"),
			NOTE_PASSWORDS },
		{ B_USER_NONPACKAGED_DIRECTORY,
			B_TRANSLATE_MARK("Your apps installed by hand"), NOTE_DRIVERS },
		{ B_SYSTEM_SETTINGS_DIRECTORY, B_TRANSLATE_MARK("System settings"),
			NOTE_NONE },
		{ B_SYSTEM_NONPACKAGED_DIRECTORY,
			B_TRANSLATE_MARK("System apps installed by hand"), NOTE_DRIVERS },
	};
	for (const auto& folder : settings) {
		status_t status = _AddFolder(plan, GROUP_SETTINGS, folder.title,
			directory_path(folder.which), folder.note);
		if (status == B_CANCELED)
			return status;
	}

	status_t status = _ScanHome(plan);
	if (status == B_CANCELED)
		return status;

	// What is left out on purpose, measured so that people can see it
	dev_t boot = dev_for_path("/boot");
	struct {
		directory_which	which;
		const char*		title;
		ItemNote		note;
	} leftOut[] = {
		{ B_USER_CACHE_DIRECTORY, B_TRANSLATE_MARK("Your caches"),
			NOTE_CACHE },
		{ B_USER_VAR_DIRECTORY,
			B_TRANSLATE_MARK("Your logs and temporary files"), NOTE_TEMPORARY },
		{ B_SYSTEM_CACHE_DIRECTORY, B_TRANSLATE_MARK("System caches"),
			NOTE_CACHE },
		{ B_SYSTEM_VAR_DIRECTORY,
			B_TRANSLATE_MARK("System logs, temporary files and swap"),
			NOTE_TEMPORARY },
	};
	for (const auto& folder : leftOut) {
		status = _AddFolder(plan, GROUP_LEFT_OUT, folder.title,
			directory_path(folder.which), folder.note);
		if (status == B_CANCELED)
			return status;
	}
	status = _AddFolder(plan, GROUP_LEFT_OUT, B_TRANSLATE_MARK("Trash"),
		directory_path(B_TRASH_DIRECTORY, boot), NOTE_TRASH);
	if (status == B_CANCELED)
		return status;

	fTitle = "";
	_Progress();
	return B_OK;
}


void
Scanner::_ScanPackages(Plan& plan)
{
	struct {
		BPackageInstallationLocation	location;
		PackageLocation					where;
		directory_which					folder;
	} locations[] = {
		{ B_PACKAGE_INSTALLATION_LOCATION_SYSTEM, PACKAGE_SYSTEM,
			B_SYSTEM_PACKAGES_DIRECTORY },
		{ B_PACKAGE_INSTALLATION_LOCATION_HOME, PACKAGE_HOME,
			B_USER_PACKAGES_DIRECTORY },
	};

	BPackageRoster roster;
	for (const auto& location : locations) {
		BString folder = directory_path(location.folder);
		BPackageInfoSet infos;
		if (roster.GetActivePackages(location.location, infos) != B_OK) {
			// Without the package daemon: what is in the folder
			_AddPackagesFromFolder(plan, location.where, folder);
			continue;
		}

		BPackageInfoSet::Iterator iterator = infos.GetIterator();
		while (const BPackageInfo* info = iterator.Next()) {
			PackageEntry entry;
			entry.name = info->Name();
			entry.version = info->Version().ToString();
			entry.fileName = info->FileName();
			entry.path = folder;
			entry.path << "/" << entry.fileName;
			entry.location = location.where;
			entry.buildSpecific = is_build_specific(entry.fileName)
				|| is_build_specific(entry.version);

			struct stat st;
			if (stat(entry.path.String(), &st) == 0)
				entry.bytes = st.st_size;
			else {
				BString problem;
				problem.SetToFormat("Can't find the package file %s",
					entry.path.String());
				plan.problems.push_back(problem);
			}
			plan.packages.push_back(entry);
		}
	}

	std::sort(plan.packages.begin(), plan.packages.end(), compare_packages);
}


void
Scanner::_AddPackagesFromFolder(Plan& plan, PackageLocation location,
	const char* folder)
{
	DIR* dir = opendir(folder);
	if (dir == NULL)
		return;

	while (dirent* entry = readdir(dir)) {
		size_t length = strlen(entry->d_name);
		if (length < 5 || strcmp(entry->d_name + length - 5, ".hpkg") != 0)
			continue;

		PackageEntry package;
		package.fileName = entry->d_name;
		package.path = folder;
		package.path << "/" << entry->d_name;
		package.location = location;

		BPackageInfo info;
		if (info.ReadFromPackageFile(package.path.String()) == B_OK) {
			package.name = info.Name();
			package.version = info.Version().ToString();
		} else {
			package.name = package.fileName;
			package.name.Truncate(package.name.FindFirst('-') >= 0
				? package.name.FindFirst('-') : length - 5);
		}
		package.buildSpecific = is_build_specific(package.fileName)
			|| is_build_specific(package.version);

		struct stat st;
		if (stat(package.path.String(), &st) == 0)
			package.bytes = st.st_size;
		plan.packages.push_back(package);
	}
	closedir(dir);
}


status_t
Scanner::_AddFolder(Plan& plan, ItemGroup group, const char* title,
	const char* path, ItemNote note)
{
	PlanItem item;
	item.group = group;
	item.title = title;
	item.path = path;
	item.note = note;

	struct stat st;
	if (path == NULL || path[0] == '\0' || lstat(path, &st) != 0) {
		item.exists = false;
		plan.items.push_back(item);
		return B_OK;
	}

	fTitle = title;
	_Progress();
	status_t status = _Walk(path, st.st_dev, item.stats, plan);
	if (status == B_CANCELED)
		return status;

	if (note == NOTE_DRIVERS) {
		// Drivers put in by hand may not fit a newer system: saved, but
		// not put back by default (design.md, section 2.2).
		BString kernel(path);
		kernel << "/add-ons/kernel";
		if (lstat(kernel.String(), &st) == 0) {
			FolderStats drivers;
			Plan scratch;
			_Walk(kernel.String(), st.st_dev, drivers, scratch);
			item.driverFiles = drivers.files;
		}
		if (item.driverFiles == 0)
			item.note = NOTE_NONE;
	}

	plan.items.push_back(item);
	return B_OK;
}


status_t
Scanner::_ScanHome(Plan& plan)
{
	BString home = directory_path(B_USER_DIRECTORY);
	BString config = directory_path(B_USER_CONFIG_DIRECTORY);
	DIR* dir = opendir(home.String());
	if (dir == NULL) {
		plan.problems.push_back(BString("Can't read the home folder ")
			<< home);
		return B_OK;
	}

	std::vector<PlanItem> items;
	struct stat homeStat;
	lstat(home.String(), &homeStat);

	while (dirent* entry = readdir(dir)) {
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		BString path(home);
		path << "/" << entry->d_name;
		// ~/config: its settings are counted above, the rest left out
		if (path == config)
			continue;

		PlanItem item;
		item.group = fSetupOnly ? GROUP_LEFT_OUT : GROUP_FILES;
		item.note = fSetupOnly ? NOTE_SETUP_ONLY : NOTE_NONE;
		item.title = entry->d_name;
		item.path = path;

		fTitle = entry->d_name;
		_Progress();

		struct stat st;
		if (lstat(path.String(), &st) != 0)
			_Unreadable(path, item.stats, plan);
		else if (st.st_dev != homeStat.st_dev)
			item.stats.otherVolumes++;
		else if (S_ISDIR(st.st_mode)) {
			if (_Walk(path, st.st_dev, item.stats, plan) == B_CANCELED) {
				closedir(dir);
				return B_CANCELED;
			}
		} else
			_AddFile(path, st, item.stats);

		items.push_back(item);
	}
	closedir(dir);

	std::sort(items.begin(), items.end(), compare_items);
	plan.items.insert(plan.items.end(), items.begin(), items.end());
	return B_OK;
}


// Adds the folder at path and everything in it to stats. Links are counted,
// not followed; other volumes mounted inside are not entered.
status_t
Scanner::_Walk(const char* path, dev_t device, FolderStats& stats, Plan& plan)
{
	if (fCanceled)
		return B_CANCELED;

	DIR* dir = opendir(path);
	if (dir == NULL) {
		_Unreadable(path, stats, plan);
		return B_OK;
	}
	_AddNode(path, true, stats);

	BString child;
	while (dirent* entry = readdir(dir)) {
		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
			continue;

		child = path;
		child << "/" << entry->d_name;

		struct stat st;
		if (lstat(child.String(), &st) != 0) {
			_Unreadable(child, stats, plan);
			continue;
		}
		if (st.st_dev != device) {
			stats.otherVolumes++;
			continue;
		}

		if (S_ISDIR(st.st_mode)) {
			if (_Walk(child.String(), device, stats, plan) == B_CANCELED) {
				closedir(dir);
				return B_CANCELED;
			}
			continue;
		}

		_AddFile(child.String(), st, stats);
	}
	closedir(dir);
	return fCanceled ? B_CANCELED : B_OK;
}


// Counts a file or link that isn't a folder.
void
Scanner::_AddFile(const char* path, const struct stat& st, FolderStats& stats)
{
	if (S_ISLNK(st.st_mode))
		stats.links++;
	else {
		stats.files++;
		stats.bytes += st.st_size;
		if (st.st_size >= kSplitSize)
			stats.largeFiles++;
		if (st.st_size > stats.largestFile) {
			stats.largestFile = st.st_size;
			stats.largestPath = path;
		}
	}
	_AddNode(path, false, stats);

	fFilesSeen++;
	if ((fFilesSeen & 0xff) == 0)
		_Progress();
}


// Adds the size of a node's attributes, and counts the node.
void
Scanner::_AddNode(const char* path, bool folder, FolderStats& stats)
{
	if (folder)
		stats.folders++;

	int fd = open(path, O_RDONLY | O_NOTRAVERSE);
	if (fd < 0) {
		// A file that can't be opened can't be saved either.
		if (!folder)
			stats.unreadable++;
		return;
	}

	DIR* attributes = fs_fopen_attr_dir(fd);
	if (attributes != NULL) {
		while (dirent* entry = fs_read_attr_dir(attributes)) {
			attr_info info;
			if (fs_stat_attr(fd, entry->d_name, &info) == 0)
				stats.attributeBytes += info.size;
		}
		fs_close_attr_dir(attributes);
	}
	close(fd);
}


void
Scanner::_Unreadable(const char* path, FolderStats& stats, Plan& plan)
{
	stats.unreadable++;
	if (fUnreadableReported++ < kMaxUnreadableReported) {
		BString problem;
		problem.SetToFormat("Can't read %s: %s", path, strerror(errno));
		plan.problems.push_back(problem);
	}
}


void
Scanner::_Progress()
{
	if (fListener == NULL)
		return;
	bigtime_t now = system_time();
	if (!fTitle.IsEmpty() && now - fLastProgress < kProgressInterval)
		return;
	fLastProgress = now;
	fListener->ScanProgress(fTitle.String(), fFilesSeen);
}
