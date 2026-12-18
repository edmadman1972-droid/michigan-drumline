#!/bin/bash
# Builds Michigan Drumline and installs it on this Mac.
set -e
cd "$(dirname "$0")"

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is missing. Install it with:  brew install cmake"
    exit 1
fi

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j "$(sysctl -n hw.ncpu)"

# Make Logic and GarageBand notice the new AU version
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo ""
echo "Done! Installed to:"
echo "  VST3: ~/Library/Audio/Plug-Ins/VST3/Michigan Drumline.vst3"
echo "  AU:   ~/Library/Audio/Plug-Ins/Components/Michigan Drumline.component"
echo "Restart your DAW and rescan plugins."
