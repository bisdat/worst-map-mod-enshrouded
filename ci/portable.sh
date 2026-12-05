#!/usr/bin/env bash
set -eu
abi=$(realpath "$1/core/abi")
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for suite in kiln_frame_clock preflight hd_pool patch_ownership explored_pins filter_notice; do
    g++ -std=c++20 -O1 -Wall -I "$abi" "tests/test_$suite.cpp" -o "$out/$suite"
    "$out/$suite"
done
python3 tests/test_feature_isolation.py
python3 -m unittest discover -s ci -p 'test_*.py' -v
