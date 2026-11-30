"""Give UNDERTOW.CHG its box art for the CHGame's visual SD menu.

The Arduino IDE's build writes a .CHG with no picture (the menu shows its
"no picture" screen). This puts docs/cart.pic -- docs/cart.png in the menu's
own encoding (made by CHGame's tools/chgpack.py from tools/cart.py's drawing)
-- into it, as spec/chg.md lays it out. Plain Python 3, nothing to install.

    python tools/add_boxart.py E:\\GAMES\\UNDERTOW.CHG            (in place)
    python tools/add_boxart.py build\\UndertowColor.ino.chg --out UNDERTOW.CHG
"""
import pathlib, struct, sys, zlib

HERE = pathlib.Path(__file__).resolve().parent
MAGIC, HEADER = 0x31474843, 512
PICTURE_OFF, RECORD_OFF, PICTURE_BYTES = 0x060, 0x06C, 8704


def add(chg: bytes, pic: bytes) -> bytes:
    if len(chg) < HEADER or struct.unpack_from("<I", chg, 0)[0] != MAGIC:
        raise SystemExit("that is not a CHG file")
    if zlib.crc32(chg[:0x1FC]) & 0xFFFFFFFF != struct.unpack_from("<I", chg, 0x1FC)[0]:
        raise SystemExit("the CHG file's header is damaged")
    if len(pic) != PICTURE_BYTES or pic[:4] != b"CHB1":
        raise SystemExit("docs/cart.pic is not a menu picture")
    payload = struct.unpack_from("<I", chg, 0x10)[0]
    h = bytearray(chg[:HEADER])
    body = bytearray(chg[HEADER:HEADER + payload])          # any old picture and record are dropped
    at = -(-(HEADER + len(body)) // 512) * 512
    struct.pack_into("<III", h, PICTURE_OFF, at, len(pic), zlib.crc32(pic) & 0xFFFFFFFF)
    struct.pack_into("<III", h, RECORD_OFF, 0, 0, 0)
    body += bytes(at - HEADER - len(body)) + pic
    struct.pack_into("<I", h, 0x1FC, zlib.crc32(bytes(h[:0x1FC])) & 0xFFFFFFFF)
    return bytes(h) + bytes(body)


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__); return 2
    src = pathlib.Path(argv[0])
    out = pathlib.Path(argv[argv.index("--out") + 1]) if "--out" in argv else src
    out.write_bytes(add(src.read_bytes(), (HERE.parent / "docs" / "cart.pic").read_bytes()))
    print(f"wrote {out} with its box art")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
