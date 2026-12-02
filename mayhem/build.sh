#!/usr/bin/env bash
# mayhem/build.sh — build tuna's fuzz harnesses (+ standalone reproducers) and the selftest oracle.
# Upstream only builds an OBS plugin MODULE (.so); mayhem/CMakeLists.txt compiles upstream's own source
# list (src/CMakeLists.txt + deps/CMakeLists.txt, incl. taglib) into a static library the harnesses link.
# Build dirs build_fuzz/ and build_test/ are covered by upstream's .gitignore (build_*/).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX
cd "$SRC"

TAGLIB_SRC=/opt/toolchains/deps/taglib-2.3.1/src
offline=(-DFETCHCONTENT_SOURCE_DIR_TAGLIB="$TAGLIB_SRC" -DFETCHCONTENT_FULLY_DISCONNECTED=ON)

# 1) fuzz build: project + taglib instrumented (ASan+UBSan halting, SanCov), DWARF 3
mkdir -p build_fuzz
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$SRC/build_fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$SRC/build_fuzz/standalone_main.o"
FUZZ_CFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS"
cmake -S mayhem -B build_fuzz -DCMAKE_BUILD_TYPE=None "${offline[@]}" \
  -DCMAKE_C_FLAGS="$FUZZ_CFLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_CFLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS" \
  -DFUZZ_ENGINE="$LIB_FUZZING_ENGINE" -DSTANDALONE_OBJ="$SRC/build_fuzz/standalone_main.o" \
  -DLSAN_OFF="$SRC/build_fuzz/lsan_off.o" -DOUT_DIR=/mayhem
cmake --build build_fuzz -j"$MAYHEM_JOBS"

# 2) selftest (functional oracle): normal flags, independent tree
cmake -S mayhem -B build_test -DCMAKE_BUILD_TYPE=None "${offline[@]}" -DTUNA_SELFTEST=ON \
  -DCMAKE_C_FLAGS="-O1 $COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="-O1 $COVERAGE_FLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS" -DOUT_DIR="$SRC/build_test"
cmake --build build_test -j"$MAYHEM_JOBS" --target tuna_selftest
