# Linux package builds and installation

The `opticbook4800-book-scan` package uses CMake and native Debian/RPM
packaging. Qt 6.4 or newer is required. Application version 0.1.68 is
unchanged; packaging revision `0.1.68-3` is the mutualization candidate.
The earlier per-distribution packages passed representative acceptance
(see [Project state](PROJECT_STATE.md)); the new reference binaries are
not yet qualified.

## Automated package CI

Open **Actions → Linux packages → Run workflow**, select `main` and
`all` to build both reference packages and exercise seven x86-64 targets.
A single target builds the appropriate reference package and, if needed,
installs it on the selected distribution.

| Reference build | Validation targets |
| --- | --- |
| Debian 12 (`deb12`) DEB | Debian 12/13, Ubuntu 24.04/26.04 |
| Fedora 44 (`fc44`) RPM | Fedora 44/45, openSUSE Tumbleweed |

Mint 22.x uses the same DEB as Ubuntu 24.04. Private CI is manual; once
public, pushes and pull requests to main run the full matrix. Each reference
build runs non-root in a container, followed by installation in a fresh
container of the same image ID. The other five targets retrieve the reference
artifact from the same run, verify commit and SHA-256 and mount it read-only
without rebuilding it. No physical USB, privileged container or signing key
is used. Runtime-only checks verify package metadata, application version,
desktop files, offscreen startup, reinstall, removal and reinstall. The
reference package suffix (`~deb12` / `.fc44`) remains in native metadata;
release download filenames omit it without changing the bytes.

Reference builds run unit and offline GUI tests. Debian 13 and Tumbleweed
also run source-level tests in a separate development container, preserving
coverage with newer Qt; Debian 13 validates AppStream metadata and Tumbleweed
installs real fonts for pixel-based GUI tests. The other cross targets test
the installed reference binary only. Private CMake targets remain static;
Fedora's unsigned CI-only reinstall exception follows checksum verification.
No global signature policy is changed. Artifacts include build image, OS,
compiler, commit, package metadata and SHA256SUMS for seven days. Mutable
image tags and repositories record provenance, not reproducible builds.

The DEB uses automatically generated Qt shared-library dependencies and
relies on compatible packages/provides in newer distributions. The RPM uses
boolean alternatives for Fedora/openSUSE Qt GUI and image-format package
names. Dependency resolution, especially the t64 aliases and the RPM
alternatives, passed hosted **Linux packages #23** on 9 December 2026
(commit `5f4920b`, all seven jobs successful, 8m 12s; owner screenshot).
This does not establish physical acceptance or simulation qualification.

Leave `driver_ref` empty for an independent packaging run. To enable
simulation manually, supply the exact 40-character driver commit SHA at dispatch.
`Prepare release` instead resolves the published driver automatically.
The default driver repository is `egofree71/opticbook4800-sane`. While Book
Scan is private, `CI_DRIVER_REPOSITORY` may select a private test driver
repository (owner/name); `CI_DRIVER_READ_TOKEN` must have read-only Contents
access to that repository only. Public CI ignores the override and private
token. All source-test jobs execute simulation if configured; otherwise they
explicitly exclude it. Cross-installation checks verify the reference artifact's
simulation commit when selected. The installed-binary startup checks do not
require an installed hardware backend; paired package smoke with the actual
backend, graphical desktop and physical acquisition remain separate checks.

AppImage is an experimental fallback, not a release asset. Keep its existing
manual probe only until the native mutualization decision is confirmed;
archive it rather than maintain a parallel distribution path if successful.

When a reference reaches end of support, review the reference images and
matrix expressions in `packages.yml`, `TARGETS` and filename checks in the
collector/tests, and the documented native suffixes. Revalidate the entire
matrix. Existing releases need not be rebuilt merely because a reference
image is retired.

## Draft releases

