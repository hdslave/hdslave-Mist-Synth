#!/bin/sh
# Run after the unit build, with the path to sp16plugins as the argument.
set -eu
cd "$(dirname "$0")/.."
kit=${1:?Pass the path to sp16plugins}
version=$(awk -F'"' '/^const clap_plugin_descriptor descriptor/ {d = 1} d && /^    "[0-9.]+",$/ {print $2; exit}' src/mist.cpp)
test -n "$version"
grep -Fq "Version **$version**" README.md
LC_ALL=C grep -aFq "$version" build/Mist-sp16.clap || { echo "build/Mist-sp16.clap is not version $version: build it again" >&2; exit 1; }
# Keep stale guide files and other local outputs out of the ZIP.
stage=$(mktemp -d build/mist-package.XXXXXXXX)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/guide/licenses" "$stage/guide/docs"
cp build/Mist-sp16.clap "$stage/Mist.clap"
# The guide is the README without its sections for developers. A renamed heading stops the build here.
awk '
    BEGIN {
        n = split("First play|The original Super Saw|Playing the panel|Voicings|Design and sources", names, "|")
        for (i = 1; i <= n; ++i) want[names[i]] = 1
        keep = 1
    }
    /^## / { title = substr($0, 4); keep = title in want; if (keep) delete want[title] }
    keep
    END { for (title in want) { print "README.md has no section: " title > "/dev/stderr"; bad = 1 } exit bad }
' README.md > "$stage/guide/README.md"
cat > "$stage/guide/INSTALL.txt" <<END
hdslave Mist $version for SP-16

1. Unzip this file on your computer.
2. On the USB stick you start DriftOS from, open the Plugins folder. If the
   stick has none, make it at the root of the stick.
3. Drag these two into the Plugins folder:
     Mist.clap
     Mist   (a folder: this file, the guide and the licenses are in it)
   If the computer asks, replace the older copies of these two.
4. Eject the stick before you pull it out.

Mist.clap replaces Riptide.clap, the file name of version 0.6.5 and
earlier. Delete Riptide.clap if it is still in the Plugins folder.
This build uses com.hdslave.mist. For projects saved with Mist 0.6.6
or earlier, use DriftOS with plug-in ID migration. Back up projects and
standalone user presets first. Open a copy and check the sound and
automation before saving.

In DriftOS, choose hdslave Mist on a PLUGIN track. See README.md for the
touch controls and the encoder pages.
END
cp LICENSE.txt "$stage/guide/"
cp docs/gate.png docs/filter.png docs/xy.png docs/shape.png docs/xy-shape.png "$stage/guide/docs/"
# Nothing in this build comes from the Melodee screen header.
for licence in licenses/*.txt; do
    test "$licence" = licenses/MIT-melodee-screen.txt || cp "$licence" "$stage/guide/licenses/"
done
cp third_party/clap/LICENSE "$stage/guide/licenses/MIT-CLAP.txt"
sh "$kit/template/package.sh" "$stage/Mist.clap" \
  "$stage/guide" "build/Mist-$version-SP-16.zip"
