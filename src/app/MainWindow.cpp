/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "MainWindow.h"

#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <LayoutBuilder.h>
#include <Messenger.h>
#include <StringFormat.h>
#include <StringView.h>

#include "Units.h"
#include "Scanner.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


enum {
	MSG_LOOK_AGAIN		= 'lkag',
	MSG_SETUP_ONLY		= 'stup',
	MSG_SCAN_PROGRESS	= 'scpr',
	MSG_SCAN_DONE		= 'scdn'
};

enum {
	COLUMN_WHAT,
	COLUMN_FILES,
	COLUMN_SIZE,
	COLUMN_NOTE
};


// Passes the scanner's progress to the window, from the scan thread.
class ScanJob : public ScanListener {
public:
	ScanJob(Scanner* scanner, BWindow* window, int32 generation)
		:
		scanner(scanner),
		target(window),
		generation(generation)
	{
	}

	virtual void ScanProgress(const char* title, int64 files)
	{
		BMessage message(MSG_SCAN_PROGRESS);
		message.AddString("title", title);
		message.AddInt64("files", files);
		message.AddInt32("generation", generation);
		// Never wait: the window may be waiting for this thread to end.
		target.SendMessage(&message, (BHandler*)NULL, 0);
	}

	Scanner*	scanner;
	BMessenger	target;
	int32		generation;
};


MainWindow::MainWindow()
	:
	BWindow(BRect(0, 0, 799, 559), B_TRANSLATE_SYSTEM_NAME("RenkuOS Backup"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fScanner(NULL),
	fScanThread(-1),
	fGeneration(0)
{
	float scale = be_plain_font->Size() / 12.0f;

	fSummary = new BStringView("summary", "");
	BFont bold(be_bold_font);
	bold.SetSize(be_plain_font->Size() * 1.2f);
	fSummary->SetFont(&bold);

	BStringView* explanation = new BStringView("explanation",
		B_TRANSLATE("This version only shows what a backup would save. "
			"Nothing is written."));

	fSetupOnly = new BCheckBox("setupOnly",
		B_TRANSLATE("Setup only: leave out your personal files"),
		new BMessage(MSG_SETUP_ONLY));
	fLookAgain = new BButton("lookAgain", B_TRANSLATE("Look again"),
		new BMessage(MSG_LOOK_AGAIN));

	fList = new BColumnListView("plan", 0, B_FANCY_BORDER, true);
	fList->SetSortingEnabled(false);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("What"), 300 * scale,
		100 * scale, 1000 * scale, B_TRUNCATE_MIDDLE), COLUMN_WHAT);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Files"), 110 * scale,
		50 * scale, 200 * scale, B_TRUNCATE_END, B_ALIGN_RIGHT), COLUMN_FILES);
	fList->AddColumn(new BSizeColumn(B_TRANSLATE("Size"), 90 * scale,
		50 * scale, 200 * scale, B_ALIGN_RIGHT), COLUMN_SIZE);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Note"), 290 * scale,
		100 * scale, 2000 * scale, B_TRUNCATE_END), COLUMN_NOTE);

	fStatus = new BStringView("status", "");

	// Text lines may be as wide as the window; by default they would hold
	// it to their own width.
	BSize wide(B_SIZE_UNLIMITED, B_SIZE_UNSET);
	fSummary->SetExplicitMaxSize(wide);
	explanation->SetExplicitMaxSize(wide);
	fStatus->SetExplicitMaxSize(wide);

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fSummary)
		.Add(explanation)
		.AddGroup(B_HORIZONTAL)
			.Add(fSetupOnly)
			.AddGlue()
			.Add(fLookAgain)
		.End()
		.Add(fList)
		.Add(fStatus);

	ResizeTo(800 * scale, 560 * scale);
	CenterOnScreen();

	_StartScan();
}


