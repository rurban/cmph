Name:           cmph
Version:        2.1.1
Release:        1%{?dist}
Summary:        C Minimal Perfect Hashing Library

License:        LGPL-2.0-only OR MPL-1.1
URL:            https://github.com/rurban/cmph
Source0:        https://github.com/rurban/cmph/releases/download/%{version}/%{name}-%{version}.tar.gz
# https://github.com/rurban/cmph/commit/c113958c71a0af8844714089395c26c24e2c9fef: fix chd on big-endian
Patch0:         0001-select-fix-bytewise-bits_vec-scan-on-big-endian.patch

BuildRequires:  gcc
BuildRequires:  gcc-c++
BuildRequires:  make
BuildRequires:  words

%description
CMPH is a library and tool to generate and use minimal perfect hash
functions (MPHFs) for large static key sets. It implements the CHD,
BDZ, BMZ, BMZ8, CHM, BRZ and FCH algorithms, and can compile a hash
function to a standalone C file.

%package        devel
Summary:        Development files for %{name}
Requires:       %{name}%{?_isa} = %{version}-%{release}

%description    devel
Header files, pkg-config file and the shared library link for
developing applications that use %{name}.

%prep
%autosetup -p1

%build
%configure --disable-static
%make_build

%install
%make_install
find %{buildroot} -name '*.la' -delete

%check
%make_build check

%files
%license COPYING LGPL-2 MPL-1.1
%doc AUTHORS README
%{_bindir}/cmph
%{_libdir}/libcmph.so.0*
%{_mandir}/man1/cmph.1*

%files devel
%{_includedir}/cmph.h
%{_includedir}/cmph_types.h
%{_includedir}/cmph_time.h
%{_includedir}/chd_ph.h
%{_libdir}/libcmph.so
%{_libdir}/pkgconfig/cmph.pc

%changelog
* Sun Dec 27 2026 Reini Urban <reini.urban@gmail.com> - 2.1.1-1
- Update to 2.1.1
