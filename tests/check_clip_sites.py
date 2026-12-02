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
    print("Verified centering, canvas, node layout and unique vignette observer on 27063612")


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
