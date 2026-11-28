#!/usr/bin/env bash
# Static scan of the TrapShack-specific engine code with clang-tidy.
# Only real-bug checks are enabled (no style nagging). Exits 1 on any finding.
#
#   ./tests/scan.sh
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STRUTIL=$(dirname "$(find "$ROOT" -name StringUtils.cpp -not -path "*/build-tests/*" | head -1)")
TUZ=$ROOT/dependencies/tinyuz
LL=$ROOT/Controllers/LianLiWirelessController

# Checks that point at real defects: crashes, UB, leaks, races, logic slips.
CHECKS='-*,clang-analyzer-core.*,clang-analyzer-cplusplus.*,-clang-analyzer-cplusplus.NewDeleteLeaks,clang-analyzer-deadcode.*,clang-analyzer-unix.*,clang-analyzer-security.FloatLoopCounter,bugprone-use-after-move,bugprone-dangling-handle,bugprone-undefined-memory-manipulation,bugprone-sizeof-expression,bugprone-infinite-loop,bugprone-incorrect-roundings,bugprone-misplaced-widening-cast,bugprone-string-constructor,bugprone-suspicious-memset-usage,bugprone-suspicious-string-compare,bugprone-unhandled-self-assignment,bugprone-unused-return-value,bugprone-signed-char-misuse,bugprone-too-small-loop-variable,bugprone-parent-virtual-call,bugprone-forwarding-reference-overload,bugprone-multi-level-implicit-pointer-conversion,bugprone-assignment-in-if-condition,performance-move-const-arg,performance-inefficient-vector-operation'

FLAGS="-std=c++17 -D_IS_USED_MULTITHREAD=0 -I$ROOT/tests/mocks -I$ROOT -I$ROOT/RGBController -I$ROOT/qt/TrapShackUI
 -I$ROOT/dependencies/json -I$STRUTIL -I$ROOT/tests/lianli/inc -I$LL -I$TUZ
 -I$ROOT/dependencies/libusb-1.0.27/include -I$ROOT/Controllers/WLEDController
 -I$ROOT/Controllers/DDPController -I$ROOT/net_port -I$ROOT/dependencies/httplib -I$ROOT/dependencies/mdns"

FILES=(
  "$ROOT/qt/TrapShackUI/TrapShackSync.cpp"
  "$ROOT/qt/TrapShackUI/TrapShackReliability.cpp"
  "$ROOT/qt/TrapShackUI/TrapShackLighting.cpp"
  "$LL/LianLiTinyuz.cpp"
  "$LL/LianLiWirelessEffects.cpp"
  "$LL/LianLiWirelessDongle.cpp"
  "$ROOT/Controllers/WLEDController/WLEDController.cpp"
  "$ROOT/Controllers/DDPController/DDPController.cpp"
  "$ROOT/qt/TrapShackUI/TrapShackAutoZones.cpp"
)

LOG=$(mktemp)
for f in "${FILES[@]}"; do
    echo "--- scanning ${f#$ROOT/}"
    # shellcheck disable=SC2086
    clang-tidy --quiet -checks="$CHECKS" -header-filter="(TrapShack|LianLi|WLED|DDPController)" \
        "$f" -- $FLAGS -w 2>/dev/null | grep -E "^/.*(warning|error):" | grep -v "/dependencies/" | tee -a "$LOG"
done

COUNT=$(sort -u "$LOG" | wc -l)
rm -f "$LOG"
if [ "$COUNT" -gt 0 ]; then
    echo "clang-tidy found $COUNT issue(s)"
    exit 1
fi
echo "clang-tidy: no issues"
