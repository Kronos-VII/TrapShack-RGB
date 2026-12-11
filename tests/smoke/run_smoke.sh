#!/usr/bin/env bash
# Runs the real TrapShack RGB app headless against a set of virtual devices,
# clicks through every page, effect, profile and dialog, and saves screenshots
# plus report.txt into $OUT (default: smoke-output).
#
#   ./tests/smoke/run_smoke.sh [path/to/trapshackrgb]
set -u
APP="${1:-./trapshackrgb}"
OUT="${OUT:-smoke-output}"
CFG="$(mktemp -d)"

mkdir -p "$OUT"
cat > "$CFG/TrapShackRGB.json" <<'EOF'
{
  "DebugDevices": {
    "devices": [
      {"type": "motherboard"}, {"type": "dram"}, {"type": "gpu"},
      {"type": "keyboard"},    {"type": "mouse"}, {"type": "argb"}
    ]
  },
  "Detectors": { "detectors": {} },
  "TrapShackPeripherals": { "on": ["Wooting 60HEv2"] },
  "TrapShackPeripheralsFound": { "found": ["Razer Viper Mini"] }
}
EOF

export QT_QPA_PLATFORM=offscreen
export QT_QUICK_BACKEND=software
export TRAPSHACK_SMOKE_TEST="$(cd "$OUT" && pwd)"

timeout 450 "$APP" --config "$CFG" --noautoconnect > "$OUT/app-log.txt" 2>&1
code=$?
rm -rf "$CFG"

echo "---- report ----"
cat "$OUT/report.txt" 2>/dev/null || echo "no report written (app exit code $code)"

if [ $code -ne 0 ] || ! grep -q "RESULT PASS" "$OUT/report.txt" 2>/dev/null; then
    echo "Smoke test FAILED (exit $code)"
    exit 1
fi
echo "Smoke test passed"
