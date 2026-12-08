"""Build the load-fix release and its qualification tools with LLVM's MSVC driver."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def build(native, out, xwin):
    out.mkdir(parents=True, exist_ok=False)
    includes = []
    libraries = []
    if xwin:
        for folder in ("crt/include", "sdk/include/um", "sdk/include/ucrt", "sdk/include/shared"):
            includes.extend(["-imsvc", str(xwin / folder)])
        for folder in ("crt/lib/x86_64", "sdk/lib/um/x86_64", "sdk/lib/ucrt/x86_64"):
            libraries.append("/libpath:" + str(xwin / folder))
    hook = native / "third_party/safetyhook"
    common = ["clang-cl", "--target=x86_64-pc-windows-msvc", "/MT", "/O1", "/Gy", "/Gw",
              "/EHsc", "/utf-8", *includes, "-I", str(native / "core/abi")]

    def compile_file(source, obj, *flags):
        subprocess.run([*common, *flags, "/c", str(source), "/Fo" + obj + ".obj"], cwd=out, check=True)

    def link(name, objects, *flags):
        subprocess.run(["lld-link", "/out:" + name, *flags, *libraries,
                        *(o + ".obj" for o in objects), "user32.lib", "psapi.lib", "kernel32.lib"],
                       cwd=out, check=True)

    release = ["@" + str(ROOT / "ci/release.rsp"), "-I", str(ROOT / "src")]
    sources = ["main", "scan", "layout_table", "lang", "map_key_panel"]
    for name in sources:
        compile_file(ROOT / f"src/{name}.cpp", name, *release)
    link("unlock-map-markers.dll", sources, "/dll")
    compile_file(ROOT / "tests/test_experimental_activation.cpp", "fixture", *release)
    link("tested-activation.dll", ["fixture", "scan", "layout_table", "lang"], "/dll")
    compile_file(ROOT / "tests/test_player_markers.cpp", "player", *release)
    link("player.exe", ["player"])

    compile_file(ROOT / "tests/test_ui_scopes.cpp", "scopes", *release)
    link("scopes.exe", ["scopes", "main", "scan", "layout_table", "lang"])

    host = ["/DZYDIS_STATIC_BUILD", "/DZYCORE_STATIC_BUILD", "-I", str(hook),
            "-I", str(native / "third_party"), "-I", str(native / "plugins/greeneye/include")]
    compile_file(hook / "safetyhook.cpp", "safety", "/std:c++latest", *host)
    compile_file(hook / "Zydis.c", "zydis", *host)
    clean = out / "windows-clean.h"
    clean.write_text("#include <windows.h>\n#include <psapi.h>\n#undef small\n#undef min\n#undef max\n")
    compile_file(native / "plugins/compat/tests/compathost.cpp", "host", "/std:c++latest",
                 "/FI" + str(clean), *host)
    link("enshrouded.exe", ["host", "safety", "zydis"], "/entry:wmainCRTStartup",
         "/subsystem:console", "advapi32.lib", "shell32.lib")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("native", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--xwin", type=Path)
    a = p.parse_args()
    build(a.native.resolve(), a.output.resolve(), a.xwin)
