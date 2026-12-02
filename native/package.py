"""Package a checked Windows DLL from a Kiln CMake staging folder."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

HERE = Path(__file__).resolve().parent


def check_pe(report):
    names = re.findall(r"^  Name: (.+)$", report, re.MULTILINE)
    if ("Format: COFF-x86-64" not in report or "AddressSize: 64bit" not in report
            or names != ["KERNEL32.dll", "kiln_native_init"] or "DelayImport {" in report):
        raise ValueError("unexpected DLL architecture, dependency or export")


def package(stage, output):
    manifest = (stage / "native.json").read_bytes()
    if manifest != (HERE / "native.json").read_bytes():
        raise ValueError("staged manifest differs from build input")
    mod = json.loads(manifest)
    baseline = json.loads((HERE / "baseline.json").read_bytes())
    if (mod["side"], mod["clients"], mod["kiln"], mod["dlls"]) != (
            "client", "none", "=" + baseline["version"], ["WorstMap.dll"]):
        raise ValueError("expected a client-only, pinned, single-DLL manifest")
    dll = stage / "WorstMap.dll"
    check_pe(subprocess.check_output(
        ["llvm-readobj", "--coff-imports", "--coff-exports", str(dll)], text=True))
    files = {"WorstMap.dll": dll.read_bytes(), "native.json": manifest,
             "baseline.json": (HERE / "baseline.json").read_bytes(),
             "LICENSE": (HERE.parent / "LICENSE").read_bytes(),
             "INSTALL.txt": (HERE / "INSTALL.txt").read_bytes()}
    output.mkdir(parents=True, exist_ok=True)
    archive = output / f"{mod['id']}-{mod['version']}.zip"
    with zipfile.ZipFile(archive, "w") as z:
        for name, content in files.items():
            z.writestr(zipfile.ZipInfo(name), content, compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(archive) as z:
        if z.namelist() != list(files) or any(z.read(n) != data for n, data in files.items()):
            raise ValueError("ZIP contents failed readback")
    for name, content in files.items():
        (output / name).write_bytes(content)
    with (output / "SHA256SUMS").open("w") as sums:
        for name in [archive.name, *files]:
            digest = hashlib.sha256((output / name).read_bytes()).hexdigest()
            sums.write(f"{digest}  {name}\n")
    return archive


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    print(package(args.stage, args.output))
