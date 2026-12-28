#!/bin/sh
set -eu
ulimit -c 0
start=$(arm-linux-gnueabi-nm build/unit | awk '/ T startCount$/{print $1}')
end=$(arm-linux-gnueabi-nm build/unit | awk '/ T endCount$/{print $1}')
cc -O2 -fPIC -shared -Ibuild tools/qemu-callback-count.c -o build/count.so
cc -O2 -fPIC -shared -Ibuild tools/qemu-callback-cache.c -o build/cache.so
if [ "$#" -eq 0 ]; then set -- build/Mist-sp16.clap; fi
reference=
for clap in "$@"; do
    : >build/measure-hashes.txt
    sha256sum "$clap"
    cp "$clap" build/measure.clap
    for scene in ${SCENES:-stack burst split pad reset xy xyarp xytone xyshape xyfm shapepage shapefm1 shapefm2 cache xyhit xyfmhit}; do
        case "$scene" in
            cache|xyhit|xyfmhit) tool=cache; layouts="short long" ;;
            *) tool=count; layouts=short ;;
        esac
        for layout in $layouts; do
            pad=padding
            if [ "$layout" = long ]; then pad=$(printf '%02048d' 1); fi
            # Keep the caller's environment size from shifting the guest stack.
            env -i PATH=/usr/bin:/bin qemu-arm -0 "$pad" -cpu cortex-a9 -L /opt/sp16/sysroot -plugin "./build/$tool.so,begin=$start,end=$end" build/unit build/measure.clap bench "$scene" >build/measure.log 2>&1 || { cat build/measure.log; exit 1; }
            grep -E "^$scene stereo [0-9a-f]{16}$" build/measure.log >>build/measure-hashes.txt
            if [ "$tool" = cache ]; then
                echo "layout $layout"
                grep -Eq '^128 [0-9]+ [0-9]+ [0-9]+ [1-9][0-9]+ 81$' build/measure.log
            else
                grep -q ' (480 blocks)' build/measure.log
            fi
            cat build/measure.log
        done
    done
    if [ -z "$reference" ]; then
        cp build/measure-hashes.txt build/measure-reference.txt
        reference=$clap
    else
        diff -u build/measure-reference.txt build/measure-hashes.txt
    fi
done
