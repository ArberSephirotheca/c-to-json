FROM archlinux:latest

# Linux-host environment for running c-to-json's mingw64 build through
# Wine. Arch's *native* pacman is used to pull MSYS2's mingw64 packages
# (Win32 PE binaries plus their headers/libs) directly onto a Linux
# rootfs at /mingw64; Wine then runs the resulting toolchain.
#
# Why not MSYS2's own pacman? Cygwin/MSYS2 has long-standing
# Wine-incompatibility issues (FAST_CWD, FastPebLock, NtQueryDirectoryObject,
# winhttp/winsock translation) -- see Wine bug 40417. Avoiding the
# MSYS2 runtime entirely sidesteps every one of them.

RUN echo -e '\n[mingw64]\nSigLevel = Never\nServer = https://repo.msys2.org/mingw/mingw64\n' \
      >> /etc/pacman.conf && \
    pacman -Syu --noconfirm --needed wine make zip && \
    pacman -S --noconfirm --needed --overwrite '*' --disable-download-timeout \
      mingw-w64-x86_64-clang \
      mingw-w64-x86_64-llvm \
      mingw-w64-x86_64-cmake \
      mingw-w64-x86_64-ninja \
      mingw-w64-x86_64-ncurses \
      mingw-w64-x86_64-pkgconf \
      mingw-w64-x86_64-zstd && \
    rm -rf /var/cache/pacman/pkg/*

ENV WINEPREFIX=/opt/wineprefix \
    WINEARCH=win64 \
    WINEDEBUG=-all \
    WINEDLLOVERRIDES="mscoree=;mshtml=" \
    WINEPATH='Z:\mingw64\bin' \
    CMAKE_GENERATOR=Ninja \
    MINGW64_ROOT=/mingw64 \
    WINDOWS_BUILD=1

# Pre-create the wine prefix once so per-build invocations skip first-run
# setup.
RUN wineboot --init && wineserver -w

# /usr/local/bin/cmake is a tiny shell wrapper that runs the mingw64
# cmake.exe via Wine -- the project's Makefile calls plain `cmake`, and
# this redirection means it transparently uses the mingw64 toolchain.
# Inner cmake-spawned subprocesses (ninja.exe, clang.exe, ld.exe) inherit
# the Wine context via CreateProcess; we don't need to wrap them too.
COPY docker/win-cmake-wrapper /usr/local/bin/cmake
RUN chmod +x /usr/local/bin/cmake
