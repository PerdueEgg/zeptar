#!/bin/sh
# Prints the version a release build calls itself (docs/PACKAGING.md). The tag is the version: ZEPTAR_VERSION when set
# (release.yml hands it the tag it was pushed for), else the newest vMAJOR.MINOR.PATCH tag HEAD contains, else 0.0.0.
root="$(cd "$(dirname "$0")/.." && pwd)"
if [ -n "${ZEPTAR_VERSION:-}" ]; then
    echo "$ZEPTAR_VERSION"
    exit 0
fi
tag="$(git -C "$root" describe --tags --abbrev=0 --match 'v[0-9]*.[0-9]*.[0-9]*' --exclude '*-*' 2>/dev/null)"
if [ -n "$tag" ]; then
    echo "${tag#v}"
else
    echo 0.0.0
fi
