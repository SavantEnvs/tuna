#!/usr/bin/env bash
# mayhem/test.sh — run the functional oracle built by mayhem/build.sh (build_test/tuna_selftest, normal
# flags): known-answer checks of tuna's web POST song JSON -> GET JSON/templates, the iTunes cover search
# and the Spotify player reply parsing. Upstream ships no test suite. Emits CTRF.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

EXPECTED=13   # number of checks in mayhem/harnesses/selftest.cpp
bin="$SRC/build_test/tuna_selftest"
if [ ! -x "$bin" ]; then
  echo "missing $bin — run mayhem/build.sh" >&2
  emit_ctrf tuna-selftest 0 "$EXPECTED"
  exit 1
fi
out=$(QT_QPA_PLATFORM=offscreen "$bin" 2>/dev/null)
echo "$out" | grep -E '^(PASS|FAIL) '
passed=$(echo "$out" | grep -c '^PASS ' || true)
failed=$(echo "$out" | grep -c '^FAIL ' || true)
# a check that never reported (crash, early exit, no-op binary) counts as failed
missing=$(( EXPECTED - passed - failed )); [ "$missing" -gt 0 ] && failed=$(( failed + missing ))
emit_ctrf tuna-selftest "$passed" "$failed"
