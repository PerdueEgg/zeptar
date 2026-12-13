#!/bin/sh
# packaging/licenses.sh REPO SDL3_LICENSE DEST: the licences of what a package carries, into DEST (both packages)
set -eu
repo=$1
sdl=$2
dest=$3
mkdir -p "$dest"
# (the port's own licence once the repository has one: docs/WRAPUP.md, "LICENSE")
if [ -f "$repo/LICENSE" ]; then cp "$repo/LICENSE" "$dest/Zeptar.txt"; fi
cp "$repo/decomp/LICENSE" "$dest/shadow-tower-decomp.txt"
cp "$sdl" "$dest/SDL3.txt"
cp "$repo/third_party/rmlui/LICENSE.txt" "$dest/RmlUi.txt"
cp "$repo/third_party/freetype/FTL.TXT" "$dest/FreeType.txt"
cp "$repo/third_party/imgui/LICENSE.txt" "$dest/DearImGui.txt"
cp "$repo/third_party/cabin/OFL.txt" "$dest/Cabin-OFL.txt"
cp "$repo/third_party/cjson/LICENSE" "$dest/cJSON.txt"
cp "$repo/third_party/monocypher/LICENCE.md" "$dest/Monocypher.txt"
