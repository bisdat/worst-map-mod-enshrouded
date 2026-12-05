"""Offline inspection. Run with python tests/qualify_client.py /path/to/enshrouded.exe."""
import hashlib
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"


def require(condition, reason):
    if not condition:
        raise SystemExit(reason)


def inspect(exe):
    data = exe.read_bytes()
    policy = (SRC / "qualification.h").read_text()
    digest = re.search(r'executableHash\[\] = "([0-9a-f]{64})"', policy)[1]
    require(hashlib.sha256(data).hexdigest() == digest, "Unsupported client SHA-256")
    for relative, field in (("kiln/plugins/kiln-greeneye.dll", "greeneyeHash"), ("kiln/kiln-core.dll", "kilnCoreHash"),
                            ("kiln/services/kiln-ui.dll", "renderHash")):
        expected = re.search(field + r'\[\] = "([0-9a-f]{64})"', policy)[1]
        require(hashlib.sha256((exe.parent / relative).read_bytes()).hexdigest() == expected,
                f"{relative} differs from the reviewed Kiln release")
    pe = struct.unpack_from("<I", data, 60)[0]
    machine, sections, stamp = struct.unpack_from("<HHI", data, pe + 4)
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    size = struct.unpack_from("<I", data, pe + 80)[0]
    require(data[pe:pe + 4] == b"PE\0\0" and (machine, stamp, magic, size) ==
            (0x8664, 0x6b10442d, 0x20b, 0x2a7b000), "Unexpected PE metadata")
    base = struct.unpack_from("<Q", data, pe + 48)[0]
    start = pe + 24 + struct.unpack_from("<H", data, pe + 20)[0]
    headers = (struct.unpack_from("<8sIIII", data, start + i * 40) for i in range(sections))
    _, virt, rva, raw_size, raw = next(sec for sec in headers if sec[0].rstrip(b"\0") == b".text")
    code = data[raw:raw + min(virt, raw_size)]

    def unique(pattern):
        rx = b"".join(b"." if b == "??" else re.escape(bytes.fromhex(b)) for b in pattern.split())
        first = re.search(rx, code, re.S)
        require(first is not None and re.compile(rx, re.S).search(code, first.start() + 1) is None,
                "Missing or ambiguous pattern: " + pattern)
        return rva + first.start()

    def boundary(at, length):
        addr = base + at
        dis = subprocess.check_output(["llvm-objdump", "-d", f"--start-address={addr}",
                                       f"--stop-address={addr + length + 15}", exe], text=True)
        require(re.search(rf"^\s*{addr + length:x}:", dis, re.M), f"Split instruction at {at:#x}+{length}")

    bindings = (SRC / "client_27093864.h").read_text()
    rows = re.findall(r'\{"(\w+)", "([^"]+)",\s*(0x\w+), (0x\w+), (\d+), \{([^}]*)\}\}', bindings)
    require(len(rows) == 47, "Unexpected reviewed map binding count")
    installer = (SRC / "map_key_panel.cpp").read_text() + (SRC / "map_hints.inl").read_text()
    for name, pattern, anchor, entry, n, original in rows:
        source = re.search(r'\b(?:fn)?' + name + r' =\s*FindUnique\(\s*((?:"[^"]+"\s*)+)\)', installer)
        require(source and "".join(re.findall(r'"([^"]+)"', source[1])).split() == pattern.split(),
                name + " installer pattern differs from reviewed pattern")
        at, n = int(entry, 16), int(n)
        require(unique(pattern) == int(anchor, 16), name + " moved")
        if n:
            expected = bytes(int(x.strip(), 16) for x in original.split(","))
            require(len(expected) == n and code[at-rva:at-rva+n] == expected, name + " bytes differ")
            boundary(at, n)
    tile_hooks = {"hd_sceneTick": 16, "hd_viewDestroy": 12, "hd_rootDestroy": 18, "hd_registryDestroy": 16}
    tile_rows = re.findall(r'X\((hd_\w+), "([^"]+)", (\d+), ([01]),', (SRC / "map_natives_table.h").read_text())
    require(len(tile_rows) == 15, "Unexpected shared tile binding count")
    for name, pattern, offset, follow in tile_rows:
        at = unique(pattern) + int(offset)
        if follow == "1":
            require(code[at-rva] == 0xe8, name + " call opcode differs")
            at += 5 + struct.unpack_from("<i", code, at-rva+1)[0]
        require(rva <= at < rva + len(code), name + " points outside code")
        if name in tile_hooks:
            boundary(at, tile_hooks[name])

    mesh = dict(re.findall(r'g_(\w+)=host->find\("([^"]+)"', (SRC / "ui_mesh.h").read_text()))
    for name, address in (("allocate", 0x11ccf10), ("submit", 0x11d65e0), ("set", 0x11fd7a0)):
        require(unique(mesh[name]) == address, "Mesh binding moved: " + name)
    shader = re.search(r'\{((?:"[0-9A-F? ]+"\s*)+),\s*(\d+), reinterpret_cast', (SRC / "map_shader.inl").read_text())
    require(shader and unique("".join(re.findall(r'"([^"]+)"', shader[1]))) == 0x1008e40 and
            int(shader[2]) == 13, "Terrain shader hook differs")
    boundary(0x1008e40, 13)

    assets = re.findall(r'\{"([^"]+\.bin)", "([a-f0-9]{64})"\}', policy)
    require({name for name, _ in assets} == {'roads.bin', 'water.bin', 'ground.bin'}, 'Missing asset declaration')
    for name, digest in assets:
        asset = (ROOT / "data" / name).read_bytes()
        require(hashlib.sha256(asset).hexdigest() == digest, "Changed asset " + name)
        if name in ("roads.bin", "water.bin"):
            width, cell = struct.unpack_from("<HH", asset, 4)
            require(asset[:4] == b"RDS1" and cell == 2 and len(asset) % 2 == 0 and
                    width * width == sum(asset[8::2]), "Broken tile coverage in " + name)
    print("PASS: client fingerprint and PE, 47 map anchors, 15 shared tile bindings, "
          "3 mesh bindings, terrain shader anchor, 20 hook boundaries, roads/water/ground integrity and road/water run counts")


if __name__ == "__main__":
    inspect(Path(sys.argv[1]))