MainWindow::~MainWindow()
{
	_StopScan();
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case MSG_LOOK_AGAIN:
		case MSG_SETUP_ONLY:
			_StartScan();
			break;

		case MSG_SCAN_PROGRESS:
		{
			const char* title;
			int64 files;
			if (message->GetInt32("generation", -1) != fGeneration
				|| message->FindString("title", &title) != B_OK
				|| message->FindInt64("files", &files) != B_OK
				|| title[0] == '\0')
				break;
			const char* translated = B_TRANSLATE_NOCOLLECT_ALL(title,
				"Scanner", NULL);
			BString text;
			static BStringFormat format(B_TRANSLATE("Looking at %title%… "
				"{0, plural, one{# file} other{# files}} so far"));
			format.Format(text, files);
			text.ReplaceFirst("%title%", translated);
			fStatus->SetText(text);
			break;
		}

		case MSG_SCAN_DONE:
		{
			Plan* plan;
			if (message->FindPointer("plan", (void**)&plan) != B_OK)
				break;
			// A scan that was stopped: its thread is gone already.
			if (message->GetInt32("generation", -1) != fGeneration) {
				delete plan;
				break;
			}
			status_t status = message->GetInt32("status", B_ERROR);
			if (fScanThread >= 0) {
				wait_for_thread(fScanThread, NULL);
				fScanThread = -1;
				delete fScanner;
				fScanner = NULL;
			}
			if (status == B_OK)
				_ShowPlan(*plan);
			else
				fSummary->SetText(B_TRANSLATE("Looking failed."));
			delete plan;
			fLookAgain->SetEnabled(true);
			fSetupOnly->SetEnabled(true);
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}


bool
MainWindow::QuitRequested()
{
	_StopScan();
	return true;
}


status_t
MainWindow::_ScanThread(void* data)
{
	ScanJob* job = (ScanJob*)data;
	Plan* plan = new Plan;
	status_t status = job->scanner->Scan(*plan, job);

	BMessage done(MSG_SCAN_DONE);
	done.AddPointer("plan", plan);
	done.AddInt32("status", status);
	done.AddInt32("generation", job->generation);
	// The window deletes the plan, unless the message can't get there; it
	// doesn't wait long: the window may be waiting for this thread to end.
	if (job->target.SendMessage(&done, (BHandler*)NULL, 1000000) != B_OK)
		delete plan;
	delete job;
	return status;
}


void
MainWindow::_StartScan()
{
	_StopScan();

	fList->Clear();
	fSummary->SetText(B_TRANSLATE("Looking at what a backup would save…"));
	fStatus->SetText("");
	fLookAgain->SetEnabled(false);
	fSetupOnly->SetEnabled(false);

	fGeneration++;
	fScanner = new Scanner(fSetupOnly->Value() == B_CONTROL_ON);
	ScanJob* job = new ScanJob(fScanner, this, fGeneration);
	fScanThread = spawn_thread(_ScanThread, "scan", B_LOW_PRIORITY, job);
	if (fScanThread < 0 || resume_thread(fScanThread) != B_OK) {
		delete job;
		delete fScanner;
		fScanner = NULL;
		fScanThread = -1;
		fSummary->SetText(B_TRANSLATE("Couldn't start looking."));
		fLookAgain->SetEnabled(true);
		fSetupOnly->SetEnabled(true);
	}
}


// Stops a scan that is still running and waits for its thread. Its last
// messages, if any, are ignored: they carry an older generation.
void
MainWindow::_StopScan()
{
	if (fScanThread < 0)
		return;
	fScanner->Cancel();
	wait_for_thread(fScanThread, NULL);
	fScanThread = -1;
	delete fScanner;
	fScanner = NULL;
	fGeneration++;
}


void
MainWindow::_ShowPlan(const Plan& plan)
{
	fList->Clear();

	BString summary;
	summary.SetToFormat(B_TRANSLATE("A backup would save about %s, before "
		"compression."), format_size(plan.SavedBytes()).String());
	fSummary->SetText(summary);

	static BStringFormat packagesFormat(B_TRANSLATE(
		"{0, plural, one{# package} other{# packages}}"));

	// BStringFormat::Format() adds to the end of the string it's given.
	auto packages = [](int64 number) {
		BString text;
		packagesFormat.Format(text, number);
		return text;
	};

	// Apps
	BString count = packages(plan.SavedPackageCount());
	BRow* apps = _AddRow(NULL, B_TRANSLATE("Apps"), count,
		plan.SavedPackageBytes(), "");

	struct {
		const char*	title;
		bool		buildSpecific;
		int32		location;
		const char*	note;
	} packageGroups[] = {
		{ B_TRANSLATE("System packages"), false, PACKAGE_SYSTEM,
			B_TRANSLATE("Saved, so that a restore works without a network") },
		{ B_TRANSLATE("Your packages"), false, PACKAGE_HOME, "" },
		{ B_TRANSLATE("Packages of this build of RenkuOS"), true, -1,
			B_TRANSLATE("Listed, not saved: they fit only this build") },
	};
	for (const auto& group : packageGroups) {
		int64 number = 0;
		off_t bytes = 0;
		for (const PackageEntry& package : plan.packages) {
			if (package.buildSpecific == group.buildSpecific
				&& (group.location < 0 || package.location == group.location)) {
				number++;
				bytes += package.bytes;
			}
		}
		if (number == 0)
			continue;
		count = packages(number);
		BRow* parent = _AddRow(apps, group.title, count, bytes, group.note);
		for (const PackageEntry& package : plan.packages) {
			if (package.buildSpecific != group.buildSpecific
				|| (group.location >= 0 && package.location != group.location))
				continue;
			BString title(package.name);
			title << " " << package.version;
			_AddRow(parent, title, "", package.bytes, "");
		}
		fList->ExpandOrCollapse(parent, false);
	}

	// Settings, files and what is left out
	struct {
		ItemGroup	group;
		const char*	title;
	} groups[] = {
		{ GROUP_SETTINGS, B_TRANSLATE("Settings") },
		{ GROUP_FILES, B_TRANSLATE("Your files") },
		{ GROUP_LEFT_OUT, B_TRANSLATE("Left out") },
	};
	static BStringFormat filesFormat(B_TRANSLATE(
		"{0, plural, one{# file} other{# files}}"));
	for (const auto& group : groups) {
		if (group.group == GROUP_FILES && plan.setupOnly)
			continue;
		FolderStats stats = plan.GroupStats(group.group);
		count = "";
		filesFormat.Format(count, stats.files);
		BRow* parent = _AddRow(NULL, group.title, count, stats.TotalBytes(),
			group.group == GROUP_LEFT_OUT
				? B_TRANSLATE("Not in the backup") : "");
		_AddItems(plan, group.group, parent);
	}

	// Problems
	if (plan.problems.empty()) {
		fStatus->SetText(B_TRANSLATE("Every file can be read."));
	} else {
		static BStringFormat problemsFormat(B_TRANSLATE("{0, plural, "
			"one{# problem: see \"Problems\" in the list}"
			"other{# problems: see \"Problems\" in the list}}"));
		BString text;
		problemsFormat.Format(text, (int32)plan.problems.size());
		fStatus->SetText(text);

		BRow* problems = _AddRow(NULL, B_TRANSLATE("Problems"), "", -1, "");
		for (const BString& problem : plan.problems)
			_AddRow(problems, problem, "", -1, "");
	}
}


BRow*
MainWindow::_AddRow(BRow* parent, const char* title, const BString& count,
	off_t size, const char* note)
{
	BRow* row = new BRow();
	row->SetField(new BStringField(title), COLUMN_WHAT);
	row->SetField(new BStringField(count), COLUMN_FILES);
	if (size >= 0)
		row->SetField(new BSizeField(size), COLUMN_SIZE);
	row->SetField(new BStringField(note), COLUMN_NOTE);
	fList->AddRow(row, parent);
	if (parent != NULL)
		fList->ExpandOrCollapse(parent, true);
	return row;
}


void
MainWindow::_AddItems(const Plan& plan, ItemGroup group, BRow* parent)
{
	static BStringFormat filesFormat(B_TRANSLATE(
		"{0, plural, one{# file} other{# files}}"));

	for (const PlanItem& item : plan.items) {
		if (item.group != group)
			continue;

		// The scanner's own titles are translated; your folders' names not.
		bool yours = item.group == GROUP_FILES
			|| item.note == NOTE_SETUP_ONLY;
		const char* title = yours ? item.title.String()
			: B_TRANSLATE_NOCOLLECT_ALL(item.title.String(), "Scanner", NULL);

		BString count;
		BString note;
		if (!item.exists)
			note = B_TRANSLATE("Not there");
		else {
			filesFormat.Format(count, item.stats.files);
			note = _NoteText(item);
			if (group != GROUP_LEFT_OUT && item.stats.largeFiles > 0) {
				static BStringFormat largeFormat(B_TRANSLATE("{0, plural, "
					"one{# file over 3.5 GiB, stored in parts}"
					"other{# files over 3.5 GiB, stored in parts}}"));
				BString large;
				largeFormat.Format(large, item.stats.largeFiles);
				if (!note.IsEmpty())
					note << "; ";
				note << large;
			}
			if (item.stats.unreadable > 0) {
				static BStringFormat unreadableFormat(B_TRANSLATE("{0, plural, "
					"one{# can't be read}other{# can't be read}}"));
				BString unreadable;
				unreadableFormat.Format(unreadable, item.stats.unreadable);
				if (!note.IsEmpty())
					note << "; ";
				note << unreadable;
			}
		}
		if (note.IsEmpty() && group != GROUP_FILES)
			note = format_path(item.path);

		_AddRow(parent, title, count, item.stats.TotalBytes(), note);
	}
}


const char*
MainWindow::_NoteText(const PlanItem& item)
{
	switch (item.note) {
		case NOTE_PASSWORDS:
			return B_TRANSLATE("Holds your saved passwords and keys");
		case NOTE_DRIVERS:
			return B_TRANSLATE("Drivers in it are saved but not put back");
		case NOTE_CACHE:
			return B_TRANSLATE("Rebuilt on its own");
		case NOTE_TEMPORARY:
			return B_TRANSLATE("Not needed after a restart");
		case NOTE_TRASH:
			return B_TRANSLATE("Empty it, or take out what you want to keep");
		case NOTE_SETUP_ONLY:
			return B_TRANSLATE("Personal files, left out by \"Setup only\"");
		case NOTE_NONE:
			break;
	}
	return "";
}
