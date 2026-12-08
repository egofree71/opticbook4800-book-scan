# Linux package builds and installation

The `opticbook4800-book-scan` binary package uses the existing CMake install
rules and standard Debian or RPM tooling. Build on the target distribution or in a
matching environment. Qt 6.4 or newer is required. The initial package
version `0.1.68-1` corresponds to application version 0.1.68 and is the
physical acceptance baseline. Packaging revision `0.1.68-2` adds desktop
metadata and RPM build-macro integration; subsequent CI fixes explicitly link
private libraries statically. The application version is unchanged.


## Automated package CI

In GitHub, open **Actions → Linux packages → Run workflow**, select `main`
and choose `deb13` first. `all` starts the seven independent x86-64 targets:
`deb12`, `deb13`, `ubuntu24.04`, `ubuntu26.04`, `fc44`, `fc45`, `suse.tw`.
Mint 22.x uses the Ubuntu 24.04 build; native Mint 22.3 acceptance of
the CI package is recorded in [Project state](PROJECT_STATE.md). Debian 12
and Fedora 44 are software-only candidates, not physically qualified platforms. The repositories are
currently private; push/PR events can appear in Actions, but package jobs are skipped.
Once public, pushes and pull requests to main run the full matrix.

Each GitHub-hosted Ubuntu runner pulls the target container and runs a
non-root native build. The same image ID starts a separate clean container
for installation checks, so build dependencies cannot mask missing runtime
libraries. No USB device, privileged container or self-hosted scanner runner
is used. The source checkout is read-only inside the containers. No cache, signing key or release write token is needed for independent builds.

The workflow uploads an artifact named `opticbook4800-book-scan-<target>`
with the tested binary plus `SHA256SUMS`, exact source SHA,
image digest, compiler, OS and package metadata for seven days. DEB versions
are suffixed in a disposable changelog (e.g. `0.1.68-2~deb13`); RPM releases
use `.fc44`, `.fc45` or `.suse.tw`. Application/source version and shared
changelog are unchanged. A distro-to-distro upgrade is not guaranteed to
select the new package automatically: install the correct target binary.
These are CI artifacts, not published releases. The mutable distribution
image tags and dependency repositories mean this records build provenance,
not a guarantee of bit-for-bit reproducible builds.

Every target runs unit and offline GUI tests using Qt offscreen. The Debian
13 reference target also validates AppStream metadata (modern developer
syntax). Installed-package checks cover the version, desktop files, Qt
startup without a scanner, reinstall, removal and reinstall.

Leave `driver_ref` empty for the first independent packaging run. After the
reviewed `egofree71/opticbook4800-sane` export exists, set the repository
Actions variable `CI_DRIVER_REF` to its exact 40-character commit SHA, or
provide `driver_ref` for a manual run. While the reviewed driver is private,
create an Actions secret `CI_DRIVER_READ_TOKEN` with read-only Contents
access to that repository only. The workflow does not access the research
repository; no secret is needed after the driver becomes public. With the
SHA set, all CTest simulation scenarios run. Without it they are explicitly
excluded; passing offline CI is not full frontend qualification. Paired fresh-
install and previous-release upgrade checks in CI, package linting and release publication remain pending. Native paired upgrade has
been exercised on Mint (see Project state).

All seven targets have passed across the initial run and corrected RPM reruns
(owner report, 8 December 2026; see Project state). Keep private CMake targets
explicitly static and reject RPM requirements on their DSOs. Tumbleweed test
images install fontconfig and DejaVu fonts for pixel-based GUI checks. Fedora's
unsigned reinstall exception applies only to local CI packages after SHA256
verification. Do not change the system signature policy.

## Build and install a DEB

```sh
sudo apt install build-essential debhelper dpkg-dev cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
dpkg-buildpackage -b -us -uc
```

Run the build as an ordinary user from the repository root. The package is
written to the parent directory; for amd64:

```sh
dpkg-deb -I ../opticbook4800-book-scan_0.1.68-2_amd64.deb
dpkg-deb -c ../opticbook4800-book-scan_0.1.68-2_amd64.deb
sudo apt install ../opticbook4800-book-scan_0.1.68-2_amd64.deb
```

