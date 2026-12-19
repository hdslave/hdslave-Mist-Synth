#!/bin/sh
set -eu
job_hook="${SP16_JOB_HOOK:-${HOME:-}/Library/Application Support/hdslave-development/test-job.sh}"
if [ -r "$job_hook" ]; then
    . "$job_hook"
    sp16_test_job "$(cd "$(dirname "$0")" && pwd -P)" --colima shared -- "$(cd "$(dirname "$0")" && pwd -P)/${0##*/}" "$@"
fi
cd "$(dirname "$0")"
export DOCKER_CONTEXT=colima
docker --context colima info >/dev/null
uv run --offline --with pillow python -B tools/type.py
if [ "$#" = 0 ]; then set -- sp16 check; fi
exec docker --context colima run --rm --ulimit stack=268435456 --ulimit core=0 \
  -v "$PWD:/work" -w /work sp16-toolchain:gcc11-egl make -j2 "$@"
