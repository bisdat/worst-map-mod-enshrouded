"""Verify the clip analysis against the pinned, unmodified client. Pass its PE path."""
from pathlib import Path
import sys
import struct

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "compat"))
from scan_client import ClientImage


def verify(path):
    image = ClientImage(path.read_bytes())
    assert image.sha256 == "20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d"

    def code(rva, expected):
        b = bytes.fromhex(expected)
        i = rva - image.text_rva
        assert image.text[i:i+len(b)] == b, hex(rva)

    def call(rva, target):
        code(rva, "e8")
        delta, = struct.unpack_from("<i", image.text, rva - image.text_rva + 1)
        assert rva + 5 + delta == target, hex(rva)

    code(0xc3b359, "45 0f 57 c0")  # zero XMM8 through the centering size call
    code(0xc3bc10, "48 8d 4c 24 60 48 89 44 24 40")
    call(0xc3bc1a, 0xa430d0)
    code(0xa4310d, "48 89 47 08")
    code(0xc3bc41, "48 8b 4c 24 68 41 0f 28 c0 41 0f 14 c0 66 48 0f 7e c2")
    call(0xc3bc53, 0x11fe4e0)
    code(0x11fe4fe, "f3 0f 11 51 78 f3 0f 11 49 7c")
    call(0xc3bc5b, 0xc432d0)
    call(0xc43670, 0xd959f0)
    call(0xc3bc65, 0xa46640)
    assert image.read_rdata(image.base+0x1dccd18, 14) == b"doMapVignette\0"
    assert image.read_rdata(image.base+0x1dccc90, 18) == b"MapCenteringFrame\0"
    call(0xc3b740, 0x11e5c50)
    code(0x11e5c50, "48 8d 81 14 01 00 00 c3")
    site = "0F 10 00 F3 0F 11 7C 24 20 0F 11 45 B0 C7 45 B8 00 00 C8 43"
    code(0xc3b764, site)
    assert image.text.count(bytes.fromhex(site)) == 1
    for rva, size in [(0x155c2cc, 400), (0x155a4c0, 200)]:
        assert struct.unpack("<f", image.read_rdata(image.base+rva, 4))[0] == size
    # Cursor branch, axis orientation, scale, current-build pan and view pointer.
    code(0xc436a1, "f3 41 0f 10 75 28 f3 41 0f 10 7d 2c")
    code(0xc436f7, "f3 41 0f 5c 45 3c")
    code(0xc43576, "f3 45 0f 59 6d 38")
    code(0xc4358b, "f3 45 0f 59 5d 3c")
    code(0xc43619, "f3 41 0f 10 85 d0 01 00 00")
    # Map control measurements. Verify each runtime scan, argument/rectangle
    # provenance and its supporting layout call against the actual disk image.
    for addr, expected in [
        (0xc3bb09,"48 8D 4C 24 60 0F 10 30 0F C6 F6 AA"),
        (0xc3f9e0,"41 0F 10 16 48 8D 95 B0 00 00 00 41 B1 01"),
        (0xc3e52f,"41 0F 10 1E 45 33 C9 48 8D 55 40 41 0F 28 D7"),
        (0xc3e1c8,"4C 8D 8D 28 06 00 00 48 8D 55 18 48 8D 8D A0 00 00 00")]:
        code(addr, expected)
        assert image.text.count(bytes.fromhex(expected)) == 1, hex(addr)
    for addr, target in [(0xc3bafa,0xd10a60),(0xc3bb04,0x11e5c50),
                         (0xc3bb1d,0xc3f740),(0xc3bb25,0xc3e2c0),(0xc3bbc8,0xc3d810),
                         (0xc3fa51,0xce9540),(0xc3e58e,0xce9540),
                         (0xc3e0f4,0x11e5c50),(0xc3e1da,0xa4f370)]:
        call(addr,target)
    for addr, name in [(0x1dccd28,b"doWorldStats"),(0x1dccdd8,b"doMapMarkerFiltering"),
                       (0x1dcce28,b"bottomControlHints")]:
        assert image.read_rdata(image.base+addr,len(name)+1) == name+b"\0"
    for addr, value in [(0x14035fc,30),(0x1405288,60)]:
        assert struct.unpack("<f",image.read_rdata(image.base+addr,4))[0] == value
    # Both side panels select expansion from submenu equality in R12B.
    # The low lane survives the intervening Win64 calls in a nonvolatile XMM.
    code(0xc3f786,"41 0F 94 C4")
    code(0xc3e38d,"41 0F 94 C4")
    for addr in (0xc3f968,0xc3e4c0): call(addr,0xa4d8f0)
    for addr in (0xc3f98d,0xc3e4e5): call(addr,0xa52690)
    code(0xc3f9a0,"44 0F 28 D0")
    code(0xc3e510,"44 0F 28 F8")
    # Context routine uses R14B for contextual controls and RDI for the resolved
    # marker target. With both zero it bypasses both pieces of foreground UI.
    call(0xc44e69, 0xc3be20)
    code(0xc3c3aa,"48 85 FF 75 1E")
    code(0xc3c3c8,"E9 A4 06 00 00")
    assert image.read_rdata(image.base+0x1dccca8,10) == b"blackFade\0"
    code(0xc3bcc2,"48 8B 4E 08 48 39 0E")
    code(0xc3bd39,"C1 E0 18")
    call(0xc3bd42, 0xa4dd70)
    code(0xc3bd72,"0F B6 87 F8 00 00 00")
    for addr, signature in [(0xc3c198,"45 84 F6 0F 84 D5 01 00 00 45 32 FF"),
                            (0xc3bcc9,"0F 85 78 00 00 00 33 C0 48 C7 44 24 38 01 00 00 00"),
                            (0xc3bd3c,"89 85 C0 00 00 00 E8 29 20 E1 FF")]:
        code(addr,signature)
        assert image.text.count(bytes.fromhex(signature)) == 1
    print("Verified marker context, blackFade branch and submitted alpha")
    print("Verified cursor mapping and four unique read-only map control sites on 27063612")
    print("Verified centering, canvas, node layout and unique vignette observer on 27063612")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