Install the compatible backend separately (or supply both local `.deb` files
to APT together). The backend is recommended rather than required by the
package manager because a user may have installed the compatible driver
from source. It must nevertheless be present to scan. Install this frontend
before upgrading an old backend to the standard `Lineart` mode; the new
backend package declares incompatibility with Book Scan older than 0.1.68.
The frontend remains compatible with the legacy mode name, so no arbitrary
minimum backend package version is imposed. Runtime
shared-library dependencies are resolved by the Debian build tools; Qt
platform and image-format plugins are explicit dependencies, including TIFF.
No scanner access or group membership is managed by the frontend package.

The package installs the executable under `/usr/bin`, the desktop launcher
under `/usr/share/applications`, and both existing application icons in the
hicolor theme, plus AppStream metadata in `/usr/share/metainfo` for
software-center presentation. The metadata is licensed separately under
FSFAP, as recommended for catalog redistribution; the application remains
GPL-3.0-or-later. Start OpticBook 4800 Book Scan from the graphics menu, pin it
as a favorite, or create a desktop shortcut using the desktop environment.
The package does not write into any user's desktop or home directory.

If an older manual CMake install in `/usr/local` exists, inspect
`type -a opticbook4800-book-scan` and the old build's `install_manifest.txt`.
Retire only confirmed files of that old installation before testing the
package; do not delete the new package-owned `/usr` files. Do not combine
manual and package-managed installations in the same prefix.

```sh
sudo apt purge opticbook4800-book-scan
```

This removes package files, not scans or user settings. Package builds use
`BUILD_TESTING=OFF`; CI runs the unit/offline suite separately.
Only isolated simulation scenarios need the driver source. A successful
package build is not a substitute for tests or physical acceptance.

## Debian acceptance

See [Project state](PROJECT_STATE.md) for physical acceptance and CI results.
Cinnamon may temporarily show a generic gear after package installation despite
correct desktop/icon files. If needed under Cinnamon/X11, Alt+F2, `r`, Enter
(or log out and back in) refreshes the desktop. Do not restart it from package
scripts. Bash may retain a removed executable path; `hash -r` clears it.

## Build a binary RPM (Fedora or openSUSE)

Build on each target distribution, not on Mint and not in a newer unrelated
build environment. Use a committed checkout as an ordinary user. The helper
`bash tools/build_rpm.sh` builds the committed `HEAD` with `rpmbuild -bb` in a
private temporary directory, copies binary RPMs into `build/rpm/`, and
removes the temporary tree. It does not install or operate the scanner.
The version is taken from the RPM spec. The local source archive may contain
private development documents; never publish it or an SRPM from this tree.
Build all published packages from the reviewed public export instead.

Fedora build dependencies:

```sh
sudo dnf install git rpm-build gcc-c++ cmake cmake-rpm-macros make pkgconf-pkg-config sane-backends-devel qt6-qtbase-devel desktop-file-utils
bash tools/build_rpm.sh
```

openSUSE Tumbleweed build dependencies:

```sh
sudo zypper install git rpm-build gcc-c++ cmake make pkg-config sane-backends-devel qt6-widgets-devel desktop-file-utils
bash tools/build_rpm.sh
```

The spec requires Qt 6.4 or newer, uses the distribution's `%cmake`,
`%cmake_build` and `%cmake_install` macros and installs the same CMake payload
under `/usr`. RPM generates shared-library requirements; the platform GUI and
image-format packages are explicit distribution-specific requirements.
The build validates the installed `.desktop` file. Full CTest (including
isolated SANE simulation) is separate from the package build. Inspect the
actual output with `rpm -qpi FILE.rpm`, `rpm -qpl FILE.rpm` and
`rpm -qpR FILE.rpm`. Install the compatible backend and frontend together
with `sudo dnf install ./FILE.rpm ...` or `sudo zypper install ./FILE.rpm ...`
(using the actual filenames). To remove Book Scan use
`sudo dnf remove opticbook4800-book-scan` or
`sudo zypper remove opticbook4800-book-scan`. The application does not alter
user membership, scans or settings. Check launch, icon, image-format plugins
and acquisition on the target desktop. See Project state for RPM acceptance
and CI evidence. Graphical package-manager installation and final signed release acceptance are still pending.
