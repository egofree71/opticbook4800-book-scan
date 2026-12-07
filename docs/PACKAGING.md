# Linux package builds and installation

The `opticbook4800-book-scan` binary package uses the existing CMake install
rules and standard Debian or RPM tooling. Build on the target distribution or in a
matching environment. Qt 6.4 or newer is required. The initial package
version `0.1.68-1` corresponds to application version 0.1.68.

## Build and install a DEB

```sh
sudo apt install build-essential debhelper dpkg-dev cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
dpkg-buildpackage -b -us -uc
```

Run the build as an ordinary user from the repository root. The package is
written to the parent directory; for amd64:

```sh
dpkg-deb -I ../opticbook4800-book-scan_0.1.68-1_amd64.deb
dpkg-deb -c ../opticbook4800-book-scan_0.1.68-1_amd64.deb
sudo apt install ../opticbook4800-book-scan_0.1.68-1_amd64.deb
```

Install the compatible backend separately (or supply both local `.deb` files
to APT together). The backend is recommended rather than required by the
package manager because a user may have installed the compatible driver
from source. It must nevertheless be present to scan. Install this frontend
before upgrading an old backend to the standard `Lineart` mode. Runtime
shared-library dependencies are resolved by the Debian build tools; Qt
platform and image-format plugins are explicit dependencies, including TIFF.
No scanner access or group membership is managed by the frontend package.

The package installs the executable under `/usr/bin`, the desktop launcher
under `/usr/share/applications`, and both existing application icons in the
hicolor theme. Start OpticBook 4800 Book Scan from the graphics menu, pin it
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

This removes package files, not scans or user settings. The package build
uses `BUILD_TESTING=OFF` because the full GUI and isolated SANE simulation
suite requires the backend source tree. Run the existing documented CTest
procedure separately before release; a successful package build is not a
substitute for it.

## Debian acceptance

On 7 December 2026, the owner built and inspected the `0.1.68-1` amd64 DEB
on Linux Mint. APT installation, menu launch, physical scan, reinstall,
purge, reinstall and final normal/cancelled acquisition succeeded. The
executable disappeared on purge (Bash's cached path cleared with `hash -r`).
The Cinnamon menu temporarily showed a generic gear after installation and
reinstallation. The launcher and both hicolor icons were installed correctly;
forcing the GTK icon cache alone did not resolve it. Restarting Cinnamon did.
If necessary under Cinnamon/X11, use Alt+F2, enter `r`, then press Enter (or
log out and back in). Do not restart the desktop from a package script.
The specific package smoke test did not separately exercise every image
format or scan mode; the existing application qualification remains relevant.
RPM validation and automated release builds remain pending.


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
sudo dnf install git rpm-build gcc-c++ cmake make pkgconf-pkg-config sane-backends-devel qt6-qtbase-devel desktop-file-utils
bash tools/build_rpm.sh
```

openSUSE Tumbleweed build dependencies:

```sh
sudo zypper install git rpm-build gcc-c++ cmake make pkg-config sane-backends-devel qt6-widgets-devel desktop-file-utils
bash tools/build_rpm.sh
```

The spec requires Qt 6.4 or newer and installs the same CMake payload under
`/usr`. RPM generates shared-library requirements; the platform GUI and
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
and acquisition on the target desktop. No real RPM build or installation has
been executed yet; the recipe is a candidate pending distribution testing.
