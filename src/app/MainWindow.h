/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Window.h>

#include "Plan.h"


class BButton;
class BCheckBox;
class BColumnListView;
class BRow;
class BStringView;
class Scanner;


// For now: shows what a backup would save, and what it would leave out.
class MainWindow : public BWindow {
public:
								MainWindow();
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
	static	status_t			_ScanThread(void* data);
			void				_StartScan();
			void				_StopScan();
			void				_ShowPlan(const Plan& plan);
			BRow*				_AddRow(BRow* parent, const char* title,
									const BString& count, off_t size,
									const char* note);
			void				_AddItems(const Plan& plan, ItemGroup group,
									BRow* parent);
			const char*			_NoteText(const PlanItem& item);

			BStringView*		fSummary;
			BCheckBox*			fSetupOnly;
			BButton*			fLookAgain;
			BColumnListView*	fList;
			BStringView*		fStatus;

			Scanner*			fScanner;
			thread_id			fScanThread;
			// Tells the running scan's messages from a stopped one's
			int32				fGeneration;
};


#endif	// MAIN_WINDOW_H
