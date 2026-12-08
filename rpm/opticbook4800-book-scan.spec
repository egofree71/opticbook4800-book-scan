# SPDX-License-Identifier: GPL-3.0-or-later
%global debug_package %{nil}

Name:           opticbook4800-book-scan
Version:        0.1.68
Release:        2%{?dist}
Summary:        Book scanning application for the Plustek OpticBook 4800
License:        GPL-3.0-or-later AND FSFAP
URL:            https://github.com/egofree71/opticbook4800-book-scan
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  /usr/bin/pkg-config
BuildRequires:  cmake >= 3.20
%if 0%{?fedora}
BuildRequires:  cmake-rpm-macros
%endif
BuildRequires:  cmake(Qt6Widgets) >= 6.4
BuildRequires:  pkgconfig(sane-backends)
BuildRequires:  make
BuildRequires:  coreutils
BuildRequires:  desktop-file-utils
Requires:       hicolor-icon-theme
%if 0%{?suse_version}
Requires:       libQt6Gui6 >= 6.4
Requires:       qt6-imageformats
%else
Requires:       qt6-qtbase-gui >= 6.4
Requires:       qt6-qtimageformats
%endif
Recommends:     opticbook4800-sane

%description
Qt desktop frontend with page numbering, preview, crop selection and
front-panel button support. A compatible OpticBook 4800 backend is required
for scanning, and may be installed separately from source.

%prep
%setup -q

%build
%cmake -DBUILD_TESTING=OFF
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/opticbook4800-book-scan.desktop

%files
%license LICENSE LICENSES/FSFAP.txt
%{_bindir}/opticbook4800-book-scan
%{_datadir}/applications/opticbook4800-book-scan.desktop
%{_datadir}/metainfo/io.github.egofree71.opticbook4800_book_scan.metainfo.xml
%{_datadir}/icons/hicolor/96x96/apps/opticbook4800-book-scan.png
%{_datadir}/icons/hicolor/scalable/apps/opticbook4800-book-scan.svg
