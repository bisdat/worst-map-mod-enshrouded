#!/usr/bin/env python3
"""Read-only compatibility scan for the independently reviewed x64 client builds."""
import argparse
from bisect import bisect_right
import hashlib
import json
from pathlib import Path
import re
import struct
import sys


CATALOG = Path(__file__).with_name("client-builds.json")
PROGRAM_LISTS = {
    "tpl": 0x18, "tpl_opt": 0x28, "read": 0x38, "read_opt": 0x48,
    "write": 0x58, "write_opt": 0x68, "add": 0x78, "remove": 0x88,
    "sys_read": 0x98, "sys_write": 0xB0,
    "other_tpl": 0xD0, "other_read": 0xE0, "other_write": 0xF0, "other_write_unser": 0x100,
    "with": 0x110, "without": 0x120, "any_of": 0x130, "all_write": 0x140, "all_read": 0x150,
    "events_in": 0x160, "events_out": 0x170,
}


class ClientImage:
    def __init__(self, data):
        self.sha256 = hashlib.sha256(data).hexdigest()
        if data[:2] != b"MZ":
            raise ValueError("missing DOS header")
        pe, = struct.unpack_from("<I", data, 0x3C)
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("missing PE header")
        machine, count, self.timestamp = struct.unpack_from("<HHI", data, pe + 4)
        optional_size, = struct.unpack_from("<H", data, pe + 20)
        optional = pe + 24
        magic, = struct.unpack_from("<H", data, optional)
        if machine != 0x8664 or magic != 0x20B or optional_size < 144:
            raise ValueError("expected a Windows x64 PE32+ image")
        self.base, = struct.unpack_from("<Q", data, optional + 24)
        self.size, = struct.unpack_from("<I", data, optional + 56)
        directory_count, = struct.unpack_from("<I", data, optional + 108)
        if directory_count < 4:
            raise ValueError("missing exception directory")
        exception_rva, exception_size = struct.unpack_from("<II", data, optional + 136)
        sections = {}
        for i in range(count):
            pos = optional + optional_size + i * 40
            name, virtual_size, rva, raw_size, raw, _, _, _, _, flags = struct.unpack_from(
                "<8sIIIIIIHHI", data, pos
            )
            name = name.rstrip(b"\0")
            if name in sections or raw + raw_size > len(data):
                raise ValueError("duplicate or truncated PE section")
            size = min(virtual_size, raw_size)
            if rva + virtual_size > self.size:
                raise ValueError("PE section exceeds image")
            sections[name] = (rva, data[raw:raw + size], flags)
        self.text_rva, self.text, flags = sections.get(b".text", (0, b"", 0))
        if not self.text or flags & 0x20000020 != 0x20000020:
            raise ValueError("expected executable .text")
        self.rdata_rva, self.rdata, _ = sections.get(b".rdata", (0, b"", 0))
        pdata_rva, pdata, _ = sections.get(b".pdata", (0, b"", 0))
        start = exception_rva - pdata_rva
        if start < 0 or start + exception_size > len(pdata) or not exception_size or exception_size % 12:
            raise ValueError("invalid x64 exception directory")

        self.unwind = []
        text_end = self.text_rva + len(self.text)
        for begin, end, info in struct.iter_unpack("<III", pdata[start:start + exception_size]):
            if self.text_rva <= begin < end <= text_end and info:
                self.unwind.append((begin, end))
        self.starts = [begin for begin, _ in self.unwind]
        if not self.starts or any(left[1] > right[0] for left, right in zip(self.unwind, self.unwind[1:])):
            raise ValueError("invalid or unsorted .text unwind ranges")

    def unwind_at(self, rva):
        i = bisect_right(self.starts, rva) - 1
        if i >= 0 and rva < self.unwind[i][1]:
            return self.unwind[i]
        return None

    def read_rdata(self, address, length):
        start = address - self.base - self.rdata_rva
        if start < 0 or start + length > len(self.rdata):
            raise ValueError("program descriptor points outside backed .rdata")
        return self.rdata[start:start + length]


def fnv1a(data):
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def check_program(image, program, update_rva):
    # The pinned Win64 EngineDesc layout and Kiln game_program_contract wire format.
    def name_at(address, length):
        if not 0 < length <= 255:
            raise ValueError("invalid program name length")
        return image.read_rdata(address, length).decode("ascii")

    desc = image.read_rdata(image.base + int(program["descriptor_rva"], 16), 0x188)
    address, length, update = struct.unpack_from("<QQQ", desc)
    if name_at(address, length) != program["name"] or update != image.base + update_rva:
        raise ValueError("program name or update pointer differs")
    contract = []
    for field, offset in PROGRAM_LISTS.items():
        address, count = struct.unpack_from("<QQ", desc, offset)
        if count > 128:
            raise ValueError(f"unexpected {field} list size")
        items = image.read_rdata(address, count * 16) if count else b""
        names = [name_at(*item) for item in struct.iter_unpack("<QQ", items)]
        contract.append(f"{field}={','.join(names)}\n")
    for name, offset in (("sys_read_opt", 0xA8), ("sys_write_opt", 0xC0), ("sys_write_parallel", 0xC8)):
        value, = struct.unpack_from("<Q", desc, offset)
        contract.append(f"{name}={value:016x}\n")
    flags, interval = struct.unpack_from("<II", desc, 0x180)
    contract.append(f"flags={flags:08x}\ninterval={interval}\n")
    digest = fnv1a("".join(contract).encode("ascii"))
    if digest != int(program["contract"], 16):
        raise ValueError(f"program contract {digest:#010x}, expected {program['contract']}")
    return f"{digest:#010x}"


