#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for source in test_*.cpp; do
  target="$out/${source%.cpp}"
  echo "Testing $source"
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I.. -I../core -Ipi_stubs "$source" -o "$target"
  "$target"
done
PYTHONDONTWRITEBYTECODE=1 python3 test_prepare.py
PYTHONDONTWRITEBYTECODE=1 python3 test_pi_build.py

PYTHONDONTWRITEBYTECODE=1 python3 test_pi_csv_export.py

PYTHONDONTWRITEBYTECODE=1 python3 test_pi_web_csv.py
