Building a portable (static musl) luametatex binary
=====================================================

Why
---
A binary built against a recent glibc only runs on systems with that glibc
or newer (it references GLIBC_2.34/2.35/2.38/... symbols and fails with
"version `GLIBC_2.38' not found" on older systems).  Building with musl-gcc
and linking statically produces a binary with no glibc dependency at all,
which runs on any x86-64 Linux regardless of the system glibc version.

Install musl (build machine only -- the resulting binary needs nothing)
-----------------------------------------------------------------------
  Debian / Ubuntu : sudo apt install musl-tools     # provides musl-gcc
  Fedora / RHEL   : sudo dnf install musl-devel     # provides /usr/bin/musl-gcc
  Arch            : sudo pacman -S musl             # provides musl-gcc
  Alpine          : nothing to do, musl is the native libc

Rootless alternative (no sudo): download the debs and unpack them locally,
then use a small wrapper script that calls gcc with the extracted
musl-gcc.specs file:

  apt-get download musl-tools musl-dev
  mkdir muslroot && dpkg-deb -x musl-dev_*.deb muslroot && dpkg-deb -x musl-tools_*.deb muslroot
  sed 's|/usr/lib/x86_64-linux-musl|'$PWD'/muslroot/usr/lib/x86_64-linux-musl|g;
       s|/usr/include/x86_64-linux-musl|'$PWD'/muslroot/usr/include/x86_64-linux-musl|g' \
      muslroot/usr/lib/x86_64-linux-musl/musl-gcc.specs > muslroot/musl-gcc-local.specs
  printf '#!/bin/sh\nexec gcc "$@" -specs '$PWD'/muslroot/musl-gcc-local.specs\n' > muslbin/musl-gcc
  chmod +x muslbin/musl-gcc
  # and likewise muslbin/musl-gcc-ar -> gcc-ar, muslbin/musl-gcc-ranlib -> gcc-ranlib
  export PATH="$PWD/muslbin:$PATH"

Build
-----
  rm -rf build/musl          # start clean if a previous configure failed
  ./build.sh --musl

The binary lands in build/musl/luametatex.  It is:
  - statically linked against musl (no GLIBC_* symbol references at all)
  - optimized: -O3 + LTO (-flto -fuse-linker-plugin)
  - built with mimalloc (LUAMETATEX_USE_MIMALLOC=1); without mimalloc the
    musl build is ~25% slower than a glibc build on typesetting workloads,
    with mimalloc it is on par

Tweaks already baked into build.sh / CMakeLists.txt (do not undo them)
----------------------------------------------------------------------
  build.sh, musl case:
    -DCMAKE_C_COMPILER=musl-gcc
    -DCMAKE_C_COMPILER_AR=<abs path to gcc-ar>     # bare "gcc-ar" is resolved
    -DCMAKE_C_COMPILER_RANLIB=<abs path to gcc-ranlib>  relative to the build
                                                       dir and fails; the
                                                       musl-gcc wrapper has no
                                                       -ar/-ranlib friends
    -DCMAKE_SKIP_RPATH=ON                          # with some CMake versions the
                                                       musl-gcc wrapper hides the
                                                       ELF platform from CMake and
                                                       the Ninja RPATH relink fails;
                                                       RPATH is pointless for a
                                                       static binary anyway
  CMakeLists.txt, musl-gcc section:
    add_link_options(-static)                      # a dynamic musl binary would
                                                       need /lib/ld-musl-x86_64.so.1
                                                       on the target machine
  CMakeLists.txt, musl-gcc mimalloc branch:
    set(luametatex_use_mimalloc 1)                 # mimalloc's malloc overrides
                                                       musl's cleanly in a static
                                                       link

Install the binary into a ConTeXt distribution
-----------------------------------------------
  cp build/musl/luametatex <texroot>/tex/texmf-linux-64/bin/luametatex
  # keep the old binary around, e.g. as luametatex.glibc-backup

Verify
------
  file build/musl/luametatex            # -> statically linked
  objdump -T build/musl/luametatex | grep -c GLIBC   # -> 0
  build/musl/luametatex --version
  context --nonstopmode yourfile.tex    # with <texroot>/tex/texmf-linux-64/bin in PATH

Notes
-----
- Same engine version as the glibc build, so formats are interchangeable.
- Alternative to musl: build natively on the oldest machine you target
  (plain ./build.sh there links against its older glibc), or build inside
  a manylinux2014 container (glibc 2.17).  The musl build is the most
  portable single binary.
- musl is only needed on the build machine; target machines need nothing.