def pattern_regex(pattern):
    # Portable Kiln AOB syntax. A leading or interior wildcard is one byte.
    tokens = pattern.split()
    if not tokens or any(not re.fullmatch(r"\?\?|[0-9A-Fa-f]{2}", token) for token in tokens):
        raise ValueError(f"invalid Kiln scan pattern {pattern!r}")
    literal = b"".join(b"." if token == "??" else re.escape(bytes.fromhex(token)) for token in tokens)
    return re.compile(b"(?=" + literal + b")", re.DOTALL), len(tokens)


def check_edge(code, rva, edge):
    offset = int(edge["offset"], 16)
    opcode = bytes.fromhex(edge["opcode"])
    target = int(edge["target"], 16)
    if len(opcode) == 1 and (opcode[0] in (0xEB, 0xE8, 0xE9) or 0x70 <= opcode[0] <= 0x7F):
        width = 4 if opcode[0] in (0xE8, 0xE9) else 1
    elif len(opcode) == 2 and opcode[0] == 0x0F and 0x80 <= opcode[1] <= 0x8F:
        width = 4
    else:
        raise ValueError("unsupported relative branch opcode")
    displacement = offset + len(opcode)
    end = displacement + width
    if not 0 <= offset < end <= len(code) or code[offset:displacement] != opcode:
        return f"expected branch opcode at +{offset:#x}"
    actual = rva + end + int.from_bytes(code[displacement:end], "little", signed=True)
    if actual != target:
        return f"branch at +{offset:#x} targets {actual:#x}, expected {target:#x}"
    return None


def check_anchor(image, anchor):
    pattern, length = pattern_regex(anchor["pattern"])
    matches = pattern.finditer(image.text)
    first = next(matches, None)
    if first is None:
        return {"status": "missing"}
    if next(matches, None) is not None:
        return {"status": "ambiguous"}
    start = first.start()
    actual = image.text_rva + start
    result = {"rva": hex(actual)}
    if actual != int(anchor["rva"], 16):
        return {**result, "status": "wrong-rva"}
    if image.unwind_at(actual) != tuple(int(value, 16) for value in anchor["unwind"]):
        return {**result, "status": "wrong-unwind-range"}
    for edge in anchor.get("edges", []):
        error = check_edge(image.text[start:start + length], actual, edge)
        if error:
            return {**result, "status": "wrong-control-flow", "detail": error}
        if not image.text_rva <= int(edge["target"], 16) < image.text_rva + len(image.text):
            return {**result, "status": "target-outside-text"}
    if "game_program" in anchor:
        try:
            result["game_program_contract"] = check_program(image, anchor["game_program"], actual)
        except ValueError as error:
            return {**result, "status": "wrong-game-program", "detail": str(error)}
    return {**result, "status": "verified"}


def scan(image, profiles):
    hashes = [p["sha256"] for p in profiles]
    if not hashes or any(not re.fullmatch(r"[0-9a-f]{64}", value) for value in hashes):
        raise ValueError("compatibility catalog requires valid SHA-256 build entries")
    if len(hashes) != len(set(hashes)):
        raise ValueError("duplicate client build hash in compatibility catalog")
    feature_names = sorted({name for profile in profiles for name in profile["features"]})
    result = {
        "sha256": image.sha256,
        "pe_timestamp": hex(image.timestamp),
        "pe_size_of_image": hex(image.size),
        "runtime_activation": "disabled",
    }
    profile = next((p for p in profiles if p["sha256"] == image.sha256), None)
    if profile is None or (image.timestamp, image.size) != (
        int(profile["timestamp"], 16), int(profile["size_of_image"], 16)
    ):
        return {
            **result,
            "build_status": "unsupported",
            "features": {name: {"status": "unsupported-build"} for name in feature_names},
        }

    if not profile["features"] or not profile["anchors"]:
        raise ValueError("compatibility profile requires features and anchors")
    anchors = {name: check_anchor(image, anchor) for name, anchor in profile["anchors"].items()}
    features = {}
    for feature, required in profile["features"].items():
        if not required:
            raise ValueError(f"{feature} has no required anchors")
        failed = [name for name in required if anchors[name]["status"] != "verified"]
        features[feature] = {"status": "evidence-failed" if failed else "offline-verified", "failed_anchors": failed}
    return {
        **result,
        "build_status": "identified",
        "steam_app": profile["steam_app"],
        "steam_build": profile["steam_build"],
        "features": features,
        "anchors": anchors,
    }


def sigdb_fragment(profile):
    """Export resolver inputs only. The offline checks remain separate from Kiln resolution."""
    return {
        "format": 1,
        "side": "client",
        "symbols": {name: {"find": [{"pattern": anchor["pattern"]}]}
                    for name, anchor in profile["anchors"].items()},
        "features": {name: {"symbols": required} for name, required in profile["features"].items()},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("client", type=Path, help="path to enshrouded.exe")
    parser.add_argument("--sigdb", action="store_true", help="emit a Kiln sigdb fragment on a verified match")
    args = parser.parse_args()
    try:
        image = ClientImage(args.client.read_bytes())
        profiles = json.loads(CATALOG.read_text(encoding="utf-8"))
        result = scan(image, profiles)
    except (OSError, ValueError, struct.error, KeyError, TypeError) as error:
        print(f"compatibility scan failed: {error}", file=sys.stderr)
        return 2
    verified = result["build_status"] == "identified" and all(
        feature["status"] == "offline-verified" for feature in result["features"].values()
    )
    if args.sigdb and verified:
        profile = next(p for p in profiles if p["sha256"] == image.sha256)
        print(json.dumps(sigdb_fragment(profile), indent=2))
    else:
        print(json.dumps(result, indent=2), file=sys.stderr if args.sigdb else sys.stdout)
    return 0 if verified else 1


if __name__ == "__main__":
    sys.exit(main())
