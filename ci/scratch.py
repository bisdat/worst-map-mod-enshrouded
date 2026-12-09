"""Run the ZIP's DLL and a separate fault-injecting activation fixture in fresh scratch hosts."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile

from inputs import require
from package import PREFIX, DLL


def run(args):
    with tempfile.TemporaryDirectory() as temporary:
        base = Path(temporary)
        env = os.environ.copy()
        env.pop("WORST_MAP_TEARDOWN_EXPERIMENT", None)
        runner = [str(args.proton), "run"] if args.proton else []
        subprocess.run([*runner, str(args.build / "player.exe")], check=True, env=env, timeout=120)
        with zipfile.ZipFile(args.zip) as archive:
            (base / "detail").mkdir()
            for name in ("halls.bin", "detail/d0_f0_l0_a0.bin"):
                (base / name).write_bytes(archive.read(PREFIX + name))
        subprocess.run([*runner, str(args.build / "scopes.exe"), "--dungeon-minimap"],
                       check=True, env=env, cwd=base, timeout=120)
        subprocess.run([*runner, str(args.build / "scopes.exe")], check=True, env=env, cwd=base, timeout=120)
        for ordering in ([], ["--scene-first"], ["--registry-first"], ["--scene-first", "--registry-first"]):
            subprocess.run([*runner, str(args.build / "scopes.exe"), "--complete", *ordering],
                           check=True, env=env, cwd=base, timeout=120)
        cases = {"archive": ["running Kiln 0.0.0-compathost", "Unsupported executable PE metadata", "0 of 1 Greeneye mod(s) started",
                             "read_original=ok live_patched=no"],
                 "retire": ["fixture callback changed=4 owned=4 writes=4 queued=0",
                            "fixture prepare changed=0 owned=0 writes=8 queued=0"],
                 "fail-site-2": ["fixture callback changed=0 owned=0 writes=3 queued=1"],
                 "fail-flush": ["fixture callback changed=0 owned=0 writes=4 queued=1"],
                 "fail-panel": ["panel staging failed", "fixture stage changed=0 owned=0 writes=0 queued=1"],
                 "fail-late": ["GreeneyeModHot faulted", "fixture stage changed=0 owned=0 writes=0 queued=1"],
                 "reject-replacement": ["generation 2 GreeneyeModHot faulted; generation 1 stays active",
                                        "fixture old-after-rejection changed=4 owned=4 writes=12 queued=0",
                                        "fixture prepare changed=0 owned=0 writes=16 queued=0"],
                 "mismatch": ["Unsupported executable"],
                 "foreign": ["fixture foreign changed=1 owned=0 writes=7 queued=0"]}
        if args.full_panel:
            cases["full-panel"] = [*cases["retire"], "all 28 functions found", "35 features, 0 off", "MapKeyPanel: hooks installed"]
        for mode, messages in cases.items():
            d = base / mode
            (d / "kiln").mkdir(parents=True)
            mods = d / "greeneye"
            mods.mkdir()
            exe = Path(shutil.copy(args.build / "enshrouded.exe", d))
            shutil.copy(args.native / "kiln-greeneye.dll", d)
            if mode == "archive":
                with zipfile.ZipFile(args.zip) as archive:
                    archive.extractall(mods)
                headers = subprocess.check_output(["llvm-readobj", "--file-headers", "--coff-exports",
                                                  str(mods / PREFIX / DLL)], text=True)
                for value in ("IMAGE_FILE_MACHINE_AMD64", "IMAGE_FILE_DLL", "Name: GreeneyeModStart",
                              "Name: GreeneyeModHot"):
                    require(value in headers, value)
                require(re.search(r"AddressOfEntryPoint: 0x[1-9A-Fa-f]", headers), "missing PE entry")
            else:
                mod = mods / "wm"
                mod.mkdir()
                shutil.copy(args.build / "tested-activation.dll", mod)
                (mod / "mod.json").write_text(json.dumps(dict(id="wm", name="Worst Map fixture",
                    version="1", dll="tested-activation.dll", api=2, side="client")))
                (d / mode).touch()
                if mode == "reject-replacement":
                    (mods / "hotreload.enable").touch()
            subprocess.run([*runner, str(exe), "kiln-greeneye.dll", "150"], env=env, cwd=d,
                           check=True, timeout=120)
            log = (d / "kiln/logs/kiln.log").read_text(errors="replace")
            for message in [*messages, "[host] RESULT done"]:
                require(message in log, f"{mode}: missing {message}\n{log}")
            if mode in ("fail-panel", "fail-late", "mismatch"):
                require("fixture callback" not in log, mode)
            if mode != "archive":
                data = (d / "markers.bin").read_bytes()
                require(len(data) == 0xd50000, mode)
                for i, (rva, size) in enumerate([(0x31998d, 6), (0x319fb9, 58), (0xd4be65, 3), (0xd4be52, 2)]):
                    expected = data[128*i:128*i+size]
                    if mode == "foreign" and i == 2:
                        expected = bytes([0x91, 0x90, 0x90])
                    require(data[rva:rva+size] == expected, f"{mode}: marker {i}")
            print("PASS", mode, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    for name in ("native", "build", "zip"):
        p.add_argument(name, type=lambda s: Path(s).resolve())
    p.add_argument("--proton", type=Path)
    p.add_argument("--full-panel", action="store_true", help="local only: requires WM_FIXTURE_CLIENT")
    run(p.parse_args())
