#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
#
# Draws the RenkuOS Backup icon in the RenkuOS style: a navy external disk,
# seen at a slight angle like the other RenkuOS icons, with the logo's orange
# arrow going down into it. Writes RenkuOSBackup.hvif next to this script and
# the icon resource in ../RenkuOSBackup.rdef.
#
#   make_icon.py
#
# hvif.py comes from Dock (github.com/Drake3d/renku-dock), which has the
# same authors and license.

import os

from hvif import Gradient, Icon, Solid, ellipse, polygon, rdef_hex, rgb, \
	rounded_rect

HERE = os.path.dirname(os.path.abspath(__file__))

NAVY = "#1D2A3A"
ORANGE = "#FC5B01"
OUTLINE = rgb("#0E151F")
SMALL = 0.6


def outline(icon, path):
	icon.stroke(Solid(OUTLINE), 1, path, min_scale=SMALL)
	icon.stroke(Solid(OUTLINE), 2, path, max_scale=SMALL)


def disk():
	icon = Icon()

	# shadow on the ground
	icon.fill(Gradient.radial((32, 58), 28, [(0, rgb("#000000", 110)),
			(1, rgb("#000000", 0))], squash=0.2),
		ellipse((32, 58), 28, 5.5), min_scale=SMALL)

	# the top of the disk, seen from slightly above
	top = polygon((10, 30), (54, 30), (60, 38), (4, 38))
	icon.fill(Gradient.linear((0, 30), (0, 38), [(0, rgb("#6A86B0")),
			(1, rgb("#3D587C"))]), top)
	outline(icon, top)

	# its front
	front = rounded_rect(4, 38, 60, 56, 3)
	icon.fill(Gradient.linear((0, 38), (0, 56), [(0, rgb("#55709A")),
			(0.45, rgb(NAVY)), (1, rgb("#101A26"))]), front)
	outline(icon, front)
	icon.stroke(Solid(rgb("#FFFFFF", 150)), 1, polygon((6, 39.5), (58, 39.5)),
		round_joins=False, min_scale=SMALL)

	# a slot and a light on the front
	icon.stroke(Solid(rgb("#0B121B")), 1.5, polygon((10, 48), (34, 48)),
		round_joins=False, min_scale=SMALL)
	icon.fill(Gradient.radial((50, 47), 3, [(0, rgb("#E6FFE0")),
			(1, rgb("#3FBF4A"))]), ellipse((50, 47.5), 2.2))

	# the logo's orange arrow, going down into the disk
	arrow = polygon((26, 4), (38, 4), (38, 18), (46, 18), (32, 33),
		(18, 18), (26, 18))
	icon.fill(Gradient.linear((26, 4), (38, 33), [(0, rgb("#FFC59E")),
			(0.45, rgb(ORANGE)), (1, rgb("#9E3300"))]), arrow)
	outline(icon, arrow)
	return icon


BEGIN = "// BEGIN ICON: drawn by icons/make_icon.py, don't edit by hand\n"
END = "// END ICON\n"


def main():
	data = disk().encode()
	with open(os.path.join(HERE, "RenkuOSBackup.hvif"), "wb") as f:
		f.write(data)
	print("RenkuOS Backup: %d bytes" % len(data))

	path = os.path.join(HERE, "..", "RenkuOSBackup.rdef")
	text = open(path).read()
	block = BEGIN + "\nresource vector_icon {\n%s};\n" % rdef_hex(data) + END
	if BEGIN in text:
		start = text.index(BEGIN)
		end = text.index(END) + len(END)
		text = text[:start] + block + text[end:]
	else:
		text = text.rstrip("\n") + "\n\n" + block
	open(path, "w").write(text)


if __name__ == "__main__":
	main()
