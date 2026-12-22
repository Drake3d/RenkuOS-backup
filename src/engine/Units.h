/*
 * Copyright 2026, RenkuOS contributors.
 * SPDX-License-Identifier: MIT
 */
#ifndef UNITS_H
#define UNITS_H


#include <String.h>


// Sizes and counts for people: "12.4 GiB", "1,204".
BString	format_size(int64 bytes);
BString	format_count(int64 count);
// The path with the home folder written as "~".
BString	format_path(const char* path);


#endif	// UNITS_H
