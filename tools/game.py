"""Undertow Color's settings for the CHGame tools (see CHGame's tools/gamecfg.py)."""

# The game keeps its saves in UNDERTOW.SAV on the SD card (CHSdSave), not in the
# board's two shared save pages, so its image may run into them. (Installing it
# does write over those pages: other games' flash saves on that board are lost.)
SAVE_PAGES = 0

# Rev1's core is about 0.5 KB bigger and the game doesn't fit it yet.
BOARDS = ["rev0"]
