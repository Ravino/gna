#!/bin/bash
# Post-reboot verification for GNA 3.5 on the open libgna.
#
# The gnahw hardware module is statically linked into libgna; no external
# runtime and no LD_PRELOAD shim are needed.  Run after rebooting with the
# patched DKMS module gna/v5-1 (ARL/MTL -> 0x35, device_type_override
# available).
# Read-only for the system: queries parameters, opens the device, runs the
# convolution harness.  Does not load/unload modules.
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
LIBDIR=${LIBDIR:-/usr/local/lib}
unset LD_PRELOAD
export LD_LIBRARY_PATH=$LIBDIR

echo "== kernel: $(uname -r)"
echo "== installed libgna: $(readlink -f "$LIBDIR/libgna.so.3")"
sha256sum "$LIBDIR/libgna.so.3.0.0.0" 2>/dev/null

echo '== gna module parameters'
if [ -r /sys/module/gna/parameters/device_type_override ]; then
    echo "   device_type_override=$(cat /sys/module/gna/parameters/device_type_override)"
else
    echo "   WARN: /sys/module/gna/parameters/device_type_override missing (old module?)" >&2
fi

echo '== gna render nodes'
nodes=()
for r in /sys/class/drm/renderD*; do
    drv=$(readlink "$r/device/driver" 2>/dev/null)
    if [ "${drv##*/}" = gna ]; then
        nodes+=("/dev/dri/${r##*/}")
    fi
done
printf '   %s\n' "${nodes[@]:-<none>}"
if [ "${#nodes[@]}" -ne 1 ]; then
    echo "WARN: expected exactly one gna render node, found ${#nodes[@]}" >&2
fi

echo '== parameters'
for n in "${nodes[@]}"; do
    echo "-- $n"
    "$ROOT/tools/query_params" "$n"
done

echo '== device version probe (expect 0x35)'
"$ROOT/tests/device_version_probe" || true

echo '== 2D convolution on hardware'
run_shape() {
    local h=$1 w=$2 c=$3 f=$4 ph=$5 pw=$6
    echo "-- H=$h W=$w C=$c F=$f PH=$ph PW=$pw"
    env PH="$ph" PW="$pw" "$ROOT/tests/conv_test" "$h" "$w" "$c" "$f" hw \
        || echo "   (exit $?)"
}
run_shape 16 16 16 8 1 0
run_shape 32 32 16 16 0 0
run_shape 129 18 24 16 1 0
run_shape 129 16 32 32 1 0
run_shape 64 64 64 64 0 0

echo '== int8 kernels (desc_probe W8=1)'
W8=1 "$ROOT/tests/desc_probe" 16 16 16 8 || true

echo '== repacked kernels (kernel size not a multiple of 16B)'
echo '-- int8 C=8 F=8 (wrong result before automatic repacking)'
W8=1 "$ROOT/tests/desc_probe" 16 16 8 8 || true
echo '-- int16 C=2 F=16'
"$ROOT/tests/desc_probe" 16 16 2 16 || true

echo '== multi-buffer layout (sg walker)'
"$ROOT/tests/padcheck_sep" 8 8 8 16 144 || true

echo '== recent kernel messages mentioning gna'
dmesg --ctime 2>/dev/null | grep -i gna | tail -15
