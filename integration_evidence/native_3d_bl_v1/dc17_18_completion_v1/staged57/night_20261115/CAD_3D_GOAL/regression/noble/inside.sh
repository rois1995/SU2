#!/bin/bash
# Run only in this test tree. Bind installed project dependencies read-only.
set -euo pipefail
ulimit -c 0
root=$(realpath "$(dirname "$0")")
case "$PWD/" in "$root/"*) ;; *) exit 2 ;; esac
(cd "$root"; sha256sum --quiet -c image.sha256 -c package.sha256)
export HOME=$root/home SINGULARITY_CACHEDIR=$root/cache SINGULARITY_TMPDIR=$root/tmp TMPDIR=$root/tmp
study=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
occt=$study/deps/occt-7.8.1
source_dir=$(dirname "$study")/SU2_Native
bind=(--bind "$root:$root" --bind "$occt:$occt:ro")
for f in ninja meson_scripts externals/{codi,eigen,medi,mel,meson,ninja}; do
  bind+=(--bind "$source_dir/$f:$source_dir/$f:ro")
done
for lib in libGL.so.1 libGLX.so.0 libEGL.so.1 libGLdispatch.so.0 libX11.so.6 libxcb.so.1 libXext.so.6 libXau.so.6; do
  bind+=(--bind "/lib64/$lib:/opt/graphics/$lib:ro")
done
exec singularity exec --cleanenv --containall --no-home --no-privs --no-mount hostfs,bind-paths \
  --pwd "$PWD" "${bind[@]}" "$root/su2.sif" env OCCT="$occt" LD_LIBRARY_PATH="$occt/lib:/opt/graphics" \
  PYTHONDONTWRITEBYTECODE=1 CCACHE_DISABLE=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1 \
  OMPI_MCA_osc=pt2pt NINJA="$source_dir/ninja" "$@"
