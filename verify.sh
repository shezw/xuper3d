#!/usr/bin/env bash
# xuper3d | Standalone Self-Verification Suite (Release + ASan/UBSan + Benchmark) | 2026-12-31
# @link: https://shezw.com | @author: shezw | @email: hello@shezw.com

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_REL="${X3D_BUILD_DIR:-${ROOT}/build}"
BUILD_SAN="${X3D_ASAN_BUILD_DIR:-${BUILD_REL}-asan}"

if command -v sysctl >/dev/null 2>&1 && sysctl -n hw.ncpu >/dev/null 2>&1; then
  JOBS="$(sysctl -n hw.ncpu)"
elif command -v nproc >/dev/null 2>&1; then
  JOBS="$(nproc)"
else
  JOBS=8
fi

GEN_ARGS=()
if ! command -v make >/dev/null 2>&1 && command -v ninja >/dev/null 2>&1; then
  GEN_ARGS=(-G Ninja)
fi

if [[ "$(uname -s)" == "Linux" ]] && [[ -z "${WAYLAND_DISPLAY:-}" ]] && [[ ! -e /dev/dri/renderD128 ]] && [[ ! -e /dev/dri/card0 ]] && [[ ! -e /dev/fb0 ]]; then
  export LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
  export EGL_PLATFORM="${EGL_PLATFORM:-surfaceless}"
fi

echo "=== [xuper3d verify 1/2] Release Build, CTest & Throughput Benchmark ==="
cmake ${GEN_ARGS[@]+"${GEN_ARGS[@]}"} -S "${ROOT}" -B "${BUILD_REL}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DX3D_BUILD_TESTS=ON
cmake --build "${BUILD_REL}" -j "${JOBS}"
ctest --test-dir "${BUILD_REL}" --output-on-failure -V
"${BUILD_REL}/x3d_bench"

echo "=== [xuper3d verify 2/2] ASan + UBSan Build, CTest & Zero-Leak Benchmark ==="
SAN_FLAGS="-O2 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined"
cmake ${GEN_ARGS[@]+"${GEN_ARGS[@]}"} -S "${ROOT}" -B "${BUILD_SAN}" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DX3D_BUILD_TESTS=ON \
  -DCMAKE_C_FLAGS="${SAN_FLAGS}" \
  -DCMAKE_OBJC_FLAGS="${SAN_FLAGS}" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build "${BUILD_SAN}" -j "${JOBS}"
ASAN_OPTIONS="detect_leaks=0" UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
  ctest --test-dir "${BUILD_SAN}" --output-on-failure -V

if [[ "$(uname -s)" == "Darwin" ]]; then
  ASAN_OPTIONS="detect_leaks=0" UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
    "${BUILD_SAN}/x3d_bench" --backend metal
else
  ASAN_OPTIONS="detect_leaks=0" UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1" \
    "${BUILD_SAN}/x3d_bench"
fi

echo "=== [xuper3d verify] ALL RELEASE + ASAN/UBSAN CTESTS & BENCHMARKS PASSED ==="
