#!/usr/bin/env bash
# Read-only qualification against a separately installed client inside kiln-build.
set -eu
game=$(realpath "${1:?supply the installed game directory}")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
python3 tests/qualify_client.py "$game/enshrouded.exe"
python3 tests/test_client_world_layout.py "$game/enshrouded.exe"
python3 tests/test_render_signatures.py "$game/enshrouded.exe"
g++ -std=c++20 -O1 tests/test_patches.cpp -o "$out/patches"
"$out/patches" "$game/enshrouded.exe"
g++ -std=c++20 -O1 tests/test_catalogue_textures.cpp -o "$out/textures"
"$out/textures" "$game/enshrouded.kfc"
