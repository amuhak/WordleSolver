# --- STRICTLY VCPKG ENVIRONMENT CONFIGURATION ---
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_CMAKE_SYSTEM_PROCESSOR aarch64)

set(VCPKG_LIBRARY_LINKAGE dynamic)
set(VCPKG_CRT_LINKAGE dynamic)

set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "/home/amuhak/WordleSolver/aarch64-toolchain.cmake")

# --- THE AUTOTOOLS FIX ---
if(PORT STREQUAL "libffi")
    set(VCPKG_MAKE_CONFIGURE_OPTIONS "--host=aarch64-linux-gnu" "--build=x86_64-pc-linux-gnu")
    set(VCPKG_CONFIGURE_MAKE_OPTIONS "--host=aarch64-linux-gnu" "--build=x86_64-pc-linux-gnu")
    set(ENV{cross_compiling} "yes")
    set(ENV{CC_FOR_BUILD} "/usr/bin/gcc")
    set(ENV{CXX_FOR_BUILD} "/usr/bin/g++")
    set(ENV{CPP_FOR_BUILD} "/usr/bin/gcc -E")
    set(ENV{CCAS_FOR_BUILD} "/usr/bin/gcc -c")
endif()

# --- THE MESON / GLIB FIX ---
# Meson ignores CMake linker variables. We MUST inject the paths into the OS LDFLAGS.
if(PORT STREQUAL "glib")
    set(ENV{LDFLAGS} "-Wl,-rpath-link,${CURRENT_INSTALLED_DIR}/lib -Wl,-rpath-link,${CURRENT_INSTALLED_DIR}/debug/lib $ENV{LDFLAGS}")
    set(VCPKG_LINKER_FLAGS "-Wl,-rpath-link,${CURRENT_INSTALLED_DIR}/lib -Wl,-rpath-link,${CURRENT_INSTALLED_DIR}/debug/lib")
endif()

list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS "-DDBUS_SESSION_SOCKET_DIR=/tmp")