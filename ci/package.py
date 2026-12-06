"""Reproduce the gameplay-tested archive layout from reviewed source and a release DLL."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import zipfile

from inputs import GAME, KILN, PINS, digest, require

ROOT = Path(__file__).resolve().parents[1]
REPO = "bisdat/worst-map-mod-enshrouded"
PREFIX = "unlock-map-markers/"
DLL = "unlock-map-markers.dll"
VERSION = r"[0-9]+\.[0-9]+\.[0-9]+-kiln\.[0-9]+"
# Sorted pathname/content inventory of all 1,275 data members of the approved kiln.1 ZIP.
ASSETS = "a9ce14ced94b3075a367171569e4c4f4a32f09ff7380623bba8283d69d3a266a"


def manifest_version(raw):
    m = json.loads(raw)
    require([m[k] for k in ("id", "dll", "side", "api")] ==
            [PREFIX[:-1], DLL, "client", 2], "unexpected mod manifest")
    require(re.fullmatch(VERSION, m["version"]), "unexpected version")
    return m["version"]


def make(dll, out):
    version = manifest_version((ROOT / "mod.json").read_bytes())
    files = {name: ROOT / name for name in ("mod.json", "LICENSE", "KILN-RELEASE.md")}
    files[DLL] = dll
    inventory = []
    for path in (ROOT / "data").rglob("*"):
        if path.is_dir():
            continue
        name = path.relative_to(ROOT / "data").as_posix()
        require(not path.is_symlink() and name not in files and
                path.suffix in {".bin", ".txt", ".jpg", ".png"}, name)
        inventory.append((name, digest(path)))
        files[name] = path
    listing = "".join(f"{sha}  {name}\n" for name, sha in sorted(inventory))
    require(hashlib.sha256(listing.encode()).hexdigest() == ASSETS, "release asset inventory changed")
    out.mkdir(parents=True, exist_ok=False)
    bundle = out / f"Worst-Map-v{version}.zip"
    with zipfile.ZipFile(bundle, "x") as archive:
        for name, path in sorted(files.items()):
            entry = zipfile.ZipInfo(PREFIX + name)
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(bundle) as archive:
        require(archive.testzip() is None and archive.namelist() == sorted(PREFIX+n for n in files),
                "archive layout or CRC")
        for name, path in files.items():
            require(archive.read(PREFIX+name) == path.read_bytes(), name)
    sha = digest(bundle)
    (out / (bundle.name + ".sha256")).write_bytes(f"{sha}  {bundle.name}\n".encode())
    hosted = os.environ.get("GITHUB_ACTIONS") == "true"
    commit = (os.environ["GITHUB_SHA"] if hosted else
              subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip())
    provenance = dict(repository=REPO, workflow=".github/workflows/candidate.yml" if hosted else None,
                      source_commit=commit, run_id=os.environ["GITHUB_RUN_ID"] if hosted else None,
                      run_attempt=os.environ["GITHUB_RUN_ATTEMPT"] if hosted else None, version=version, zip_sha256=sha,
                      game=GAME, kiln=KILN, inputs=PINS, toolchain={})
    for tool in ("clang-cl", "lld-link"):
        provenance["toolchain"][tool] = subprocess.check_output([tool, "--version"], text=True).strip()
    for key in ("ImageOS", "ImageVersion", "VCToolsVersion", "WindowsSDKVersion"):
        if key in os.environ:
            provenance["toolchain"][key] = os.environ[key]
    (out / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf8")
    print(bundle, sha)


if __name__ == "__main__":
    make(Path(sys.argv[1]), Path(sys.argv[2]))
