#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Philippe De Pol
# SPDX-License-Identifier: GPL-3.0-or-later

# Run only against the driver's isolated, synthetic backend, never the installed scanner.
set -euo pipefail
script=$(realpath "$0")
root=$(cd "$(dirname "$script")/.." && pwd)

# The same manifest drives CTest registration, individual runs and full suites.
offline_scenarios=(startup-no-backend close-about close-jpeg close-tiff close-folder restore-crop destroy-visible)
simulation_scenarios=(
    startup-offline-close startup-wake standby-lifecycle cold-direct standby-disarm-fault
    standby-legacy-cold startup-open-error startup-dialog-error scanner gui
    manual-preview-cancel manual-preview-close resume-session manual-preview-fault
    legacy-threshold legacy-default-threshold persisted-manual persisted-automatic
    legacy-tone persisted-tone minimum-crop output-settings startup-signals destination-check frame-parameters literal-retry
    settings-preview-cancel settings-preview-fault settings-preview-close
    buttons cancel-inflight fault power close-scan close-save
    progressive progressive-fault return-success late-cycle-error progressive-quarter
    close-settings close-overwrite dialog-poll-error dialog-buttons signal-1 signal-2 signal-15
)

contains() {
    local wanted=$1 name
    shift
    for name in "$@"; do [[ $name == "$wanted" ]] && return 0; done
    return 1
}

simulation_library() {
    local driver
    driver=$(realpath -e "$1") || return 1
    [[ -d $driver ]] || { echo "Simulation driver must be a directory: $driver" >&2; return 1; }
    printf '%s/build/simulation/libsane-opticbook4800.so.1\n' "$driver"
}

prepare() {
    [[ -n $1 ]] || { echo "Simulation driver path not configured"; return 77; }
    local lib driver
    lib=$(simulation_library "$1")
    # Build once per preparation, even if an older simulation library exists.
    # An incremental source update must not silently exercise the old backend.
    driver=$(realpath -e "$1")
    (cd "$driver" && ./tools/build_sane_backend.sh --simulation)
    [[ -f $lib ]] || { echo "Simulation library missing: $lib" >&2; return 1; }
}

