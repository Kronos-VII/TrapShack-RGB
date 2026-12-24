#!/usr/bin/env bash
#-----------------------------------------------------------------------------#
# TrapShack RGB - run every test                                              #
#                                                                             #
#   ./tests/run_tests.sh            AddressSanitizer + UBSan (memory bugs)    #
#   SANITIZER=thread ./tests/...    ThreadSanitizer (data races)              #
#   QUICK=1 ./tests/...             skip the slow startup-retry test (~70 s)  #
#                                                                             #
#   Needs g++ (C++17), python3, node. Runs on Linux; used by GitHub Actions.        #
#-----------------------------------------------------------------------------#
set -u
cd "$(dirname "$0")/.."
ROOT=$PWD
OUT=${OUT:-$ROOT/build-tests}
SANITIZER=${SANITIZER:-address}
mkdir -p "$OUT"

if [ "$SANITIZER" = "thread" ]; then
    SAN="-fsanitize=thread"
else
    SAN="-fsanitize=address,undefined -fno-sanitize-recover=undefined"
fi

CXX=${CXX:-g++}
CXXFLAGS="-std=c++17 -O1 -g $SAN -D_IS_USED_MULTITHREAD=0"
STRUTIL=$(dirname "$(find "$ROOT" -name StringUtils.cpp -not -path "*/build-tests/*" | head -1)")
CORE_INC="-I$ROOT -I$ROOT/RGBController -I$ROOT/qt/TrapShackUI -I$ROOT/dependencies/json -I$STRUTIL"
CORE_SRC="$ROOT/RGBController/RGBController.cpp $ROOT/qt/TrapShackUI/TrapShackLighting.cpp $STRUTIL/StringUtils.cpp"
TUZ=$ROOT/dependencies/tinyuz
TUZ_SRC="$TUZ/tinyuz/compress/tuz_enc.cpp $TUZ/tinyuz/compress/tuz_enc_private/*.cpp $TUZ/HDiffPatch/libHDiffPatch/HDiff/private_diff/libdivsufsort/divsufsort.cpp"
LL=$ROOT/Controllers/LianLiWirelessController
LL_SRC="$LL/LianLiWirelessDongle.cpp $LL/LianLiWirelessEffects.cpp $LL/LianLiTinyuz.cpp"
LL_INC="-I$ROOT/tests/lianli/inc -I$LL -I$TUZ -I$ROOT/dependencies/libusb-1.0.27/include"

PASSED=0
FAILED=()

build() {   # name, then compiler arguments
    local name=$1; shift
    echo "--- building $name"
    if ! $CXX $CXXFLAGS "$@" -lpthread -o "$OUT/$name" 2> "$OUT/$name.build.log"; then
        grep -m 20 "error" "$OUT/$name.build.log"
        FAILED+=("$name (build)")
        return 1
    fi
}

run() {     # name, timeout seconds
    local name=$1 limit=$2
    echo "--- running $name"
    if timeout "$limit" "$OUT/$name" > "$OUT/$name.log" 2>&1 && ! grep -q "WARNING: ThreadSanitizer\|ERROR: AddressSanitizer\|runtime error" "$OUT/$name.log"; then
        grep -E "^(PASS|FAIL)" "$OUT/$name.log" | sed 's/^/    /' | head -40
        PASSED=$((PASSED + 1))
    else
        sed 's/^/    /' "$OUT/$name.log" | tail -40
        FAILED+=("$name")
    fi
}

# The engine and upstream code have a few benign UBSan reports in code we
# didn't write (zone matrix memset on empty vectors); tests opt out of
# halting on those via UBSAN_OPTIONS and only fail on real errors above.
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=0"
export ASAN_OPTIONS="detect_leaks=0"
export TSAN_OPTIONS="halt_on_error=0"

#--- Engine -----------------------------------------------------------------#
build engine $ROOT/tests/engine/test_engine.cpp $CORE_INC $CORE_SRC && run engine 120

#--- Hardware pictures: the render's layers added up -------------------------#
build artcompose $ROOT/tests/artcompose/test_artcompose.cpp $ROOT/qt/TrapShackUI/TrapShackArtCompose.cpp -I$ROOT/qt/TrapShackUI && run artcompose 30

#--- Crash-safe settings files ----------------------------------------------#
build atomic $ROOT/tests/atomic/test_atomic.cpp $CORE_INC && run atomic 30

#--- Automatic LED counts --------------------------------------------------#
build autozones $ROOT/tests/autozones/test_autozones.cpp $ROOT/qt/TrapShackUI/TrapShackAutoZones.cpp $CORE_INC $CORE_SRC && run autozones 60

#--- Sync engine ------------------------------------------------------------#
build sync -I$ROOT/tests/mocks $CORE_INC $ROOT/tests/sync/test_sync.cpp $ROOT/qt/TrapShackUI/TrapShackSync.cpp $CORE_SRC && run sync 120

#--- Keyboards and mice stay off --------------------------------------------#
python3 "$ROOT/upstream/find_peripherals.py" --check || FAILED+=("peripheral list")
# A copy, so that its includes find the stand-ins and not the app's own files,
# and so that it does not load the PC's own HID library
mkdir -p "$OUT/detection" && sed -e 's/libhidapi-libusb/no-&/' -e 's/ | RTLD_DEEPBIND//' "$ROOT/DetectionManager.cpp" > "$OUT/detection/DetectionManager.cpp"
build peripherals -w -DVERSION_STRING='"test"' -DGIT_COMMIT_ID='"test"' -I$ROOT/tests/detection/inc $CORE_INC -I$ROOT/serial_port -I$ROOT/hidapi_wrapper -I$ROOT/dependencies/hidapi-hotplug-win/include \
    -I$ROOT/i2c_smbus -I$ROOT/SPDAccessor -I$ROOT/pci_ids "$OUT/detection/DetectionManager.cpp" $ROOT/tests/detection/test_peripherals.cpp \
    $ROOT/qt/TrapShackUI/TrapShackPeripherals.cpp $ROOT/qt/TrapShackUI/TrapShackReliability.cpp $ROOT/qt/TrapShackUI/TrapShackAutoZones.cpp \
    $ROOT/JsonUtils.cpp $ROOT/i2c_smbus/i2c_smbus.cpp $ROOT/SPDAccessor/*.cpp $CORE_SRC -ldl && run peripherals 60

#--- Firmware versions of Lian Li controllers --------------------------------#
build firmware -Wall -Wextra -Wshadow -Werror -I$ROOT/qt/TrapShackUI -I$ROOT/dependencies/hidapi-hotplug-win/include -I$ROOT/tests/firmware \
    $ROOT/tests/firmware/test_firmware.cpp $ROOT/tests/firmware/no_hid.cpp $ROOT/qt/TrapShackUI/TrapShackFirmware.cpp && run firmware 30

#--- The colours of temperatures ---------------------------------------------#
build heat -Wall -Wextra -Wshadow -Werror -I$ROOT/qt/TrapShackUI $ROOT/tests/heat/test_heat.cpp && run heat 30

#--- The fans' part of a profile ---------------------------------------------#
build fanprofile -Wall -Wextra -Wshadow -Werror -I$ROOT/qt/TrapShackUI -I$ROOT/dependencies/json \
    $ROOT/tests/fanprofile/test_fanprofile.cpp $ROOT/qt/TrapShackUI/TrapShackFanProfile.cpp && run fanprofile 30

#--- Profiles that come on with a game ---------------------------------------#
build gameprofiles -Wall -Wextra -Wshadow -Werror -I$ROOT/qt/TrapShackUI \
    $ROOT/tests/gameprofiles/test_gameprofiles.cpp $ROOT/qt/TrapShackUI/TrapShackGameProfiles.cpp && run gameprofiles 30

#--- The day of readings behind the charts -----------------------------------#
printf '#!/bin/sh\nexec node "%s"\n' "$ROOT/tests/readings/test_readings.js" > "$OUT/readings" && chmod +x "$OUT/readings" && run readings 60

#--- Reliability (startup retry waits ~60 s by design) ----------------------#
if [ -z "${QUICK:-}" ]; then
    rm -rf /tmp/reltest
    build reliability -I$ROOT/tests/mocks $CORE_INC $ROOT/tests/reliability/test_reliability.cpp $ROOT/qt/TrapShackUI/TrapShackReliability.cpp $CORE_SRC && run reliability 180
fi

#--- Lian Li wireless -------------------------------------------------------#
gcc -c -O1 -g $SAN -I$TUZ $TUZ/tinyuz/decompress/tuz_dec.c -o "$OUT/tuz_dec.o"
build lianli_tinyuz -DFIXTURE_DIR="\"$ROOT/tests/lianli/fixtures\"" -I$LL -I$TUZ $ROOT/tests/lianli/test_tinyuz.cpp $LL/LianLiTinyuz.cpp $TUZ_SRC -w && run lianli_tinyuz 60
build lianli_effects -I$LL -I$TUZ $ROOT/tests/lianli/test_effects.cpp $LL/LianLiWirelessEffects.cpp $LL/LianLiTinyuz.cpp $TUZ_SRC -w && run lianli_effects 300
build lianli_wireless $LL_INC $ROOT/tests/lianli/test_wireless.cpp $ROOT/tests/lianli/mock_dongles.cpp $LL_SRC $TUZ_SRC "$OUT/tuz_dec.o" -w && run lianli_wireless 120
build lianli_pairing $LL_INC $ROOT/tests/lianli/test_pairing.cpp $ROOT/tests/lianli/mock_dongles.cpp $LL_SRC $TUZ_SRC "$OUT/tuz_dec.o" -w && run lianli_pairing 120
build lianli_fans $LL_INC -I$ROOT/RGBController $ROOT/tests/lianli/test_fans.cpp $ROOT/service/TrapShackFanBridge.cpp -I$ROOT/service -I$ROOT/dependencies/json $ROOT/tests/lianli/mock_dongles.cpp $LL_SRC $TUZ_SRC "$OUT/tuz_dec.o" -w && run lianli_fans 120
build fanbridge $LL_INC -I$ROOT/RGBController -I$ROOT/service -I$ROOT/dependencies/json -I$ROOT/dependencies/hidapi-hotplug-win/include $ROOT/tests/fans/test_fanbridge.cpp $ROOT/service/TrapShackFanBridge.cpp $ROOT/service/TrapShackUniHubFans.cpp $ROOT/service/TrapShackLianLiCommandFans.cpp $LL_SRC $TUZ_SRC "$OUT/tuz_dec.o" $ROOT/tests/lianli/mock_dongles.cpp -w && run fanbridge 60

#--- AIO coolers and screens (warnings are errors here) ---------------------#
AIO=$ROOT/aio
build aio -Wall -Wextra -Wpedantic -Wshadow -Werror -I$AIO/include -I$AIO/service -I$ROOT/RGBController -I$ROOT/dependencies/json \
    $AIO/src/*.cpp $AIO/service/TrapShackCoolerHub.cpp $AIO/tests/*.cpp && run aio 60

#--- WLED (needs ports 80, 4048 and 5353: uses sudo if not root) ------------#
SUDO=""
if [ "$(id -u)" != "0" ]; then SUDO="sudo -n"; fi
rm -f /tmp/wled_log.txt
$SUDO python3 -I "$ROOT/tests/wled/fake_wled.py" > "$OUT/fake_wled.log" 2>&1 &
FAKE=$!
sleep 1.5
build wled -I$ROOT/Controllers/WLEDController -I$ROOT/Controllers/DDPController -I$ROOT/net_port -I$ROOT/dependencies/httplib -I$ROOT/dependencies/mdns $CORE_INC \
    $ROOT/tests/wled/test_wled.cpp $ROOT/Controllers/WLEDController/WLEDController.cpp $ROOT/Controllers/WLEDController/RGBController_WLED.cpp \
    $ROOT/Controllers/DDPController/DDPController.cpp $ROOT/net_port/net_port.cpp $CORE_SRC && run wled 60
$SUDO kill $FAKE 2>/dev/null; $SUDO pkill -f fake_wled.py 2>/dev/null

#--- Summary ----------------------------------------------------------------#
echo
echo "================================================================"
if [ ${#FAILED[@]} -eq 0 ]; then
    echo " All $PASSED test suites passed ($SANITIZER sanitizer)"
    echo "================================================================"
    exit 0
fi
echo " $PASSED passed, ${#FAILED[@]} failed: ${FAILED[*]}"
echo " Logs: $OUT"
echo "================================================================"
exit 1
