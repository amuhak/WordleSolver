set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)

# Explicitly point vcpkg to your cross-compilers
set(VCPKG_C_COMPILER /home/amuhak/bin/aarch64-linux-gnu-gcc-15.2.0)
set(VCPKG_CXX_COMPILER /home/amuhak/bin/aarch64-linux-gnu-g++-15.2.0)

# This prevents vcpkg from trying to 'detect' and use the host's /usr/bin/c++
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE /home/amuhak/WordleSolver/aarch64-toolchain.cmake)