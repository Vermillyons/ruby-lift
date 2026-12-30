#!/bin/bash
# Makes "Ruby Lift Installer.pkg" from a finished build. Usage: Installer/build-pkg.sh <build folder> <output folder>
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; art="$1"; mkdir -p "$2"; out="$(cd "$2" && pwd)"
name="Ruby Lift"; id="com.vermillyons.rubylift"; version="$(sed -nE 's/^project\(RubyLift VERSION ([0-9.]+).*/\1/p' "$here/../CMakeLists.txt")"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

part() { # key, built bundle, install folder
  local root="$work/root-$1"; mkdir -p "$root$3"; ditto "$2" "$root$3/$(basename "$2")"
  # A local (ad-hoc) signature: needed to run on Apple silicon. It is not an Apple Developer ID signature.
  codesign --force --deep --sign "${SIGN_APP:--}" "$root$3/$(basename "$2")"
  codesign --verify --deep --strict "$root$3/$(basename "$2")"
  pkgbuild --analyze --root "$root" "$work/$1.plist"
  # Always install to the fixed folder, never over a copy found elsewhere.
  for i in $(seq 0 9); do /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$work/$1.plist" 2>/dev/null || break; done
  pkgbuild --root "$root" --component-plist "$work/$1.plist" --identifier "$id.pkg.$1" --version "$version" --install-location / --ownership recommended "$work/$1.pkg"
}
for e in Mix Master; do
  k="$(echo $e | tr A-Z a-z)"; f="$art/RubyLift${e}_artefacts/Release"
  part "$k-au"   "$f/AU/$name $e.component"   "/Library/Audio/Plug-Ins/Components"
  part "$k-vst3" "$f/VST3/$name $e.vst3"      "/Library/Audio/Plug-Ins/VST3"
  part "$k-app"  "$f/Standalone/$name $e.app" "/Applications"
done

sed "s/@VERSION@/$version/g" "$here/distribution.xml" > "$work/distribution.xml"
sign=(); [ -n "${SIGN_PKG:-}" ] && sign=(--sign "$SIGN_PKG")
productbuild --distribution "$work/distribution.xml" --package-path "$work" --resources "$here/resources" ${sign[@]+"${sign[@]}"} "$out/$name Installer.pkg"
cp "$here/Uninstall Ruby Lift.command" "$out/"; chmod +x "$out/Uninstall Ruby Lift.command"
