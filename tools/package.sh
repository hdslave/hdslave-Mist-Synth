#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
kit=${1:?Pass the path to sp16plugins}
mkdir -p build/package/docs/licenses
# Reuse the installed filename so upgrades do not leave a second CLAP with the same ID.
cp build/Mist-sp16.clap build/package/Riptide.clap
cp README.md LICENSE.txt build/package/docs/
cp licenses/*.txt build/package/docs/licenses/
cp third_party/clap/LICENSE build/package/docs/licenses/MIT-CLAP.txt
sh "$kit/template/package.sh" --name "hdslave Mist" build/package/Riptide.clap \
  build/package/docs build/Mist-0.6.4-SP16.zip
