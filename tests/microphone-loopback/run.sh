#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
export PYTHONOPTIMIZE=0
scratch=$(mktemp -d)
trap 'python3 -c "import shutil,sys; shutil.rmtree(sys.argv[1])" "$scratch"' EXIT
cd "$(dirname "$0")"
cp CMakeLists.txt *.py *.cpp "$scratch/"
cd "$scratch"
python3 probes.py "$root"
cmake -S . -B test-build "-DROOT=$root"
cmake --build test-build -j 3
python3 exercise.py
python3 reboot.py
python3 persisted.py
python3 asymmetric.py
python3 churn.py
python3 extra.py
