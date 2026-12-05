#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Philippe De Pol
# SPDX-License-Identifier: GPL-3.0-or-later

# Run only against the driver's isolated, synthetic backend, never the installed scanner.
set -euo pipefail
if [[ ${1:-} == --offline ]]; then
    build=$(realpath "$2")
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    : > "$work/dll.conf"
    export SANE_CONFIG_DIR="$work" QT_QPA_PLATFORM=offscreen OPTICBOOK4800_SIM_BUTTONS=''
    for scenario in startup-no-backend close-about close-jpeg close-tiff close-folder restore-crop; do
        mkdir -m 700 "$work/$scenario"
        OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" "$build/gui_smoke" "--$scenario"
    done
    exit 0
fi
if [[ ${1:-} == --ctest ]]; then
    shift
    [[ -n ${1:-} ]] || { echo "Simulation driver path not configured"; exit 77; }
fi
if [[ $# -lt 1 || $# -gt 2 ]]; then
    echo "Usage: $0 /path/to/opticbook4800-linux [application-build-directory]" >&2
    exit 2
fi
root=$(cd "$(dirname "$0")/.." && pwd)
driver=$(cd "$1" && pwd)
build=$(realpath "${2:-$root/build}")
lib="$driver/build/simulation/libsane-opticbook4800.so.1"
if [[ ! -f "$lib" ]]; then
    (cd "$driver" && ./tools/build_sane_backend.sh --simulation)
fi
[[ -f "$lib" && -x "$build/scanner_smoke" && -x "$build/gui_smoke" ]] || {
    echo "Build the application with BUILD_TESTING=ON and the simulation backend first." >&2; exit 1;
}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
printf 'opticbook4800\n' > "$work/dll.conf"
export SANE_CONFIG_DIR="$work"
export LD_LIBRARY_PATH="$(dirname "$lib")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_QPA_PLATFORM=offscreen
export OPTICBOOK_TEST_STANDBY=1
export OPTICBOOK4800_SIM_BUTTONS='8=color,16=gray,24=bw,32=delete'
mkdir -m 700 "$work/scanner" "$work/gui" "$work/buttons" "$work/cancel" "$work/fault" "$work/power" "$work/close-scan" "$work/close-save"
mkdir -m 700 "$work/startup-off"
printf 'off' > "$work/startup-power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/startup-off" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/startup-power.flag" "$build/gui_smoke" --startup-offline-close
mkdir -m 700 "$work/startup-wake" "$work/standby"
OPTICBOOK4800_SIM_STATE_DIR="$work/startup-wake" OPTICBOOK4800_SIM_BUTTONS='1=color' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/startup-power.flag" "$build/gui_smoke" --startup-wake
printf 'on' > "$work/standby-power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/standby" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/standby-power.flag" "$build/gui_smoke" --standby-lifecycle
for scenario in cold-direct standby-disarm-fault standby-legacy-cold startup-open-error; do
    mkdir -m 700 "$work/$scenario"
    OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" OPTICBOOK4800_SIM_BUTTONS='' "$build/gui_smoke" "--$scenario"
done
mkdir -m 700 "$work/startup-dialog-error"
printf 'off' > "$work/startup-dialog-power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/startup-dialog-error" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/startup-dialog-power.flag" "$build/gui_smoke" --startup-dialog-error
printf 'on 0' > "$work/scanner-power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/scanner" OPTICBOOK4800_SIM_POWER_FILE="$work/scanner-power.flag" "$build/scanner_smoke"
OPTICBOOK4800_SIM_STATE_DIR="$work/gui" OPTICBOOK4800_SIM_BUTTONS='' "$build/gui_smoke"
for scenario in manual-preview-cancel manual-preview-close resume-session; do
    mkdir -m 700 "$work/$scenario"
    OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" OPTICBOOK4800_SIM_BUTTONS='' \
        OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" "--$scenario"
done
mkdir -m 700 "$work/manual-preview-fault"
OPTICBOOK4800_SIM_STATE_DIR="$work/manual-preview-fault" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FAULT=main-disconnect:1 "$build/gui_smoke" --manual-preview-fault
for scenario in legacy-threshold legacy-default-threshold persisted-manual persisted-automatic legacy-tone persisted-tone minimum-crop output-settings; do
    mkdir -m 700 "$work/$scenario"
    OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" OPTICBOOK4800_SIM_BUTTONS='' "$build/gui_smoke" "--$scenario"
done
for scenario in startup-signals destination-check literal-retry; do
    mkdir -m 700 "$work/$scenario"
    OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" OPTICBOOK4800_SIM_BUTTONS='' \
        OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" "--$scenario"
done
mkdir -m 700 "$work/settings-preview-cancel" "$work/settings-preview-fault"
OPTICBOOK4800_SIM_STATE_DIR="$work/settings-preview-cancel" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" --settings-preview-cancel
printf 'on' > "$work/settings-preview-power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/settings-preview-fault" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/settings-preview-power.flag" "$build/gui_smoke" --settings-preview-fault
mkdir -m 700 "$work/settings-preview-close"
OPTICBOOK4800_SIM_STATE_DIR="$work/settings-preview-close" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" --settings-preview-close
OPTICBOOK4800_SIM_STATE_DIR="$work/buttons" "$build/gui_smoke" --buttons
OPTICBOOK4800_SIM_STATE_DIR="$work/cancel" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" --cancel-inflight
OPTICBOOK4800_SIM_STATE_DIR="$work/fault" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FAULT=main-disconnect:1 "$build/gui_smoke" --fault
printf 'on' > "$work/power.flag"
OPTICBOOK4800_SIM_STATE_DIR="$work/power" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_POWER_FILE="$work/power.flag" "$build/gui_smoke" --power
OPTICBOOK4800_SIM_STATE_DIR="$work/close-scan" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 "$build/gui_smoke" --close-scan
OPTICBOOK4800_SIM_STATE_DIR="$work/close-save" OPTICBOOK4800_SIM_BUTTONS='' \
    "$build/gui_smoke" --close-save

# Requires the progressive-sane-read simulation backend: block USB after a prefix.
mkdir -m 700 "$work/progressive"
OPTICBOOK4800_SIM_STATE_DIR="$work/progressive" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_PREFIX_GATE="$work/progressive-release" "$build/gui_smoke" --progressive
mkdir -m 700 "$work/progressive-fault"
OPTICBOOK4800_SIM_STATE_DIR="$work/progressive-fault" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_PREFIX_GATE="$work/progressive-fault-release" OPTICBOOK4800_SIM_PREFIX_FAULT=1 \
    "$build/gui_smoke" --progressive-fault

mkdir -m 700 "$work/return-success" "$work/progressive-quarter"
OPTICBOOK4800_SIM_STATE_DIR="$work/return-success" OPTICBOOK4800_SIM_BUTTONS='' \
    "$build/gui_smoke" --return-success
OPTICBOOK4800_SIM_STATE_DIR="$work/progressive-quarter" OPTICBOOK4800_SIM_BUTTONS='' \
    OPTICBOOK4800_SIM_PREFIX_GATE="$work/progressive-quarter-release" "$build/gui_smoke" --progressive-quarter
# Modal shutdown, stale panel reports and persistent polling faults.
for scenario in close-settings close-overwrite dialog-poll-error; do
    mkdir -m 700 "$work/$scenario"
    OPTICBOOK4800_SIM_STATE_DIR="$work/$scenario" OPTICBOOK4800_SIM_BUTTONS='' \
        "$build/gui_smoke" "--$scenario"
done
mkdir -m 700 "$work/dialog-buttons"
OPTICBOOK4800_SIM_STATE_DIR="$work/dialog-buttons" OPTICBOOK4800_SIM_BUTTONS='2=color,3=delete,6=gray' \
    OPTICBOOK4800_SIM_BUTTON_LOG="$work/dialog-buttons.log" "$build/gui_smoke" --dialog-buttons
# Real POSIX signals during a deterministically blocked partial acquisition.
for signal in 1 2 15; do
    mkdir -m 700 "$work/signal-$signal"
    OPTICBOOK4800_SIM_STATE_DIR="$work/signal-$signal" OPTICBOOK4800_SIM_BUTTONS='' \
        OPTICBOOK4800_SIM_PREFIX_GATE="$work/signal-$signal-release" OPTICBOOK_TEST_SIGNAL="$signal" \
        "$build/gui_smoke" --signal-scan
done
