#!/bin/bash
# Removes only what the Ruby Lift installer put on this Mac.
items=("/Library/Audio/Plug-Ins/Components/Ruby Lift Mix.component" "/Library/Audio/Plug-Ins/VST3/Ruby Lift Mix.vst3" "/Applications/Ruby Lift Mix.app" "/Library/Audio/Plug-Ins/Components/Ruby Lift Master.component" "/Library/Audio/Plug-Ins/VST3/Ruby Lift Master.vst3" "/Applications/Ruby Lift Master.app")
echo "This removes Ruby Lift from your Mac:"; for i in "${items[@]}"; do [ -e "$i" ] && echo "  $i"; done
if [ "${1:-}" != "--yes" ]; then read -r -p "Type y to continue: " a; [ "$a" = "y" ] || { echo "Nothing was removed."; exit 0; }; fi
echo "macOS may ask for your password."
for i in "${items[@]}"; do if [ -e "$i" ]; then sudo rm -rf "$i"; fi; done
for p in mix-au mix-vst3 mix-app master-au master-vst3 master-app; do sudo pkgutil --forget "com.vermillyons.rubylift.pkg.$p" >/dev/null 2>&1; done
left=0; for i in "${items[@]}"; do [ -e "$i" ] && { echo "Could not remove $i"; left=1; }; done
[ $left = 0 ] && echo "Done. Ruby Lift is removed. Presets you saved are still in Library/Audio/Presets/Vermillyons."; exit $left
