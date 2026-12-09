#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Private packaging experiment only. Run in disposable, scanner-free containers.
set -euo pipefail
[[ $(id -u) == 0 && -f /.dockerenv && ! -e /dev/bus/usb ]] || {
    echo 'Requires a disposable Docker container without USB devices.' >&2; exit 1;
}
export DEBIAN_FRONTEND=noninteractive

# Report all missing plugins together, at the source, staging and final-image
# boundaries. Qt discovers these dynamically rather than through ELF NEEDED.
required_qt_plugins=(platforms/libqxcb.so platforms/libqoffscreen.so
    imageformats/libqjpeg.so imageformats/libqtiff.so)
check_qt_plugins() {
    local root=$1 plugin_path found missing=0
    for plugin_path in "${required_qt_plugins[@]}"; do
        found=$(find "$root" -path "*/$plugin_path"             \( -type f -o -type l \) -print -quit)
        if [[ -z $found || ! -f $found ]]; then
            printf 'Missing required Qt plugin in %s: %s\n' "$root" "$plugin_path" >&2
            missing=1
        fi
    done
    return "$missing"
}

if [[ ${1:-} == build ]]; then
    apt-get -o Acquire::Retries=3 update
    apt-get install -y --no-install-recommends build-essential cmake pkg-config \
        qt6-base-dev qt6-svg-dev qt6-qpa-plugins qt6-image-formats-plugins \
        qt6-wayland qmake6 libsane-dev ca-certificates curl file patchelf \
        desktop-file-utils libfuse2
    # Fail early if the build environment lacks a required Qt plugin.
    check_qt_plugins "$(qmake6 -query QT_INSTALL_PLUGINS)"
    work=$(mktemp -d)
    cd "$work"
    cmake -S /source -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
        -DCMAKE_INSTALL_PREFIX=/usr
    cmake --build build --parallel 2
    DESTDIR="$work/AppDir" cmake --install build
    app=opticbook4800-book-scan
    version=$("$work/AppDir/usr/bin/$app" --version)
    printf '%s\n' "$version" | tee /output/application-version.txt
    version=${version#OpticBook 4800 Book Scan }
    [[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
    # Fixed tool releases, not continuously changing 'latest' URLs.
    deploy=linuxdeploy-x86_64.AppImage
    plugin=linuxdeploy-plugin-qt-x86_64.AppImage
    curl --fail --location --retry 3 --proto '=https' -o "$deploy" \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/$deploy"
    printf '%s  %s\n' c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d "$deploy" | sha256sum --check
    curl --fail --location --retry 3 --proto '=https' -o "$plugin" \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/$plugin"
    # Plugin's fixed release digest could not be independently retrieved in
    # preparation. Record the downloaded hash; review before any public use.
    sha256sum "$deploy" "$plugin" > /output/tool-sha256.txt
    chmod +x "$deploy" "$plugin"
    export APPIMAGE_EXTRACT_AND_RUN=1 QMAKE=/usr/bin/qmake6 EXTRA_QT_MODULES=svg
    # The Qt deployer includes xcb by default; offscreen is opt-in and
    # required for scanner-free CI. Let it deploy the plugin's dependencies.
    export EXTRA_PLATFORM_PLUGINS=libqoffscreen.so
    # Host SANE dynamically loads a host-built backend. Never shadow its
    # C/C++ runtime or low-level USB/udev libraries with our older copies.
    excludes=()
    host_matches=()
    for pattern in 'libsane*' 'libusb-1.0*' 'libudev*' 'libsystemd*' \
        'libstdc++.so*' 'libgcc_s.so*' 'libc.so*' 'libm.so*' \
        'libpthread.so*' 'libdl.so*' 'librt.so*' 'ld-linux*'; do
        excludes+=(--exclude-library "$pattern")
        if (( ${#host_matches[@]} )); then host_matches+=(-o); fi
        host_matches+=(-name "$pattern")
    done
    "./$deploy" --appdir AppDir --executable "AppDir/usr/bin/$app" \
        --desktop-file "AppDir/usr/share/applications/$app.desktop" \
        --icon-file "AppDir/usr/share/icons/hicolor/96x96/apps/$app.png" \
        "${excludes[@]}"
    # This pinned Qt plugin has no --exclude-library option. It can copy
    # host dependencies itself, so remove those copies before packaging.
    "./$plugin" --appdir AppDir
    check_qt_plugins AppDir
    echo 'Removing any bundled host libraries introduced by the Qt plugin:'
    find AppDir \( -type f -o -type l \) \( "${host_matches[@]}" \) -print -delete
    # No physical backend, SANE config, or host-runtime shadowing in the image.
    cp /etc/os-release /output/build-os-release.txt
    export VERSION="$version" ARCH=x86_64
    "./$deploy" --appdir AppDir "${excludes[@]}" --output appimage
    shopt -s nullglob
    images=(./*.AppImage)
    result=()
    for f in "${images[@]}"; do
        case $(basename "$f") in "$deploy"|"$plugin") ;; *) result+=("$f");; esac
    done
    [[ ${#result[@]} == 1 ]]
    # Verify the final image payload rather than just the intermediate AppDir.
    "${result[0]}" --appimage-extract > /dev/null
    # Library-name patterns apply to files and symlinks, not documentation
    # directories (e.g. usr/share/doc/libsystemd0). SANE configuration is
    # forbidden independently, including a directory named sane.d.
    forbidden=$(find squashfs-root \
        \( \( \( -type f -o -type l \) \( "${host_matches[@]}" \) \) \
        -o -name 'sane.d' \) -print)
    [[ -z $forbidden ]] || { printf 'Unexpected bundled host files:\n%s\n' "$forbidden" >&2; exit 1; }
    check_qt_plugins squashfs-root
    find squashfs-root -type f -o -type l | sort > /output/appdir-files.txt
    install -m 0755 "${result[0]}" "/output/BookScan-$version-x86_64.AppImage"
    (cd /output && sha256sum -- *.AppImage > SHA256SUMS)
    exit 0
fi

[[ ${1:-} == smoke ]] || { echo 'Expected build or smoke.' >&2; exit 2; }
# Install only native SANE and basic system/runtime graphics libraries, not Qt.
case ${2:-} in
    debian|ubuntu)
        apt-get -o Acquire::Retries=3 update
        # Minimal containers lack some desktop libraries excluded by linuxdeploy.
        apt-get install -y --no-install-recommends libsane1 libstdc++6 libgl1 \
            libegl1 libglx0 libopengl0 libx11-6 libharfbuzz0b libsm6 libice6 \
            fontconfig fonts-dejavu-core passwd
        ;;
    fedora)
        # runuser belongs to util-linux, not shadow-utils, on Fedora.
        dnf -y install sane-backends-libs libstdc++ libglvnd-glx libglvnd-egl \
            libglvnd-opengl libX11 libSM libICE fontconfig dejavu-sans-fonts \
            shadow-utils util-linux
        ;;
    arch)
        pacman -Syu --noconfirm --needed sane gcc-libs libglvnd libx11 \
            fontconfig ttf-dejavu shadow
        ;;
    *) echo 'Unsupported smoke family.' >&2; exit 2 ;;
esac
(cd /output && sha256sum --check SHA256SUMS)
shopt -s nullglob
images=(/output/*.AppImage)
[[ ${#images[@]} == 1 ]]
useradd -m -s /bin/bash ciuser
# No scanner, no existing profile, and no accidental use of system Qt plugins.
work=$(mktemp -d)
chown ciuser "$work"
runuser -u ciuser -- mkdir -m 700 "$work/config" "$work/runtime" "$work/sane"
runuser -u ciuser -- touch "$work/sane/dll.conf"
# Artifact ZIP download may discard executable permissions; copy into a private
# disposable directory rather than changing the tested artifact.
install -m 0755 "${images[0]}" "$work/BookScan.AppImage"
common=(runuser -u ciuser -- env APPIMAGE_EXTRACT_AND_RUN=1 QT_QPA_PLATFORM=offscreen
    XDG_CONFIG_HOME="$work/config" XDG_RUNTIME_DIR="$work/runtime" SANE_CONFIG_DIR="$work/sane")
actual=$("${common[@]}" "$work/BookScan.AppImage" --version)
[[ $actual == "$(cat /output/application-version.txt)" ]]
status=0
"${common[@]}" LD_DEBUG=libs SANE_DEBUG_DLL=4 timeout -k 10s 15s \
    "$work/BookScan.AppImage" > "$work/runtime.log" 2>&1 || status=$?
# A live GUI with no scanner should stay open until the test timeout.
if [[ $status != 124 ]]; then tail -120 "$work/runtime.log"; exit 1; fi
# The app must actually initialize native libsane and its bundled Qt. This
# checks loader provenance, not the physical scanner or image acquisition.
grep -E 'calling init: .*/libsane\.so\.1([[:space:]]|$)' "$work/runtime.log" | tee "$work/sane-loaded.txt"
if grep -E 'AppDir|appimage_extracted|\.mount_|/tmp/' "$work/sane-loaded.txt"; then
    echo 'Unexpected non-system SANE loader.' >&2; exit 1
fi
grep -E 'calling init: .*/libQt6Core\.so\.6' "$work/runtime.log" | tee "$work/qt-loaded.txt"
grep -E 'appimage_extracted|\.mount_|/tmp/' "$work/qt-loaded.txt"
grep -E 'calling init: .*/libqoffscreen\.so' "$work/runtime.log"
echo "AppImage smoke OK: ${2:-}"
