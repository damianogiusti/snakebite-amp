#!/bin/sh
# Lays out the public site: the presentation at the root, the amp under play/.
#   web/site.sh version folder      (after building the page in build-wasm)
# Caches on the way keep some files for hours and others for minutes. With each version in a
# folder of its own, a visitor never gets the script of one and the engine of another.
set -eu
cd "$(dirname "$0")/.."
version=$1 site=$2
mkdir -p "$site/play"

cp -R landing "$site/$version"
rm "$site/$version/index.html"
sed -E "s#(src|href)=\"(images/|style\.css|app\.js)#\1=\"$version/\2#g" landing/index.html > "$site/index.html"

cp -R build-wasm/page "$site/play/$version"
rm "$site/play/$version/index.html"
sed "s#<meta charset=\"utf-8\">#&<base href=\"$version/\">#" build-wasm/page/index.html > "$site/play/index.html"

grep -q "src=\"$version/app.js\"" "$site/index.html"
grep -q "<base href=\"$version/\">" "$site/play/index.html"
