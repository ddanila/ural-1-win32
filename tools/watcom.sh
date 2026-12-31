#!/bin/sh
set -eu
mkdir -p build
archive=build/open-watcom-20260820
if [ ! -f "$archive" ]; then
    curl -fL --retry 2 -o "$archive.part" 'https://media.githubusercontent.com/media/ddanila/8080-cosim/cb8b27fd6dc25133265d47b518a4751adf8bf41a/third_party/open-watcom-v2/open-watcom-v2-c-linux-x64-20260820'
    mv "$archive.part" "$archive"
fi
echo "f83c158176f740ec656394a1ec531e2e6d8b78ebdfa4496460f9a0e457475e85  $archive" | sha256sum -c -
unzip -oq "$archive" -d build/watcom
chmod +x build/watcom/binl64/*
