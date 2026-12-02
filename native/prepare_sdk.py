"""Verify official release assets and extract a fresh, isolated baseline."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import zipfile


def prepare(assets, destination):
    pin = json.loads(Path(__file__).with_name("baseline.json").read_bytes())
    identity = {key: pin[key] for key in ("schema", "version", "release_target", "official_assets_sha256")}
    canonical = json.dumps(identity, sort_keys=True, separators=(",", ":")).encode()
    if hashlib.sha256(canonical).hexdigest() != pin["sdk_fingerprint"]:
        raise ValueError("SDK identity disagrees with pinned fingerprint")
    sums = {}
    for line in (assets / "SHA256SUMS").read_text(encoding="utf-8-sig").splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"([0-9a-fA-F]{64}) [ *](\S+)", line)
        if not match or match[2] in sums:
            raise ValueError("malformed or duplicate release checksum")
        sums[match[2]] = match[1].lower()
    version = pin["version"]
    packages = pin["official_assets_sha256"]
    runtime = f"kiln-runtime-{version}.zip"
    for name, expected in {**packages, runtime: pin["runtime_sha256"]}.items():
        with (assets / name).open("rb") as stream:
            if sums.get(name) != expected or hashlib.file_digest(stream, "sha256").hexdigest() != expected:
                raise ValueError(f"release asset fingerprint differs for {name}")
    destination.mkdir(parents=True, exist_ok=False)
    for package in ("Kiln.Sdk", "Kiln.Api"):
        with zipfile.ZipFile(assets / f"{package}.{version}.nupkg") as archive:
            archive.extractall(destination / "packages" / package.lower() / version)
    with zipfile.ZipFile(assets / runtime) as archive:
        archive.extractall(destination / "runtime")
    metadata = json.loads((destination / "runtime/kiln-runtime.json").read_bytes())
    if (metadata["version"], metadata["api"], metadata["abi"]) != (pin["runtime"], pin["mod_api"], pin["native_abi"]):
        raise ValueError("runtime identity differs")
    print(pin["sdk_fingerprint"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("assets", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    prepare(args.assets, args.destination)
