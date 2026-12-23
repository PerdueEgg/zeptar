#!/bin/sh
# Builds the Windows package (scripts/package-windows.sh runs it), natively with llvm-mingw as CI's windows job does:
#   REPO     this repository
#   VERSION  MAJOR.MINOR.PATCH, built into the launcher (its updates) and the package's name
#   OUT      the build directory and the finished zip
# clang, cmake and ninja on PATH (llvm-mingw's clang); SDL3 is fetched by cmake/sdl3.cmake, Vulkan's headers and
# glslang by cmake/vulkan.cmake.
set -eu
repo=$1
version=$2
out=$3
build="$out/build"
name="Zeptar-$version-win-x64"
stage="$out/$name"

# The release: the game and the launcher at the test builds' optimisation, without debug info (-s). -static in the
# launcher (launcher/CMakeLists.txt): SDL3.dll is the one library beside the two programs.
cmake -S "$repo" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ -DST_REQUIRE_VULKAN=ON -DZEPTAR_VERSION="$version" -DCMAKE_EXE_LINKER_FLAGS=-s ${ST_PACKAGE_CMAKE_ARGS:-}
cmake --build "$build" --target zeptar zeptar_launcher

rm -rf "$stage"
mkdir -p "$stage"
cp "$build/zeptar.exe" "$build/zeptar-launcher.exe" "$build/SDL3.dll" "$stage/"
cp "$repo/docs/release/README.txt" "$stage/"
sdl_license="$(ls "$build"/_deps/SDL3-*/LICENSE.txt | head -1)"
sh "$repo/packaging/licenses.sh" "$repo" "$sdl_license" "$stage/licenses"
sh "$repo/packaging/mods.sh" "$build" "$stage" "$stage/licenses"

# Nothing but SDL3.dll and Windows' own libraries may be needed.
for program in zeptar.exe zeptar-launcher.exe; do
  if llvm-objdump -p "$stage/$program" | grep 'DLL Name' | grep -viE 'SDL3\.dll|KERNEL32|USER32|SHELL32|ADVAPI32|GDI32|OLE32|WINMM|IMM32|VERSION|SETUPAPI|OLEAUT32|api-ms-win-'; then
    echo "$program links a library the package does not carry" >&2
    exit 1
  fi
done
# (the version the launcher was built for: the update compares it with GitHub's latest)
got="$("$stage/zeptar-launcher.exe" --version | tr -d '\r')"
[ "$got" = "Zeptar launcher $version" ] || { echo "the launcher says '$got', not 'Zeptar launcher $version'" >&2; exit 1; }
(cd "$out" && rm -f "$name.zip" && cmake -E tar cf "$name.zip" --format=zip "$name")
echo "Created $out/$name.zip"
