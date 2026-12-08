#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
for name in core individual layout startup credits; do
    "${CXX:-g++}" -std=c++17 -O2 -Werror -Wall -Wextra -Wpedantic "tests/${name}_tests.cpp" -o "$tmp/$name"
    "$tmp/$name"
done
