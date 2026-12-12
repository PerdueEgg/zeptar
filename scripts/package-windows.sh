#!/usr/bin/env bash
# Builds the Windows release on Windows (Git Bash, llvm-mingw's clang on PATH, as CI's windows job sets up):
#   scripts/package-windows.sh [VERSION]    -> dist/Zeptar-VERSION-win-x64.zip
# The installer is made from the zip by packaging/windows/make-installer.ps1. docs/PACKAGING.md.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
version="${1:-$("$root/scripts/version.sh")}"
echo "$version" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+$' || { echo "$version is not MAJOR.MINOR.PATCH" >&2; exit 1; }
out="$root/out/windows-package"
mkdir -p "$out" "$root/dist"
sh "$root/packaging/windows/build.sh" "$root" "$version" "$out"
mv "$out/Zeptar-$version-win-x64.zip" "$root/dist/"
echo "dist/Zeptar-$version-win-x64.zip"
