"""Put the painted screens (pages.bin, from screens.py) into a copy of UNDERTOW.DAT.

    python tools/color/patch_dat.py E:\\UNDERTOW.DAT            (writes it in place, keeping UNDERTOW.DAT.bak)
    python tools/color/patch_dat.py UNDERTOW.DAT --out NEW.DAT

Only the title, the 29 chapter cards and the victory / defeat / record pages
change; they keep their places, so the game's check of the colour pack
(UC_BUILD in src/color/pack.h) still passes. Plain Python 3, nothing to install.
"""
import pathlib, shutil, struct, sys

HERE = pathlib.Path(__file__).resolve().parent
UC_BASE, UC_BUILD, UC_SIZE = 172544, 0x077328B8, 976896     # src/color/pack.h
UC_TITLE, UC_CARDS, UC_PAGES = 703488, 711680, 949248
PAGE = 8192


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__); return 2
    src = pathlib.Path(argv[0])
    out = pathlib.Path(argv[argv.index("--out") + 1]) if "--out" in argv else src
    dat = bytearray(src.read_bytes())
    pages = (HERE / "pages.bin").read_bytes()
    if len(pages) != 33 * PAGE:
        sys.exit("pages.bin is the wrong size: run tools/color/screens.py again")
    head = dat[UC_BASE:UC_BASE + 12]
    if len(dat) < UC_BASE + UC_SIZE or head[:4] != b"UCOL" or struct.unpack_from("<I", head, 8)[0] != UC_BUILD:
        sys.exit(f"{src} is not the UNDERTOW.DAT this build of Undertow Color uses (its colour pack differs)")
    assert UC_CARDS == UC_TITLE + PAGE and UC_PAGES == UC_CARDS + 29 * PAGE
    at = UC_BASE + UC_TITLE
    if dat[at:at + len(pages)] == pages:
        print("already has these screens"); return 0
    dat[at:at + len(pages)] = pages
    if out == src:
        shutil.copyfile(src, src.with_name(src.name + ".bak"))
    out.write_bytes(dat)
    print(f"wrote {out}: title, 29 chapter cards, victory, defeat and record replaced")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
