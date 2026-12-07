#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Upstream's own test runner (test/runner.cxx, every test/*.cxx), built by build.sh with normal
# flags. Like upstream CI (.circleci/config.yml -> tools/run-test-postgres.sh), the suite runs
# against a throwaway PostgreSQL server: initdb'd in a temp dir with trust auth, listening ONLY on a
# Unix socket in that dir (listen_addresses='', no network), stopped on exit. Every test must pass;
# the runner prints "Ran N tests." and one "- [<exception>] ..." line per failing test on stderr.
# The seed is fixed (-s1) so every run draws the same random test values.
RUNNER="$SRC/mayhem/build-test/test/runner"
[ -x "$RUNNER" ] || { echo "test runner missing: $RUNNER (build.sh should have built it)" >&2; emit_ctrf libpqxx-runner 0 1; exit 1; }
PGBIN="$(ls -d /usr/lib/postgresql/*/bin 2>/dev/null | sort -V | tail -1)"
[ -n "$PGBIN" ] && [ -x "$PGBIN/initdb" ] || { echo "PostgreSQL server binaries missing (apt package postgresql)" >&2; emit_ctrf libpqxx-runner 0 1; exit 1; }
export PATH="$PGBIN:$PATH"
tmp="$(mktemp -d)"
out="$tmp/out"; err="$tmp/err"; pglog="$tmp/postgres.log"
stop_pg() { pg_ctl -D "$tmp/data" -m immediate -w stop >/dev/null 2>&1 || true; rm -rf "$tmp"; }
trap stop_pg EXIT
if ! initdb -A trust -E UTF8 --locale=C.UTF-8 -U "${PGUSER:-$(id -un 2>/dev/null || echo mayhem)}" -D "$tmp/data" >"$pglog" 2>&1 \
   || ! pg_ctl -D "$tmp/data" -l "$pglog" -o "-c listen_addresses='' -k $tmp -c fsync=off" -w -t 60 start >/dev/null 2>&1; then
  echo "could not start the throwaway PostgreSQL server:" >&2; tail -30 "$pglog" >&2
  emit_ctrf libpqxx-runner 0 1; exit 1
fi
export PGHOST="$tmp" PGDATABASE=pqxxtest PGUSER="${PGUSER:-$(id -un 2>/dev/null || echo mayhem)}" PGCONNECT_TIMEOUT=10
unset PGPORT PGHOSTADDR PGSERVICE PGPASSWORD
createdb "$PGDATABASE" || { echo "createdb failed" >&2; tail -30 "$pglog" >&2; emit_ctrf libpqxx-runner 0 1; exit 1; }
(cd "$SRC/mayhem/build-test/test" && "$RUNNER" -s1 -j"$MAYHEM_JOBS") >"$out" 2>"$err"
rc=$?
cat "$out"
ran="$(sed -n 's/^Ran \([0-9][0-9]*\) tests\{0,1\}\.$/\1/p' "$out" | tail -1)"
failed="$(grep -c '^- \[' "$err" || true)"
grep '^- \[' "$err" >&2 || true
if [ -z "$ran" ]; then
  echo "runner produced no 'Ran N tests.' summary (rc=$rc)" >&2
  tail -20 "$err" >&2
  emit_ctrf libpqxx-runner 0 1
  exit 1
fi
passed=$(( ran - failed ))
# A non-zero runner exit with no failing test listed, or no test passing at all, means the suite
# did not really run.
if [ "$rc" -ne 0 ] && [ "$failed" -eq 0 ]; then failed=1; passed=$(( ran - 1 )); fi
if [ "$passed" -le 0 ]; then failed=$(( failed + 1 )); fi
emit_ctrf libpqxx-runner "$passed" "$failed"
