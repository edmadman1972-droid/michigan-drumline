#!/bin/bash
# Installs Michigan Drumline (VST3 + AU) for this Mac user. Double-click to run.
cd "$(dirname "$0")"
VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3_DIR" "$AU_DIR"

rm -rf "$VST3_DIR/Michigan Drumline.vst3" "$AU_DIR/Michigan Drumline.component"
cp -R "Michigan Drumline.vst3" "$VST3_DIR/"
cp -R "Michigan Drumline.component" "$AU_DIR/"

# Downloaded files are blocked by macOS until this flag is removed
xattr -dr com.apple.quarantine "$VST3_DIR/Michigan Drumline.vst3" 2>/dev/null
xattr -dr com.apple.quarantine "$AU_DIR/Michigan Drumline.component" 2>/dev/null
xattr -dr com.apple.quarantine "Michigan Drumline.app" 2>/dev/null

# Make Logic / GarageBand pick up the new AU
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo ""
echo "Michigan Drumline is installed."
echo "Restart your DAW and rescan plugins (look under Outcold Records)."
