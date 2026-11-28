#!/bin/bash
# Layout regression for the GNA GEM/DMA driver.
#
# Every allocation layout must produce the same result as the naive int64
# reference, including multi-page GEMs followed by further buffers.  A failing
# case shows up as a DMAR fault and a nonzero exit status.
#
# Run after loading the fixed gna module (DKMS gna/v5-1 with the sg->nents
# walker).  Read-only for the system: does not load or unload modules.
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
LIBDIR=${LIBDIR:-/usr/local/lib}
unset LD_PRELOAD
export LD_LIBRARY_PATH=$LIBDIR

cd "$ROOT/tests" || exit 1
make -s padcheck padcheck_bias padcheck_sep padcheck_sep2

fails=0
run() {
    echo "-- $*"
    if ! "$@"; then
        echo "   (exit $?)"
        fails=$((fails + 1))
    fi
}

echo "== layout matrix (int16, 3x3, padding 1x0)"
run ./padcheck_sep 8 8 8 4 144
run ./padcheck_sep 8 8 8 16 144
run ./padcheck_bias 8 8 8 4
run ./padcheck_bias 8 8 8 16
run ./padcheck_sep2 8 8 8 16 144 0 0 0
run ./padcheck_sep2 8 8 8 16 144 4096 0 0
run ./padcheck_sep2 8 8 8 16 144 0 4096 0
run ./padcheck_sep2 8 8 8 16 144 0 0 4096
run ./padcheck 8 8 8 16 144

echo "== larger shapes"
run ./padcheck_sep2 64 16 8 16 144 0 0 0
run ./padcheck 64 16 8 16 144

echo "== hardware errors since boot"
dmesg --ctime 2>/dev/null | grep -Ei 'DMAR|dmar_fault' | tail -5 || true

echo "== result: $fails failed command(s)"
exit $((fails != 0))
