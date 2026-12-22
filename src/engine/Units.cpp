/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */


#include "Units.h"

#include <FindDirectory.h>
#include <Path.h>


BString
format_size(int64 bytes)
{
	static const char* kUnits[] = { "KiB", "MiB", "GiB", "TiB" };

	BString text;
	if (bytes < 1024) {
		text.SetToFormat("%" B_PRId64 " bytes", bytes);
		return text;
	}
	double value = bytes / 1024.0;
	int unit = 0;
	while (value >= 1024 && unit < 3) {
		value /= 1024;
		unit++;
	}
	text.SetToFormat(value < 10 ? "%.1f %s" : "%.0f %s", value, kUnits[unit]);
	return text;
}


BString
format_count(int64 count)
{
	BString digits;
	digits << count;
	BString text;
	int32 length = digits.Length();
	for (int32 i = 0; i < length; i++) {
		if (i > 0 && (length - i) % 3 == 0 && digits[i - 1] != '-')
			text << ',';
		text << digits[i];
	}
	return text;
}


BString
format_path(const char* path)
{
	BString text(path);
	BPath home;
	if (find_directory(B_USER_DIRECTORY, &home) == B_OK) {
		BString prefix(home.Path());
		if (text == prefix)
			return "~";
		prefix << "/";
		if (text.StartsWith(prefix))
			text.Replace(prefix, "~/", 1);
	}
	return text;
}
