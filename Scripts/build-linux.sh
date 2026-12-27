#!/usr/bin/env bash
#
# Configures and builds LeMaster on Linux.
#
#   ./Scripts/build-linux.sh              # release build (VST3 + Standalone + tests)
#   ./Scripts/build-linux.sh linux-ninja  # same, explicit preset
#   ./Scripts/build-linux.sh linux-lv2    # release build adding LV2
#
set -euo pipefail

preset="${1:-linux-ninja}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

if [[ -z "${JUCE_DIR:-}" && -d "$HOME/JUCE" ]]; then
    export JUCE_DIR="$HOME/JUCE"
fi

echo "==> Configuring preset '$preset' (JUCE_DIR=${JUCE_DIR:-FetchContent})"
cmake --preset "$preset"

echo "==> Building"
cmake --build --preset "$preset" --parallel

echo "==> Running tests"
if [[ "$preset" == "linux-ninja" ]]; then
    ctest --preset "$preset" --output-on-failure
else
    ctest --test-dir "build/$preset" --output-on-failure
fi

binaryDir="build/$preset"
if [[ "$preset" == "linux-lv2" ]]; then
    binaryDir="build/linux-lv2"
fi

echo "==> Done. Artefacts live in $binaryDir/LeMaster_artefacts/Release/"
