#!/bin/sh
# Builds the AppImage inside the builder image (scripts/package-linux.sh runs it):
#   REPO     this repository, read-only, at its own path (git finds a worktree's repository by absolute path)
#   VERSION  MAJOR.MINOR.PATCH
#   /out     the build directory and the finished AppImage
set -eu
repo=$1
version=$2
build=/out/build
appdir=/out/AppDir
name="Zeptar-$version-x86_64.AppImage"

# The release: the test builds' optimisation without debug info; the C++ runtime and SDL3 linked in, so the programs
# need only glibc and the libraries every desktop has.
cmake -S "$repo" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DST_REQUIRE_VULKAN=ON -DCMAKE_PREFIX_PATH=/opt/deps \
  -DZEPTAR_VERSION="$version" -DCMAKE_EXE_LINKER_FLAGS="-s -static-libstdc++ -static-libgcc -fuse-ld=lld-21"
cmake --build "$build" --target zeptar zeptar_launcher

rm -rf "$appdir"
mkdir -p "$appdir/usr/bin" "$appdir/usr/share/doc/zeptar"
cp "$build/zeptar" "$build/zeptar-launcher" "$appdir/usr/bin/"
cp "$repo/packaging/appimage/AppRun" "$appdir/AppRun"
chmod +x "$appdir/AppRun"
{ cat "$repo/packaging/appimage/zeptar.desktop"; echo "X-AppImage-Version=$version"; } > "$appdir/zeptar.desktop"
cp "$repo/packaging/appimage/zeptar.svg" "$appdir/"
doc="$appdir/usr/share/doc/zeptar"
cp "$repo/docs/release/README.txt" "$doc/"
sdl_license="$(ls "$build"/_deps/sdl3-src/LICENSE.txt | head -1)"
sh "$repo/packaging/licenses.sh" "$repo" "$sdl_license" "$doc/licenses"
sh "$repo/packaging/mods.sh" "$build" "$appdir/usr/bin" "$doc/licenses"

# Nothing from the build image but glibc and the system's own libraries may be needed.
for program in zeptar zeptar-launcher; do
  if LD_LIBRARY_PATH= ldd "$appdir/usr/bin/$program" | grep -E 'not found|/opt/deps|libstdc\+\+|libgcc_s|libSDL3'; then
    echo "$program links a library the AppImage does not carry" >&2
    exit 1
  fi
done
got="$("$appdir/usr/bin/zeptar-launcher" --version)"
[ "$got" = "Zeptar launcher $version" ] || { echo "the launcher says '$got', not 'Zeptar launcher $version'" >&2; exit 1; }

appimagetool --no-appstream --runtime-file /opt/appimage-runtime "$appdir" "/out/$name"
echo "Created $name"
