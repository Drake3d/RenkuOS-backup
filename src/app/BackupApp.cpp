/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include <AboutWindow.h>
#include <Application.h>
#include <Catalog.h>

#include "MainWindow.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BackupApp"


static const char* kSignature = "application/x-vnd.RenkuOS-Backup";


class BackupApp : public BApplication {
public:
	BackupApp()
		:
		BApplication(kSignature),
		fWindow(NULL)
	{
	}

	virtual void ReadyToRun()
	{
		fWindow = new MainWindow();
		fWindow->Show();
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == B_SILENT_RELAUNCH && fWindow != NULL) {
			// Opened again, from Deskbar perhaps: bring the window forward
			fWindow->Activate();
			return;
		}
		BApplication::MessageReceived(message);
	}

	virtual void AboutRequested()
	{
		BAboutWindow* about = new BAboutWindow(
			B_TRANSLATE_SYSTEM_NAME("RenkuOS Backup"), kSignature);
		about->AddDescription(B_TRANSLATE("Back up the apps you installed, "
			"your settings and your files to another disk, and put them back "
			"on this computer or a fresh installation."));
		about->AddCopyright(2026, "RenkuOS contributors");
		about->Show();
	}

private:
	MainWindow*	fWindow;
};


int
main()
{
	BackupApp app;
	app.Run();
	return 0;
}
