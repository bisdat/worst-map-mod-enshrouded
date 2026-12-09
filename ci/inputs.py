"""Fetch immutable Kiln archives. Recheck cached bytes before extracting anything."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tarfile
import zipfile

KILN = "0.2.0-dev.32.31"
GAME = "27234833"
SOURCE = f"kiln-{KILN}-src.tar.gz"
RUNTIME = f"kiln-runtime-{KILN}.zip"
PINS = {
    SOURCE: "3eabdfb166229df8d61ab82fef51030182a44235709eb131e554e53d0f9aa880",
    RUNTIME: "985486a1835fd88a40932cb0ca09e27bda4811255a7737517ea5b22f75b3971c",
}


COMPAT_KILN = "0.2.0-dev.32.22"
COMPAT_PINS = {
    f"kiln-{COMPAT_KILN}-src.tar.gz": "34b499cf21baf980fa2816af168ccc59336a0e97e0438f1aab24b3a895122e10",
    f"kiln-runtime-{COMPAT_KILN}.zip": "c0b7c8dc243b8a5308de39bb01a361724f603cbfe486a628a55280ebf41f15b8",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def prepare(cache, output, source_only, version=KILN):
    pins = {KILN: PINS, COMPAT_KILN: COMPAT_PINS}[version]
    source = f"kiln-{version}-src.tar.gz"
    cache.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=False)
    for name in ([source] if source_only else pins):
        path = cache / name
        if not path.exists():
            url = f"https://github.com/frostdev-ops/kiln/releases/download/v{version}/{name}"
            subprocess.run(["curl", "-fLsS", "--retry", "3", "-o", str(path), url], check=True)
        require(digest(path) == pins[name], f"checksum mismatch: {name}")
        if name == source:
            with tarfile.open(path) as archive:
                prefix = f"kiln-{version}/native/"
                for member in archive:
                    if member.isfile() and member.name.startswith(prefix):
                        destination = output / member.name[len(prefix):]
                        require(destination.resolve().is_relative_to(output.resolve()), member.name)
                        destination.parent.mkdir(parents=True, exist_ok=True)
                        destination.write_bytes(archive.extractfile(member).read())
        else:
            with zipfile.ZipFile(path) as archive:
                (output / "kiln-greeneye.dll").write_bytes(archive.read("kiln/plugins/kiln-greeneye.dll"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("cache", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--source-only", action="store_true")
    parser.add_argument("--version", choices=(KILN, COMPAT_KILN), default=KILN)
    args = parser.parse_args()
    prepare(args.cache, args.output, args.source_only, args.version)