Open **Actions → Prepare release → Run workflow**, select the reviewed
source branch and click **Run workflow**. Public releases require `main`.
The tag is derived from `debian/changelog`, including the packaging revision
(`~pre` becomes `-pre` in the Git tag), and shown in the run summary. No
manual version, tag or CLI command is needed. Ordinary **Linux packages**
runs and pushed tags do not create releases.

Before preparing Book Scan, publish a verified driver release (a published
prerelease is sufficient). For private testing, configure the repository
override and read-only token once, as described above. No `CI_DRIVER_REF`
repository variable is needed; any old value is ignored by both workflows
and may be deleted.

The validation job selects the most recently published driver release by
`published_at`, including prereleases but excluding drafts. It resolves the
release's lightweight tag to an exact commit and checks that commit against
its `source-commit.txt` asset. If there is no published release, the API is
unavailable, or the tag and provenance disagree, preparation stops before
building; it never falls back to `main` or an older release. Both reference
builds and the two additional source-test jobs execute simulation with the
same fixed SHA, even if another driver release appears during the run.
The run summary and final `source-commit.txt` identify the simulation
repository, release tag and commit.

Before making Book Scan public, remove internal-only test drafts/releases
and workflow runs (their logs and artifacts become public with the
repository), delete the private repository override and read token, publish
a verified release of the public distribution driver, and build a fresh
public candidate. Do not publish an old private test draft.

The request and collector tests run before the full seven-target matrix,
which uses the existing `packages.yml` reusable workflow. After all jobs pass, a separate
job downloads artifacts from that run, checks their source commit, version,
distribution, architecture and original SHA-256, then collects the two
binary files, combined `SHA256SUMS` and `source-commit.txt`. Reference suffixes are omitted and tildes replaced
by hyphens in asset filenames; package bytes and native version metadata
are unchanged. No source archives from the build or
private research records are uploaded. GitHub automatically offers the
source archives of the tagged distribution tree.

Only the draft job has release-write permission. After asset verification,
it creates a lightweight tag on the exact tested commit (or reuses an
existing matching tag), then creates the draft with the repository's
built-in token. An existing release or a tag pointing elsewhere is rejected.
The read-only validation job may not see existing drafts; the write job
checks again.
After upload, all four custom asset names and SHA-256 digests reported by
GitHub must match the local files, including both metadata files. Only
publish after a successful **Prepare release** run.
Check the draft's assets, notes, source revision, licenses,
confidentiality, compatibility and native package acceptance before clicking
**Publish release**. A private test draft may be inspected without publishing;
review the prerelease flag for Book Scan. If a failed upload left a draft,
delete only that draft before retrying on the same tested commit; an existing matching tag
can be reused. Do not delete or overwrite a published release or move its
tag. If artifacts have expired, rerun the whole workflow on that commit.
Never reuse a packaging revision for a different commit; increment it instead.
Enable immutable releases in the public distribution repository before its
first public release (Settings), but leave them disabled for private tests.
The workflow does not sign packages or create an APT/RPM repository.
The installed binary must also report the upstream version of its native
package during the smoke test. The hosted draft workflow and exact
published binaries still require validation.

Local collector and driver selection tests (mock GitHub API; no scanner or package build needed):

```sh
python3 -m unittest discover -s tools -p "test_*.py" -q
```

## Build and install a DEB

```sh
sudo apt install build-essential debhelper dpkg-dev cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
dpkg-buildpackage -b -us -uc
```

Run the build as an ordinary user from the repository root. The package is
written to the parent directory; for amd64:

```sh
dpkg-deb -I ../opticbook4800-book-scan_0.1.68-3_amd64.deb
dpkg-deb -c ../opticbook4800-book-scan_0.1.68-3_amd64.deb
sudo apt install ../opticbook4800-book-scan_0.1.68-3_amd64.deb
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

For releases, build on Fedora 44 and validate the same RPM on Fedora 45 and Tumbleweed. For a local source package, use the target distribution, not a newer unrelated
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
