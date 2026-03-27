set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CMAKE_C_COMPILER "/home/amuhak/bin/aarch64-linux-gnu-gcc-15.2.0")
set(CMAKE_CXX_COMPILER "/home/amuhak/bin/aarch64-linux-gnu-g++-15.2.0")

set(COMMON_FLAGS "-mcpu=cortex-a53 -flto=auto -s")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${COMMON_FLAGS}" CACHE STRING "C Flags" FORCE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${COMMON_FLAGS}" CACHE STRING "C++ Flags" FORCE)
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static-libstdc++ -static-libgcc -flto -s" CACHE STRING "Linker Flags" FORCE)

# ---------------------------------------------------------
# THE SILVER BULLET FOR AUTOTOOLS
# vcpkg reads this file, not the triplet, to determine the host!
# ---------------------------------------------------------
set(VCPKG_MAKE_HOST_TRIPLET "aarch64-linux-gnu" CACHE STRING "" FORCE)
set(VCPKG_MAKE_BUILD_TRIPLET "x86_64-pc-linux-gnu" CACHE STRING "" FORCE)