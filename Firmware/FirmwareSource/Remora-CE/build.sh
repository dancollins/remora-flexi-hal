#!/usr/bin/env bash
# Build the Remora FlexiHAL firmware with Mbed CE.
# Usage: ./build.sh [extra cmake -D options], e.g. ./build.sh -DREMORA_OPT=-O2
# Output: out/firmware.bin, out/firmware.hex, out/firmware.elf, out/SHA256SUMS
set -euo pipefail
cd "$(dirname "$0")"

# Mbed CE is a submodule; its own submodules are fetched by its CMake as needed.
if [ ! -f mbed-os/CMakeLists.txt ]; then
    git submodule update --init --depth 1 mbed-os
fi

# A build dir or Mbed CE's Python venv (mbed-os/venv) made somewhere else -- e.g.
# natively, then in the container where the repo is at /work -- can't be reused.
if [ -f build/CMakeCache.txt ] && ! grep -qx "CMAKE_HOME_DIRECTORY:INTERNAL=$(pwd)" build/CMakeCache.txt; then
    echo "build/ was configured from another path; starting it fresh"
    rm -rf build
fi
if [ -d mbed-os/venv ] && ! mbed-os/venv/bin/python -c "" 2>/dev/null; then
    echo "mbed-os/venv was made on another system; recreating it"
    rm -rf mbed-os/venv
fi

# Forget options from earlier runs, so each build gets only the defaults plus
# what is passed on this command line (-U runs before the -D options in "$@").
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -UREMORA_OPT -UFLEXIHAL_UF2 -USTEP_LEN_TICKS -USTEP_SPACE_TICKS "$@"
cmake --build build

mkdir -p out
cp build/firmware.bin build/firmware.hex build/firmware.elf out/
(cd out && sha256sum firmware.bin firmware.hex firmware.elf > SHA256SUMS)
echo
echo "Built: $(pwd)/out/firmware.bin ($(stat -c %s out/firmware.bin) bytes)"
cat out/SHA256SUMS
