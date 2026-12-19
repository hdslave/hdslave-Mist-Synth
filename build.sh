#!/bin/sh
set -eu
cd "$(dirname "$0")"
export DOCKER_CONTEXT=colima
docker --context colima info >/dev/null
uv run --offline --with pillow python -B tools/type.py
if [ "$#" = 0 ]; then set -- sp16 check; fi
exec docker --context colima run --rm --ulimit stack=268435456 --ulimit core=0 \
  -v "$PWD:/work" -w /work sp16-toolchain:gcc11-egl make -j2 "$@"
