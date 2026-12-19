#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
kit=${1:?Pass the path to sp16plugins}
# Keep stale guide files and other local outputs out of the ZIP.
stage=$(mktemp -d build/mist-package.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/guide/licenses" "$stage/guide/docs"
# Reuse the installed filename so upgrades do not leave a second CLAP with the same ID.
cp build/Mist-sp16.clap "$stage/Riptide.clap"
cp README.md LICENSE.txt "$stage/guide/"
cp docs/gate.png docs/xy.png "$stage/guide/docs/"
cp licenses/*.txt "$stage/guide/licenses/"
cp third_party/clap/LICENSE "$stage/guide/licenses/MIT-CLAP.txt"
sh "$kit/template/package.sh" --name "hdslave Mist" "$stage/Riptide.clap" \
  "$stage/guide" build/Mist-0.6.5-SP16.zip
