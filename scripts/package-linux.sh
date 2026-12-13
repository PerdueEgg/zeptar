#!/usr/bin/env bash
# Builds the Linux release AppImage in a container (packaging/appimage/), so it runs on any desktop with glibc 2.35 or
# later.
#   scripts/package-linux.sh [VERSION]      -> dist/Zeptar-VERSION-x86_64.AppImage
# VERSION defaults to what scripts/version.sh says. docs/PACKAGING.md.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
version="${1:-$("$root/scripts/version.sh")}"
echo "$version" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "$version is not MAJOR.MINOR.PATCH" >&2; exit 1; }
engine="$(command -v podman || command -v docker)" || { echo "Needs podman or docker." >&2; exit 1; }
out="$root/out/appimage"
mkdir -p "$out" "$root/dist"
image=zeptar-appimage-builder
"$engine" build -t "$image" -f "$root/packaging/appimage/Containerfile" "$root/packaging/appimage"
# The repository and git's own directory at their real paths: a worktree's and the submodule's .git files name them
# that way.
common="$(git -C "$root" rev-parse --path-format=absolute --git-common-dir)"
"$engine" run --rm --security-opt label=disable \
  -v "$root:$root:ro" -v "$common:$common:ro" -v "$out:/out" \
  "$image" sh "$root/packaging/appimage/build.sh" "$root" "$version"
mv "$out/Zeptar-$version-x86_64.AppImage" "$root/dist/"
echo "dist/Zeptar-$version-x86_64.AppImage"
