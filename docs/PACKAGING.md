# Debian package builds and installation

The `opticbook4800-book-scan` binary package uses the existing CMake install
rules and standard Debian tooling. Build on the target distribution or in a
matching environment. Qt 6.4 or newer is required. The initial package
version `0.1.68-1` corresponds to application version 0.1.68.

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

Release acceptance still requires an actual `.deb` build, inspection of the
payload and dependencies, ordinary-user desktop launch, preview/acquisition,
manual/adaptive lineart, TIFF output, and update/removal checks. The RPM
recipe and release automation are future work.
