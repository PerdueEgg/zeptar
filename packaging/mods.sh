#!/bin/sh
# packaging/mods.sh BUILD PROGRAMS LICENSES: what mods' scripts need, from the build folder to beside the program (both
# packages): verdot/ and libverdot, with its licence to LICENSES. Without libverdot (docs/BUILDING.md) a package still
# plays, and mods with scripts say in the log that it is missing.
set -eu
build=$1
programs=$2
licenses=$3
cp -r "$build/verdot" "$programs/"
found=
for library in libverdot.so libverdot.dll libc++.dll libunwind.dll; do
  if [ -f "$build/$library" ]; then
    cp "$build/$library" "$programs/"
    found=1
  fi
done
if [ -z "$found" ]; then
  echo "WARNING: libverdot was not built: mods' scripts will not run in this package" >&2
  exit 0
fi
mv "$programs/verdot/GODOT_LICENSE.txt" "$licenses/Godot.txt"
