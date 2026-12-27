#!/usr/bin/env bash
#
# Configures and builds LeMaster on macOS (VST3, AU and Standalone).
#
#   ./Scripts/build-macos.sh                    # universal release build (Xcode)
#   ./Scripts/build-macos.sh macos-ninja        # Apple Silicon release build
#   ./Scripts/build-macos.sh macos-universal    # universal release build (Xcode)
#
set -euo pipefail

preset="${1:-macos-universal}"
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

if [[ -z "${JUCE_DIR:-}" && -d "$HOME/JUCE" ]]; then
    export JUCE_DIR="$HOME/JUCE"
fi

echo "==> Configuring preset '$preset' (JUCE_DIR=${JUCE_DIR:-FetchContent})"
cmake --preset "$preset"

echo "==> Building"
if [[ "$preset" == "macos-universal" ]]; then
    cmake --build --preset "$preset" --config Release --parallel
else
    cmake --build --preset "$preset" --parallel
fi

if [[ "$preset" == "macos-ninja" || "$preset" == "macos-universal" ]]; then
    echo "==> Running tests"
    ctest --preset "$preset" --output-on-failure
fi

echo "==> Done. Artefacts live in build/$preset/LeMaster_artefacts/"
