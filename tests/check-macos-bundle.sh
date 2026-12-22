#!/bin/bash
# The launcher reads the Mach-O minimum. macOS also reads Info.plist.
set -euo pipefail
contents="$1/Contents"
binary="$contents/MacOS/Polyhedra"
arch=$(lipo -archs "$binary")
minimum=$(xcrun vtool -show-build "$binary" | awk '$1 == "minos" { print $2 }')
plist=$(plutil -extract LSMinimumSystemVersion raw "$contents/Info.plist")
if [[ "$arch" != arm64 || "$minimum" != 14.0 || "$plist" != 14.0 ]]; then
  echo "Expected arm64 macOS 14.0, got $arch, Mach-O $minimum, Info.plist $plist" >&2
  exit 1
fi
codesign --verify --strict "$1"