run_scenario() {
    local scenario=$1 driver=$2 build lib executable
    build=$(realpath -e "$3")
    local -a args=()
    if contains "$scenario" "${offline_scenarios[@]}"; then
        executable="$build/gui_smoke"
        args=("--$scenario")
    elif contains "$scenario" "${simulation_scenarios[@]}"; then
        [[ -n $driver ]] || { echo "Simulation driver path not configured"; return 77; }
        lib=$(simulation_library "$driver")
        [[ -f $lib ]] || { echo "Run --prepare before this scenario: $lib missing" >&2; return 1; }
        executable="$build/gui_smoke"
        case "$scenario" in
            scanner) executable="$build/scanner_smoke" ;;
            gui) ;;
            signal-*) args=(--signal-scan) ;;
            *) args=("--$scenario") ;;
        esac
    else
        echo "Unknown test scenario: $scenario" >&2
        return 2
    fi
    [[ -x $executable ]] || { echo "Build the application with BUILD_TESTING=ON first." >&2; return 1; }

    # Independent process, settings, backend journal/lock, power flags and
    # output paths for every scenario, including concurrent CTest workers.
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    mkdir -m 700 "$work/driver-state" "$work/state" "$work/config" "$work/data" "$work/cache" "$work/runtime" "$work/tmp"
    export TMPDIR="$work/tmp" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data"
    export XDG_CACHE_HOME="$work/cache" XDG_STATE_HOME="$work/state" XDG_RUNTIME_DIR="$work/runtime"
    export SANE_CONFIG_DIR="$work" QT_QPA_PLATFORM=offscreen
    # Do not inherit a caller's fault, power file, gate, or shared log.
    local variable
    for variable in ${!OPTICBOOK4800_SIM_@}; do unset "$variable"; done
    unset OPTICBOOK_TEST_SIGNAL
    export OPTICBOOK4800_SIM_STATE_DIR="$work/driver-state" OPTICBOOK4800_SIM_BUTTONS=''
    if [[ -n ${lib:-} ]]; then
        printf 'opticbook4800\n' > "$work/dll.conf"
        export LD_LIBRARY_PATH="$(dirname "$lib")${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        export OPTICBOOK_TEST_STANDBY=1
    else
        : > "$work/dll.conf"
    fi

    case "$scenario" in
        startup-offline-close|startup-wake|startup-dialog-error)
            printf 'off' > "$work/power.flag"
            export OPTICBOOK4800_SIM_POWER_FILE="$work/power.flag"
            ;;
        standby-lifecycle|settings-preview-fault|power)
            printf 'on' > "$work/power.flag"
            export OPTICBOOK4800_SIM_POWER_FILE="$work/power.flag"
            ;;
        scanner)
            printf 'on 0' > "$work/power.flag"
            export OPTICBOOK4800_SIM_POWER_FILE="$work/power.flag"
            ;;
    esac
    case "$scenario" in
        startup-wake) export OPTICBOOK4800_SIM_BUTTONS='1=color' ;;
        scanner|buttons) export OPTICBOOK4800_SIM_BUTTONS='8=color,16=gray,24=bw,32=delete' ;;
        dialog-buttons)
            export OPTICBOOK4800_SIM_BUTTONS='2=color,3=delete,6=gray'
            export OPTICBOOK4800_SIM_BUTTON_LOG="$work/buttons.log"
            ;;
    esac
    case "$scenario" in
        manual-preview-cancel|manual-preview-close|resume-session|startup-signals|destination-check|settings-preview-cancel|settings-preview-close|cancel-inflight|close-scan)
            export OPTICBOOK4800_SIM_FIRST_MAIN_BULK_MS=500 ;;
        manual-preview-fault|fault) export OPTICBOOK4800_SIM_FAULT=main-disconnect:1 ;;
        late-cycle-error) export OPTICBOOK4800_SIM_FAULT=return-fail:1 ;;
        progressive|progressive-fault|progressive-quarter|signal-*)
            export OPTICBOOK4800_SIM_PREFIX_GATE="$work/release"
            ;;
    esac
    if [[ $scenario == progressive-fault ]]; then export OPTICBOOK4800_SIM_PREFIX_FAULT=1; fi
    if [[ $scenario == signal-* ]]; then export OPTICBOOK_TEST_SIGNAL="${scenario#signal-}"; fi
    timeout --kill-after=5s 60s "$executable" "${args[@]}"
}

run_suite() {
    local driver=$1 build=$2 scenario failures=0 result
    shift 2
    for scenario in "$@"; do
        echo "Running $scenario"
        # A fresh shell preserves set -e and isolates each scenario, even
        # when the caller asks to continue after a failed test.
        if bash "$script" --run "$scenario" "$driver" "$build"; then
            echo "PASS $scenario"
        else
            result=$?
            echo "FAIL $scenario (exit $result)" >&2
            ((failures+=1))
        fi
    done
    echo "$(($#-failures))/$# scenarios passed"
    [[ $failures == 0 ]]
}

case "${1:-}" in
    --list)
        case "${2:-}" in
            offline) printf '%s\n' "${offline_scenarios[@]}" ;;
            simulation) printf '%s\n' "${simulation_scenarios[@]}" ;;
            *) exit 2 ;;
        esac
        ;;
    --prepare)
        prepare "${2:-}"
        ;;
    --run)
        [[ $# == 4 ]] || exit 2
        run_scenario "$2" "$3" "$4"
        ;;
    --offline)
        run_suite "" "${2:-$root/build}" "${offline_scenarios[@]}"
        ;;
    *)
        if [[ ${1:-} == --ctest ]]; then
            shift
            [[ -n ${1:-} ]] || { echo "Simulation driver path not configured"; exit 77; }
        fi
        if [[ $# -lt 1 || $# -gt 2 ]]; then
            echo "Usage: $0 /path/to/opticbook4800-linux [application-build-directory]" >&2
            exit 2
        fi
        prepare "$1"
        run_suite "$1" "${2:-$root/build}" "${simulation_scenarios[@]}"
        ;;
esac
