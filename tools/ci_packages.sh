#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Scanner-free CI: a non-root build, then a new runtime-only container.
set -euo pipefail
component=opticbook4800-book-scan

case "${2:-}" in
    deb12) image=debian:12; family=deb ;;
    deb13) image=debian:13; family=deb ;;
    ubuntu24.04) image=ubuntu:24.04; family=deb ;;
    ubuntu26.04) image=ubuntu:26.04; family=deb ;;
    fc44) image=fedora:44; family=fedora ;;
    fc45) image=fedora:45; family=fedora ;;
    suse.tw) image=opensuse/tumbleweed:latest; family=suse ;;
    *) echo 'Expected a supported CI target.' >&2; exit 2 ;;
esac
target=$2

# Host side: no Docker socket, host USB, privileged mode or secrets in guests.
if [[ $1 == run ]]; then
    source=$(cd "$(dirname "$0")/.." && pwd)
    workspace=$(dirname "$source")
    output="$workspace/ci-output"
    mkdir "$output"
    docker pull --platform linux/amd64 "$image"
    image_id=$(docker image inspect --format '{{.Id}}' "$image")
    docker image inspect --format '{{json .RepoDigests}}' "$image" > "$output/container-image.txt"
    mounts=(--mount "type=bind,src=$source,dst=/source,readonly"
            --mount "type=bind,src=$output,dst=/output")
    if [[ -d "$workspace/driver/.git" ]]; then
        mounts+=(--mount "type=bind,src=$workspace/driver,dst=/driver-source,readonly")
    fi
    docker run --rm --platform linux/amd64 "${mounts[@]}" "$image_id" \
        bash /source/tools/ci_packages.sh build "$target"
    # Fresh instance of the identical base image; no compilers or development
    # packages from the build can hide missing runtime dependencies.
    docker run --rm --platform linux/amd64 \
        --mount "type=bind,src=$source,dst=/source,readonly" \
        --mount "type=bind,src=$output,dst=/output,readonly" \
        "$image_id" bash /source/tools/ci_packages.sh smoke "$target"
    (cd "$output" && sha256sum --check SHA256SUMS)
    exit 0
fi

# Cross-install the exact reference package in a clean runtime environment.
if [[ $1 == cross ]]; then
    source=$(cd "$(dirname "$0")/.." && pwd)
    workspace=$(dirname "$source")
    output="$workspace/original"
    (cd "$output" && sha256sum --strict --check SHA256SUMS)
    docker pull --platform linux/amd64 "$image"
    image_id=$(docker image inspect --format '{{.Id}}' "$image")
    docker image inspect --format '{{json .RepoDigests}}' "$image"
    if [[ $target == deb13 || $target == suse.tw ]]; then
        # Keep source-level coverage with newer Qt, without another package.
        mounts=(--mount "type=bind,src=$source,dst=/source,readonly")
        if [[ -d "$workspace/driver/.git" ]]; then
            mounts+=(--mount "type=bind,src=$workspace/driver,dst=/driver-source,readonly")
        fi
        docker run --rm --platform linux/amd64 "${mounts[@]}" "$image_id" \
            bash /source/tools/ci_packages.sh check "$target"
    fi
    docker run --rm --platform linux/amd64 \
        --mount "type=bind,src=$source,dst=/source,readonly" \
        --mount "type=bind,src=$output,dst=/output,readonly" \
        "$image_id" bash /source/tools/ci_packages.sh smoke "$target"
    (cd "$output" && sha256sum --strict --check SHA256SUMS)
    exit 0
fi

[[ $(id -u) == 0 && -f /.dockerenv ]] || {
    echo 'The build, check and smoke phases must run inside a disposable Docker container.' >&2
    exit 1
}
# Never give a CI container access to the physical scanner.
[[ ! -e /dev/bus/usb ]] || { echo 'Unexpected USB device access' >&2; exit 1; }
export DEBIAN_FRONTEND=noninteractive
install_deps() {
    case $family in
        deb) apt-get update; apt-get install -y --no-install-recommends "$@" ;;
        fedora) dnf -y install "$@" ;;
        suse) zypper --non-interactive install --no-recommends "$@" ;;
    esac
}

# Native package builds and GUI tests run as an ordinary account.
as_user() { runuser -u ciuser -- "$@"; }
make_user() { useradd -U -m -s /bin/bash ciuser; }

