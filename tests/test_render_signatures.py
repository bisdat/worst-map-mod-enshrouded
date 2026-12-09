"""Regression: each native terrain/opacity lookup must resolve exactly once.
Run with python tests/test_render_signatures.py [game.exe ...].
The former PopUiClipRect signature matched an inline copy as well as the function.
"""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1] / "src"
source = (root / "layout_table.cpp").read_text(encoding="utf-8")
hint_source = (root / "map_hints.inl").read_text(encoding="utf-8")
sites = []
for name in ("kDrawWorldMapCanvas", "kGetUiDrawList", "kPushClip", "kPopClip", "kPushOpacity",
             "kPopOpacity", "kHintBar", "kHintEntryBody"):
    definition = re.search(r'constexpr char ' + name + r'\[\] = ((?:"[^"]+"\s*)+);', source)
    assert definition, f"Missing {name} signature"
    sites.append((name, "".join(re.findall(r'"([^"]+)"', definition[1]))))
paths = sys.argv[1:] or [
    p for p in [
        r"C:\temp\enshrouded-re\bin\enshrouded.exe",
        r"C:\Program Files (x86)\Steam\steamapps\common\Enshrouded\enshrouded.exe",
    ] if Path(p).exists()
]
assert paths, "No enshrouded.exe binary found to check"
for path in paths:
    data = Path(path).read_bytes()
    for name, signature in sites:
        pattern = b"".join(b"." if byte == "??" else re.escape(bytes.fromhex(byte)) for byte in signature.split())
        matches = list(re.finditer(pattern, data, re.DOTALL))
        assert len(matches) == 1, f"{path}: {name}: expected 1 match, found {len(matches)}"
        if name == "kHintEntryBody":
            # The single hint shows the entry's own text when a flag byte is set: cmp [rdi + flag], bl; je +0x0c;
            # movups [rbp - 0x18], xmm4; mov [rbp - 0x41], bl; movsd [rbp - 8], xmm5. The mod's hints set that flag.
            code = data[matches[0].start():matches[0].start() + 0x300]
            flags = re.findall(rb"\x38\x5f(.)\x74\x0c\x0f\x11\x65\xe8\x88\x5d\xbf\xf2\x0f\x11\x6d\xf8", code, re.DOTALL)
            assert len(flags) == 1, f"{path}: the hint's own-text flag test: expected 1 match, found {len(flags)}"
            writes = re.findall(r"e\[(0x[0-9a-f]+)\] = 1;", hint_source)
            assert writes == [f"{flags[0][0]:#x}"], f"{path}: the mod sets hint flag {writes}, the game reads +{flags[0][0]:#x}"
    print(f"PASS: all {len(sites)} render/hint signatures unique, and the hints' text flag matches, in {path}")
