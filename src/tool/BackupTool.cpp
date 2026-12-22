/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */

// renkuos-backup: RenkuOS Backup from Terminal. For now it only shows what a
// backup would save:
//
//   renkuos-backup plan [--setup-only] [--details]


#include <stdio.h>
#include <string.h>

#include "Units.h"
#include "Scanner.h"


static const char* kVersion = "0.1.0 alpha 1";


static void
usage(FILE* out)
{
	fprintf(out,
		"Usage: renkuos-backup plan [--setup-only] [--details]\n"
		"\n"
		"  plan          shows what a backup would save and what it would\n"
		"                leave out; nothing is written anywhere\n"
		"  --setup-only  without your personal files: only the apps and\n"
		"                settings\n"
		"  --details     lists every package\n"
		"\n"
		"  --version     shows the version\n");
}


static const char*
note_text(const PlanItem& item)
{
	switch (item.note) {
		case NOTE_PASSWORDS:
			return "holds your saved passwords and keys";
		case NOTE_DRIVERS:
			return "drivers in it are saved but not put back";
		case NOTE_CACHE:
			return "rebuilt on its own";
		case NOTE_TEMPORARY:
			return "not needed after a restart";
		case NOTE_TRASH:
			return "empty it, or take out what you want to keep";
		case NOTE_SETUP_ONLY:
			return "personal files, left out with --setup-only";
		case NOTE_NONE:
			break;
	}
	return NULL;
}


// The title, padded to a column of width characters (not bytes).
static BString
column(const BString& title, int32 width)
{
	BString text(title);
	for (int32 count = text.CountChars(); count < width; count++)
		text << ' ';
	return text;
}


static void
print_item(const PlanItem& item)
{
	if (!item.exists) {
		printf("  %s  (not there)\n", column(item.title, 30).String());
		return;
	}

	BString files;
	files << format_count(item.stats.files)
		<< (item.stats.files == 1 ? " file" : " files");
	printf("  %s %14s %11s  %s\n", column(item.title, 30).String(),
		files.String(), format_size(item.stats.TotalBytes()).String(),
		format_path(item.path).String());

	if (const char* note = note_text(item))
		printf("      %s\n", note);
	if (item.driverFiles > 0) {
		printf("      %s driver file%s\n",
			format_count(item.driverFiles).String(),
			item.driverFiles == 1 ? "" : "s");
	}
	if (item.group != GROUP_LEFT_OUT && item.stats.largeFiles > 0) {
		printf("      %s file%s of %s or more, stored in parts; the largest:"
			" %s, %s\n", format_count(item.stats.largeFiles).String(),
			item.stats.largeFiles == 1 ? "" : "s",
			format_size(kSplitSize).String(),
			format_path(item.stats.largestPath).String(),
			format_size(item.stats.largestFile).String());
	}
	if (item.stats.links > 0) {
		printf("      %s link%s, saved as links\n",
			format_count(item.stats.links).String(),
			item.stats.links == 1 ? "" : "s");
	}
	if (item.stats.unreadable > 0) {
		printf("      %s can't be read and would be missing\n",
			format_count(item.stats.unreadable).String());
	}
	if (item.stats.otherVolumes > 0) {
		printf("      %s other disk%s mounted inside, not included\n",
			format_count(item.stats.otherVolumes).String(),
			item.stats.otherVolumes == 1 ? "" : "s");
	}
}


static void
print_group(const Plan& plan, ItemGroup group, const char* title)
{
	FolderStats stats = plan.GroupStats(group);
	printf("\n%s: %s files, %s\n", title, format_count(stats.files).String(),
		format_size(stats.TotalBytes()).String());
	for (const PlanItem& item : plan.items) {
		if (item.group == group)
			print_item(item);
	}
}


static void
print_packages(const Plan& plan, bool details)
{
	int64 system = 0;
	int64 home = 0;
	for (const PackageEntry& package : plan.packages) {
		if (package.buildSpecific)
			continue;
		if (package.location == PACKAGE_SYSTEM)
			system++;
		else
			home++;
	}

	printf("\nApps: %s packages saved, %s\n",
		format_count(plan.SavedPackageCount()).String(),
		format_size(plan.SavedPackageBytes()).String());
	printf("  %s system packages, %s of yours\n",
		format_count(system).String(), format_count(home).String());

	if (details) {
		for (const PackageEntry& package : plan.packages) {
			if (package.buildSpecific)
				continue;
			BString name(package.name);
			name << " " << package.version;
			printf("    %s %-6s %11s\n", column(name, 50).String(),
				package.location == PACKAGE_SYSTEM ? "system" : "yours",
				format_size(package.bytes).String());
		}
	}

	if (plan.ListedPackageCount() > 0) {
		printf("  Listed, not saved: they fit only this build of RenkuOS"
			" (%s)\n", format_count(plan.ListedPackageCount()).String());
		for (const PackageEntry& package : plan.packages) {
			if (package.buildSpecific) {
				printf("    %s %s\n", package.name.String(),
					package.version.String());
			}
		}
	}
}


static int
plan_command(bool setupOnly, bool details)
{
	Plan plan;
	Scanner scanner(setupOnly);
	status_t status = scanner.Scan(plan);
	if (status != B_OK) {
		fprintf(stderr, "renkuos-backup: looking failed: %s\n",
			strerror(status));
		return 1;
	}

	printf("What a backup would save. Nothing is written.\n\n");
	printf("About %s would be saved, before compression.\n",
		format_size(plan.SavedBytes()).String());

	print_packages(plan, details);
	print_group(plan, GROUP_SETTINGS, "Settings");
	if (!setupOnly)
		print_group(plan, GROUP_FILES, "Your files");
	print_group(plan, GROUP_LEFT_OUT, "Left out");

	if (!plan.problems.empty()) {
		printf("\nProblems:\n");
		for (const BString& problem : plan.problems)
			printf("  %s\n", problem.String());
	}
	return 0;
}


int
main(int argc, char** argv)
{
	if (argc < 2) {
		usage(stderr);
		return 1;
	}

	const char* command = argv[1];
	if (strcmp(command, "--help") == 0 || strcmp(command, "-h") == 0) {
		usage(stdout);
		return 0;
	}
	if (strcmp(command, "--version") == 0) {
		printf("renkuos-backup %s\n", kVersion);
		return 0;
	}
	if (strcmp(command, "plan") != 0) {
		fprintf(stderr, "renkuos-backup: unknown command %s\n\n", command);
		usage(stderr);
		return 1;
	}

	bool setupOnly = false;
	bool details = false;
	for (int i = 2; i < argc; i++) {
		if (strcmp(argv[i], "--setup-only") == 0)
			setupOnly = true;
		else if (strcmp(argv[i], "--details") == 0)
			details = true;
		else {
			fprintf(stderr, "renkuos-backup: unknown option %s\n\n", argv[i]);
			usage(stderr);
			return 1;
		}
	}
	return plan_command(setupOnly, details);
}