build_package() {
    cd /work/source
    case $family in
        deb)
            # Change only the disposable CI changelog, not the repository.
            local version
            version=$(dpkg-parsechangelog -S Version)
            as_user python3 - "$version" "$target" <<'PY'
from pathlib import Path
import sys
p = Path('debian/changelog')
text = p.read_text()
header, rest = text.split('\n', 1)
old = '(' + sys.argv[1] + ')'
assert header.count(old) == 1
p.write_text(header.replace(old, '(' + sys.argv[1] + '~' + sys.argv[2] + ')') + '\n' + rest)
PY
            as_user dpkg-buildpackage -b -us -uc -j2
            local packages=(/work/"${component}"_*_amd64.deb)
            ;;
        *)
            # Explicit target suffix, including Tumbleweed (which has no dist by default).
            printf '%%dist .%s\n' "$target" > /home/ciuser/.rpmmacros
            chown ciuser /home/ciuser/.rpmmacros
            as_user bash tools/build_rpm.sh
            local packages=(build/rpm/"${component}"-*".${target}.x86_64.rpm")
            ;;
    esac
    [[ ${#packages[@]} == 1 && -f ${packages[0]} ]]
    if [[ $family == deb ]]; then
        [[ $(dpkg-deb -f "${packages[0]}" Package) == "$component" ]]
        [[ $(dpkg-deb -f "${packages[0]}" Version) == *"~$target" ]]
        dpkg-deb -f "${packages[0]}" > /output/package-metadata.txt
    else
        [[ $(rpm -qp --queryformat '%{NAME}' "${packages[0]}") == "$component" ]]
        [[ $(rpm -qp --queryformat '%{RELEASE}' "${packages[0]}") == *".$target" ]]
        rpm -qpi "${packages[0]}" > /output/package-metadata.txt
        rpm -qpR "${packages[0]}" > /output/package-requires.txt
        # Private CMake targets must not become uninstalled runtime libraries.
        if grep -E '^lib(scanner_core|page_core|scanner_ui)\.so' /output/package-requires.txt; then
            echo 'Unexpected shared-library dependency on a private Book Scan target.' >&2
            return 1
        fi
    fi
    install -m 0644 "${packages[0]}" /output/
}

if [[ $1 == build || $1 == check ]]; then
    [[ $1 != check || $target == deb13 || $target == suse.tw ]] || exit 2
    case $family in
        deb) install_deps git ca-certificates build-essential debhelper dpkg-dev pkg-config python3 util-linux passwd binutils cmake qt6-base-dev libsane-dev qt6-image-formats-plugins qt6-qpa-plugins desktop-file-utils ;;
        fedora) install_deps git ca-certificates rpm-build gcc-c++ gcc make pkgconf-pkg-config python3 util-linux shadow-utils findutils coreutils binutils cmake cmake-rpm-macros qt6-qtbase-devel sane-backends-devel qt6-qtimageformats desktop-file-utils ;;
        suse) install_deps git ca-certificates rpm-build gcc-c++ gcc make pkg-config python3 util-linux shadow findutils coreutils binutils cmake qt6-widgets-devel qt6-test-devel sane-backends-devel qt6-imageformats desktop-file-utils fontconfig dejavu-fonts ;;
    esac
    if [[ $target == deb13 ]]; then install_deps appstream; fi
    make_user
    mkdir -p /work/source
    cp -a /source/. /work/source/
    chown -R ciuser:ciuser /work
    cd /work/source
    # Check out exactly the input commit (the RPM helper archives HEAD).
    if [[ $1 == build ]]; then
        as_user git rev-parse HEAD | tee /output/source-commit.txt
        cp /etc/os-release /output/build-os-release.txt
        g++ --version > /output/compiler.txt
    fi
    # No simulation is silently claimed when the separate driver is absent.
    simulation=()
    if [[ -d /driver-source/.git ]]; then
        mkdir /work/driver
        cp -a /driver-source/. /work/driver/
        chown -R ciuser:ciuser /work/driver
        if [[ $1 == build ]]; then
            as_user git -C /work/driver rev-parse HEAD | tee /output/simulation-driver-commit.txt
        fi
        simulation=(-DOPTICBOOK4800_SIMULATION_DRIVER=/work/driver)
    fi
    # Tumbleweed's minimal image omits recommended desktop fonts. Pixel-based
    # GUI tests need real glyphs, not a fontless offscreen environment.
    if [[ $family == suse ]]; then
        font_file=$(as_user fc-match --format '%{file}' sans-serif)
        [[ -n $font_file ]] && as_user test -r "$font_file"
        printf 'Offscreen test font: %s\n' "$font_file"
    fi
    as_user cmake -S . -B /tmp/bookscan-build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release "${simulation[@]}"
    as_user cmake --build /tmp/bookscan-build --parallel 2
    if (( ${#simulation[@]} )); then
        as_user ctest --test-dir /tmp/bookscan-build --output-on-failure
    else
        as_user ctest --test-dir /tmp/bookscan-build --output-on-failure -LE simulation
        echo 'Driver integration tests not selected; independent Book Scan tests completed.'
    fi
    desktop-file-validate resources/opticbook4800-book-scan.desktop
    if [[ $target == deb13 ]]; then
        appstreamcli validate --no-net resources/*.metainfo.xml
    fi
    if [[ $1 == check ]]; then exit 0; fi
    build_package
    if [[ $family == deb ]]; then
        (cd /output && sha256sum -- *.deb > SHA256SUMS)
    else
        (cd /output && sha256sum -- *.rpm > SHA256SUMS)
    fi
    exit 0
fi

[[ $1 == smoke ]] || { echo 'Expected run, cross, build, check or smoke.' >&2; exit 2; }
case $family in
    deb)
        apt-get update
        package=(/output/"${component}"_*_amd64.deb)
        install_package() { apt-get install -y "$@"; }
        reinstall_package() { apt-get install -y --reinstall "$@"; }
        remove_package() { dpkg --purge "$component"; }
        ;;
    fedora)
        package=(/output/"${component}"-*.x86_64.rpm)
        install_package() { dnf -y install "$@"; }
        # The unsigned local CI package has already passed its SHA256 check.
        reinstall_package() { rpm -U --replacepkgs --nosignature "$@"; }
        remove_package() { rpm -e "$component"; }
        ;;
    suse)
        package=(/output/"${component}"-*.x86_64.rpm)
        # Explicit exception for these unsigned internal CI artifacts only.
        install_package() { zypper --non-interactive install --allow-unsigned-rpm "$@"; }
        reinstall_package() { rpm -U --replacepkgs "$@"; }
        remove_package() { rpm -e "$component"; }
        ;;
esac
[[ ${#package[@]} == 1 && -f ${package[0]} ]]
(cd /output && sha256sum --check SHA256SUMS)
install_package "${package[0]}"
# Install test-account helpers only after the package dependency transaction.
case $family in
    deb) install_deps util-linux passwd ;;
    fedora) install_deps util-linux shadow-utils ;;
    suse) install_deps util-linux shadow ;;
esac
make_user
check_install() {
    [[ -x /usr/bin/opticbook4800-book-scan ]]
    [[ -f /usr/share/applications/opticbook4800-book-scan.desktop ]]
    [[ -f /usr/share/metainfo/io.github.egofree71.opticbook4800_book_scan.metainfo.xml ]]
    local expected actual
    if [[ $family == deb ]]; then
        expected=$(dpkg-deb -f "${package[0]}" Version)
        [[ $(dpkg-query -W -f='${Version}' "$component") == "$expected" ]]
        # The native metadata keeps the reference suffix on every target.
        expected=${expected%~deb12}
        expected=${expected%-*}
    else
        [[ $(rpm -q --queryformat '%{VERSION}-%{RELEASE}' "$component") == $(rpm -qp --queryformat '%{VERSION}-%{RELEASE}' "${package[0]}") ]]
        expected=$(rpm -qp --queryformat '%{VERSION}' "${package[0]}")
    fi
    actual=$(as_user opticbook4800-book-scan --version)
    printf '%s\n' "$actual"
    [[ $actual == "OpticBook 4800 Book Scan $expected" ]] || {
        echo "Installed Book Scan version does not match package upstream version $expected." >&2
        return 1
    }
    # Offscreen launch checks the installed Qt plugins and dynamic libraries.
    # A normal timeout means the GUI stayed alive without a scanner.
    local status=0
    as_user env QT_QPA_PLATFORM=offscreen timeout -k 10s 5s opticbook4800-book-scan || status=$?
    [[ $status == 124 ]]
}
check_install
reinstall_package "${package[0]}"
check_install
remove_package
[[ ! -e /usr/bin/opticbook4800-book-scan ]]
install_package "${package[0]}"
check_install
