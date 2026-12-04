# Cross-compile with zig cc against an Alpine aarch64 sysroot.
# Set AURORA_ZIG and AURORA_SYSROOT in the environment.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER "$ENV{AURORA_ZIG}" cc -target aarch64-linux-musl)
set(CMAKE_SYSROOT "$ENV{AURORA_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH "$ENV{AURORA_SYSROOT}")
set(CMAKE_PREFIX_PATH "$ENV{AURORA_SYSROOT}/usr")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# pkg-config must be the host binary; PKG_CONFIG_SYSROOT_DIR and
# PKG_CONFIG_LIBDIR point it at the target sysroot.
find_program(PKG_CONFIG_EXECUTABLE pkg-config NO_CMAKE_FIND_ROOT_PATH NO_CMAKE_PATH)
# Host Python drives the test harness; target binaries run via
# AURORA_EMULATOR (qemu-user) when set.
find_program(Python3_EXECUTABLE python3 NO_CMAKE_FIND_ROOT_PATH NO_CMAKE_PATH)
if(DEFINED ENV{AURORA_EMULATOR})
  set(CMAKE_CROSSCOMPILING_EMULATOR "$ENV{AURORA_EMULATOR}" -L "$ENV{AURORA_SYSROOT}")
endif()
